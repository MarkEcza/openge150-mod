/* Host test of src/drums.c and of its place in src/chain.c. Built and run by run_host_tests.py, which removes the inline
 * assembler. BASE_* is chain.c of commit e8e7166 (before the drums), to prove that the guitar path did not change. */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

static uint64_t g_pos;                            /* samples rendered so far */
static uint64_t g_hits; static double g_worst; static uint64_t g_first_hit; static uint32_t g_voice[8];
typedef struct { uint64_t t; uint32_t v, a; } hit_t;
static hit_t g_log[4096]; static uint32_t g_nlog;
#define DRUMS_ON_HIT(v, a, off) on_hit(v, a, off)
static void on_hit(uint32_t v, uint32_t a, int off)
{
    const uint64_t t = g_pos + (uint64_t)off;
    g_voice[v]++; g_hits++;
    if (g_nlog < 4096) { g_log[g_nlog].t = t; g_log[g_nlog].v = v; g_log[g_nlog].a = a; g_nlog++; }
}
#include "drums_host.c"                           /* src/drums.c without inline assembler */
#include "chain.h"

static int fails;
static void ok(int c, const char *fmt, ...)
{
    va_list l; va_start(l, fmt); printf("%s ", c ? "ok  " : "FAIL"); vprintf(fmt, l); putchar('\n'); va_end(l);
    if (!c) fails++;
}
static const char *g_dir;
static void wav(const char *name, const float *x, uint32_t n)
{
    if (!g_dir) return;
    char p[600]; snprintf(p, sizeof p, "%s/%s.wav", g_dir, name);
    FILE *f = fopen(p, "wb"); if (!f) { perror(p); exit(2); }
    uint32_t h[11] = { 0x46464952, 36 + n * 2, 0x45564157, 0x20746D66, 16, 1 | 1 << 16, 48000, 96000, 2 | 16 << 16, 0x61746164, n * 2 };
    fwrite(h, 4, 11, f);
    for (uint32_t i = 0; i < n; i++) { float v = x[i]; v = v > 1 ? 1 : v < -1 ? -1 : v; int16_t s = (int16_t)lrintf(v * 32767.0f); fwrite(&s, 2, 1, f); }
    fclose(f);
}
static void blocks(float *out, uint32_t nblk)     /* render drums only */
{
    float l[32], r[32];
    for (uint32_t b = 0; b < nblk; b++) {
        for (int i = 0; i < 32; i++) l[i] = r[i] = 0.0f;
        drums_mix(l, r, 32, 1.0f);
        if (memcmp(l, r, sizeof l)) { ok(0, "both channels equal"); exit(1); }
        if (out) memcpy(out + b * 32, l, sizeof l);
        g_pos += 32;
    }
}
static void off(void) { drums_set_on(0); blocks(0, 400); }
static float peak(const float *x, uint32_t n) { float p = 0; for (uint32_t i = 0; i < n; i++) { const float a = fabsf(x[i]); if (!(a <= p)) p = a; } return p; }

/* Every hit of >= 5 minutes against the ideal grid, taken from the pattern strings and computed in integers / long doubles */
static void timing(uint32_t bpm, uint32_t pat)
{
    off(); drums_set_pattern(pat); drums_set_tempo(bpm); drums_set_on(1);
    const uint64_t start = g_pos, nblk = 48000ull * 330 / 32;
    uint64_t hits = 0, want = 0; double worst = 0, last = 0; uint32_t bad = 0;
    uint32_t tk = 0, lastv = 99; uint64_t cyc = 0;
    for (uint64_t b = 0; b < nblk; b++) {
        g_nlog = 0; blocks(0, 1);
        for (uint32_t k = 0; k < g_nlog; k++) {
            /* next grid position with a note for this voice order: walk the pattern text */
            if (lastv != 99 && g_log[k].v <= lastv && ++tk == 96) { tk = 0; cyc++; }    /* one tick reports its voices in rising order */
            lastv = g_log[k].v;
            for (;;) {
                const char *t = s_src[pat][g_log[k].v]; const uint32_t len = t ? (uint32_t)strlen(t) : 0, div = 96 / (len ? len : 1);
                const char c = len && tk % div == 0 ? t[tk / div] : '.';
                if (c != '.' && !(c == '1' && cyc)) break;
                if (++tk == 96) { tk = 0; cyc++; }
                if (cyc > 100000) { bad++; break; }
            }
            const double ideal = (double)((long double)(cyc * 96 + tk) * 48000.0L * 60.0L / 12.0L / bpm);
            const double err = (double)(g_log[k].t - start) - ideal;
            if (err < 0 || err >= 1.0) bad++;
            if (fabs(err) > worst) worst = fabs(err);
            last = err; hits++;
        }
    }
    (void)want;
    const double expect = 330.0 * bpm / 60.0;
    ok(!bad && hits > expect * 0.9, "%3u BPM, pattern %u: %llu hits in 5.5 min, worst error %.3f samples, last %.3f", bpm, pat, (unsigned long long)hits, worst, last);
}
/* the same from the audio itself: first non-zero sample of each metronome click */
static void timing_audio(uint32_t bpm)
{
    off(); drums_set_pattern(0); drums_set_tempo(bpm); drums_set_on(1);
    uint64_t n = 0, beat = 0; uint32_t quiet = 1000, bad = 0; double worst = 0; float buf[32];
    for (uint64_t b = 0; b < 48000ull * 330 / 32; b++) {
        blocks(buf, 1);
        for (int i = 0; i < 32; i++, n++) {
            if (buf[i] != 0.0f) {
                if (quiet > 200) {                 /* the sine starts at 0: audible one sample after the hit */
                    const double e = (double)n - 1.0 - (double)beat * 2880000.0 / bpm;
                    if (e < 0 || e >= 1.0) bad++;
                    if (e > worst) worst = e;
                    beat++;
                }
                quiet = 0;
            } else quiet++;
        }
    }
    const uint64_t want = (uint64_t)ceil(330.0 * bpm / 60.0);
    ok(!bad && beat == want, "%3u BPM, clicks found in the audio: %llu of %llu, worst error %.3f samples", bpm, (unsigned long long)beat, (unsigned long long)want, worst);
}
/* Largest second difference: a step in the signal shows up here, a smooth fade does not */
static float kink(const float *x, uint32_t a, uint32_t b) { float m = 0; for (uint32_t i = a + 2; i < b; i++) { const float d = fabsf(x[i] - 2 * x[i - 1] + x[i - 2]); if (d > m) m = d; } return m; }

static float buf[48000 * 40];
#define SEC(s) ((uint32_t)((s) * 1500))           /* blocks */

static void patterns(void)
{
    static const char *nm[8] = { "metronome", "rock", "hard_rock", "blues_shuffle", "metal", "funk", "ballad", "punk" };
    static const uint32_t bpm[8] = { 100, 112, 120, 96, 150, 100, 72, 184 };
    for (uint32_t p = 0; p < 8; p++) {
        off(); drums_set_pattern(p); drums_set_tempo(bpm[p]); drums_set_level(100); drums_set_on(1);
        const uint32_t nb = (uint32_t)(48000.0 * 60 / bpm[p] * 16 / 32) + 1;       /* 4 bars */
        blocks(buf, nb);
        const uint32_t play = nb * 32;
        drums_set_on(0); blocks(buf + play, SEC(0.5));
        double e = 0, dc = 0; for (uint32_t i = 0; i < play; i++) { e += buf[i] * buf[i]; dc += buf[i]; }
        const float pk = peak(buf, play);
        ok(isfinite(e) && pk <= 0.9f && pk > 0.25f && fabs(dc / play) < 0.03 * sqrt(e / play), "%-13s peak %.3f rms %.1f dB dc %.5f", nm[p], pk, 10 * log10(e / play), dc / play);
        ok(peak(buf + play + 480, SEC(0.5) * 32 - 480) == 0.0f, "%-13s silent 10 ms after stop", nm[p]);
        char f[64]; snprintf(f, sizeof f, "drums_%u_%s_%ubpm", p, nm[p], bpm[p]); wav(f, buf, play + SEC(0.5) * 32);
    }
    drums_set_level(60);
}
/* Clicks. The sounds themselves are percussive, so each change is judged on a stretch where only a decaying kick (smooth) sounds. */
static uint32_t to_kick_tail(void)                 /* start and stop right after the kick's noise tick: 30 ms into beat 1 */
{
    off(); drums_set_pattern(6); drums_set_tempo(40); drums_set_level(100); drums_set_on(1);
    blocks(buf, SEC(0.1)); return SEC(0.1) * 32;
}
static void clicks(void)
{
    /* Ballad starts with kick + soft hat; after 100 ms only the 50 Hz kick is left (hat: 22 ms time constant) */
    uint32_t n = to_kick_tail(); blocks(buf + n, SEC(0.1)); const float ref = kink(buf, n, n + SEC(0.1) * 32);
    n = to_kick_tail(); drums_set_on(0); blocks(buf + n, SEC(0.1));
    ok(kink(buf, n, n + SEC(0.1) * 32) < ref * 1.2f + 6e-4f, "stop: kink %.6f, undisturbed %.6f", kink(buf, n, n + SEC(0.1) * 32), ref); wav("click_stop", buf, n + SEC(0.1) * 32);
    n = to_kick_tail(); drums_set_level(5); blocks(buf + n, SEC(0.1));
    ok(kink(buf, n, n + SEC(0.1) * 32) < ref * 1.2f + 6e-4f, "level 100 -> 5: kink %.6f", kink(buf, n, n + SEC(0.1) * 32)); drums_set_level(100);
    n = to_kick_tail(); drums_set_tempo(41); blocks(buf + n, SEC(0.1));
    ok(kink(buf, n, n + SEC(0.1) * 32) < ref * 1.2f + 6e-4f, "tempo change: kink %.6f", kink(buf, n, n + SEC(0.1) * 32));
    n = to_kick_tail(); drums_set_pattern(1); blocks(buf + n, SEC(0.1));
    ok(kink(buf, n, n + SEC(0.1) * 32) < ref * 1.2f + 6e-4f, "pattern change: kink %.6f", kink(buf, n, n + SEC(0.1) * 32));
    /* MASTER to zero and back */
    { float l[32], r[32]; n = to_kick_tail(); for (uint32_t b = 0; b < SEC(0.1); b++) { memset(l, 0, sizeof l); memset(r, 0, sizeof r); drums_mix(l, r, 32, b < 75 ? 0.0f : 1.0f); memcpy(buf + n + b * 32, l, sizeof l); }
      ok(kink(buf, n, n + SEC(0.1) * 32) < ref * 1.2f + 6e-4f, "MASTER 1 -> 0 -> 1: kink %.6f", kink(buf, n, n + SEC(0.1) * 32)); }
    /* retrigger: a second kick 50 ms after the first must not jump (white tick removed by comparing the low band) */
    off(); drums_set_pattern(4); drums_set_tempo(240); drums_set_on(1); blocks(buf, SEC(1));
    float lp = 0, m = 0, prev = 0; for (uint32_t i = 0; i < SEC(1) * 32; i++) { lp += 0.05f * (buf[i] - lp); const float d = fabsf(lp - prev); if (i > 32 && d > m) m = d; prev = lp; }
    ok(m < 0.06f, "fast double kick: largest low-band step %.4f", m);
    /* position is kept: change pattern and tempo inside beat 2, the following hits stay on the grid */
    off(); drums_set_pattern(1); drums_set_tempo(100); drums_set_on(1); const uint64_t t0 = g_pos; blocks(0, 1000); g_nlog = 0;
    const uint64_t tc = g_pos - t0; drums_set_pattern(7); drums_set_tempo(200); blocks(0, SEC(2));
    double pos = (double)tc * 100 / 2880000.0; uint32_t bad = 0;                  /* beats so far */
    for (uint32_t k = 0; k < g_nlog; k++) { const double b = pos + (double)(g_log[k].t - t0 - tc) * 200 / 2880000.0, q = b * 4 - floor(b * 4 + 0.5); if (fabs(q) > 0.001 * 4) bad++; }
    ok(g_nlog > 20 && !bad, "pattern + tempo change in mid-bar: %u hits, all on the grid", g_nlog);
    /* start again: beat 1 at once */
    off(); drums_set_pattern(0); drums_set_on(1); blocks(0, 777); drums_set_on(0); drums_set_on(1); g_nlog = 0; const uint64_t t1 = g_pos; blocks(0, 2);
    ok(g_nlog == 1 && g_log[0].t == t1 && g_log[0].a == 100, "off + on between two blocks: beat 1 on the first sample");
    drums_set_on(1); g_nlog = 0; blocks(0, 2); ok(g_nlog == 0, "on while running: no restart");
    /* silent levels */
    off(); drums_set_level(0); drums_set_on(1); blocks(buf, SEC(3)); ok(peak(buf, SEC(3) * 32) == 0.0f, "level 0 is silent");
    drums_set_level(60); off();
    /* clamping */
    drums_set_tempo(5); ok(s_user.bpm == 40, "tempo 5 -> 40"); drums_set_tempo(9999); ok(s_user.bpm == 240, "tempo 9999 -> 240"); drums_set_pattern(99); ok(s_user.pattern == 7, "pattern 99 -> 7");
    /* never idle in the middle, no NaN under random control */
    srand(1); drums_set_on(1); float mx = 0;
    for (int i = 0; i < 60000; i++) { if (rand() % 7 == 0) switch (rand() % 4) { case 0: drums_set_on(rand() % 3); break; case 1: drums_set_pattern(rand() % 8); break; case 2: drums_set_tempo(40 + rand() % 201); break; default: drums_set_level(rand() % 101); }
        blocks(buf, 1); const float p = peak(buf, 32); if (!(p <= mx)) mx = p; }
    ok(mx <= 0.9f, "40 s of random control: peak %.3f, finite", mx);
}

/* ---- chain ---- */
void base_chain_init(void); void base_chain_set_params(const chain_params_t *p); void base_chain_get_params(chain_params_t *p);
void base_chain_process(const float *in, float *l, float *r, int n); void base_chain_get_meters(chain_meters_t *m);
void base_chain_load_ir48(int s, const float *h, int n); void base_chain_set_model(const float *w, float t);
void tuner_set(int on);
static float weights[1871], ir[2][560];
static void load_pack(const char *p)
{
    static uint8_t b[20000]; FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(2); }
    fread(b, 1, sizeof b, f); fclose(f);
    memcpy(weights, b + *(uint32_t *)(b + 64 + 40), sizeof weights);
    const uint32_t o = *(uint32_t *)(b + 128 + 40), n = *(uint32_t *)(b + 128 + 44);
    memcpy(ir[0], b + o, (n > 560 ? 560 : n) * 4); for (int i = 0; i < 560; i++) ir[1][i] = ir[0][559 - i] * 0.5f;
}
static void both(chain_params_t *p) { chain_set_params(p); base_chain_set_params(p); }
static void guitar(float *x, uint64_t n) { for (int i = 0; i < 32; i++) { const double t = (double)(n + i) / 48000.0, e = exp(-fmod(t, 0.7) * 5); x[i] = (float)(0.5 * e * (sin(2 * M_PI * 110 * t) + 0.5 * sin(2 * M_PI * 221 * t) + 0.3 * sin(2 * M_PI * 337 * t))) + (float)(rand() % 200 - 100) * 1e-5f; } }
static void chain_restart(void)
{
    chain_init(); base_chain_init();
    chain_load_ir48(1, ir[0], 560); base_chain_load_ir48(1, ir[0], 560); chain_load_ir48(2, ir[1], 560); base_chain_load_ir48(2, ir[1], 560);
    chain_set_model(weights, -3.0f); base_chain_set_model(weights, -3.0f);
}
static void chain_test(const char *pack)
{
    load_pack(pack); chain_init();
    chain_params_t p; chain_get_params(&p); uint32_t diff = 0, md = 0; float x[32], l[32], r[32], bl[32], br[32];
    srand(3);
    for (uint32_t b = 0; b < 30000; b++) {
        if (b % 150 == 0) { p.amp_on = rand() % 4 != 0; p.cab_on = rand() % 4 != 0; p.ir_slot = 1; p.ir_slot_r = rand() % 2 ? 2 : -1; p.gate_on = rand() % 2; p.in_trim_db = (float)(rand() % 41 - 20) * 0.5f;
            p.in_gain_db = (float)(rand() % 41 - 20); p.bass_db = (float)(rand() % 25 - 12); p.treble_db = (float)(rand() % 25 - 12); p.out_db = -(float)(rand() % 40); p.master_db = -(float)(rand() % 50); chain_restart(); both(&p); }      /* settled sound only: how settings change over is new on purpose, see switch_test.c */
        if (b == 9000 || (b > 9000 && b < 12000 && b % 150 == 0)) { drums_set_on(1); } if (b == 12000) drums_set_on(0);        /* run once: afterwards identical again */
        guitar(x, (uint64_t)b * 32); chain_process(x, l, r, 32); base_chain_process(x, bl, br, 32);
        const int with = b >= 9000 && b < 12000 + 60;
        if (!with && (memcmp(l, bl, sizeof l) || memcmp(r, br, sizeof r))) diff++;
        if (b % 75 == 74) { chain_meters_t a, c; chain_get_meters(&a); base_chain_get_meters(&c); if (!with && b > 12200 && memcmp(&a.in_db, &c.in_db, 8)) md++; if (!with && (a.clip != c.clip || a.gate_open != c.gate_open) && b > 12200) md++; }
    }
    ok(!diff, "drums off: guitar output bit-identical to e8e7166 over 20 s with NAM, EQ, 1-2 cabs, gate (%u blocks differ)", diff);
    ok(!md, "drums off: meters and clip flag identical");
    /* sum above full scale */
    p.amp_on = false; p.cab_on = false; p.gate_on = false; p.in_trim_db = 6; p.in_gain_db = 0; p.bass_db = p.mid_db = p.treble_db = p.presence_db = 0; p.out_db = 0; p.master_db = 0; both(&p);
    chain_meters_t m; chain_get_meters(&m); drums_set_level(100); drums_set_pattern(4); drums_set_on(1); float mx = 0; int nan_ = 0;
    for (uint32_t b = 0; b < 3000; b++) { guitar(x, (uint64_t)b * 32); chain_process(x, l, r, 32); for (int i = 0; i < 32; i++) { if (!(fabsf(l[i]) <= mx)) mx = fabsf(l[i]); nan_ |= !isfinite(l[i]); } }
    chain_get_meters(&m); ok(mx <= 0.999f && !nan_ && m.clip && m.out_db > 0.0f, "guitar + drums over full scale: limited to %.4f, OUT meter %.1f dB, clip flag %d", mx, m.out_db, m.clip);
    p.out_db = -60; p.master_db = 0; both(&p); for (int b = 0; b < 100; b++) chain_process(x, l, r, 32); chain_get_meters(&m); for (int b = 0; b < 1500; b++) { memset(x, 0, sizeof x); chain_process(x, l, r, 32); }
    chain_get_meters(&m); ok(m.out_db > -12.0f && m.in_db <= -120.0f, "drums alone show on the OUT meter (%.1f dB), not on IN", m.out_db);
    tuner_set(1); for (int b = 0; b < 40; b++) chain_process(x, l, r, 32); mx = 0; for (int b = 0; b < 1500; b++) { chain_process(x, l, r, 32); mx = fmaxf(mx, peak(l, 32)); }
    ok(mx == 0.0f, "tuner on: silent"); tuner_set(0); mx = 0; for (int b = 0; b < 1500; b++) { chain_process(x, l, r, 32); mx = fmaxf(mx, peak(l, 32)); } ok(mx > 0.3f, "tuner off: drums are back");
    p.master_db = -50; both(&p); for (int b = 0; b < 40; b++) chain_process(x, l, r, 32); mx = 0; for (int b = 0; b < 1500; b++) { chain_process(x, l, r, 32); mx = fmaxf(mx, peak(l, 32)); } ok(mx < 0.004f, "drums follow MASTER (-50 dB: peak %.5f)", mx);
    drums_set_on(0);
}
int main(int c, char **v)
{
    g_dir = c > 2 ? v[2] : 0;
    drums_init(); patterns(); clicks();
    static const uint32_t bpm[4] = { 40, 100, 137, 240 };
    for (int i = 0; i < 4; i++) { timing(bpm[i], (uint32_t)(i + 1)); timing(bpm[i], (uint32_t)(4 + i)); timing_audio(bpm[i]); }
    chain_test(v[1]);
    puts(fails ? "FAILED" : "all drum tests ok"); return fails != 0;
}
