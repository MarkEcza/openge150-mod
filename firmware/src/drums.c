/* Drum machine. All sounds are computed here, there are no samples.
 *
 * Time base: 12 ticks per beat. A tick is DR_UNIT / bpm samples long (DR_UNIT = 48000 * 60 / 12). The position inside a
 * tick is kept as an integer in units of 1 / DR_UNIT tick and grows by bpm per sample, so tick k of a run starts exactly
 * at sample ceil(k * DR_UNIT / bpm): never more than one sample late and without any accumulated error.
 * A tempo change alters only the growth, a pattern change only the row that is read: the position in the bar stays.
 *
 * The data cache is off on this chip, so everything the audio context reads lives in DTCM (.bss) or in the code:
 * the readable pattern strings in flash are unpacked once by drums_init(). */
#include <stdint.h>
#include "drums.h"

#ifndef HOT
#ifdef __arm__
#define HOT __attribute__((section(".ramfunc")))
#else
#define HOT
#endif
#endif
#ifndef DRUMS_ON_HIT
#define DRUMS_ON_HIT(voice, vel, offset) ((void)(offset))   /* test hook: offset = sample inside the block */
#endif

#define DR_BLOCK 32
#define DR_UNIT 240000u                           /* 48000 Hz * 60 s / 12 ticks per beat */
#define DR_TICKS 96u                              /* two bars of 4/4 */
#define DECAY(ms) (1.0f - 1.0f / ((ms) * 48.0f))  /* factor per sample for a time constant in ms; folded by the compiler */
#define PH(hz) ((uint32_t)((hz) * 89478.485))     /* 2^32 / 48000; folded by the compiler */
#define ENV_END 3e-5f                             /* -90 dB: voice off */
#define DR_GAIN 0.9f                              /* peak at level 100 */
#define SLEW 0.08f                                /* largest level change per block: full range in 8 ms */

enum { V_KICK, V_SNARE, V_HAT, V_OPEN, V_CRASH, V_CLICK, NV };

/* Two bars each. 32 characters = sixteenths, 24 = eighth-note triplets. X accent, x normal, o soft, - ghost,
 * 1 = accent on the first pass after the start only (crash). Voices without a row stay silent. */
static const char *const s_src[DRUMS_PATTERNS][NV] = {
    [0] = { [V_CLICK] = "X...x...x...x...X...x...x...x..." },
    [1] = { [V_KICK]  = "X.......X.x.....X.......X.x...o.",
            [V_SNARE] = "....X.......X.......X.......X..-",
            [V_HAT]   = "x.o.x.o.x.o.x.o.x.o.x.o.x.o.x...",
            [V_OPEN]  = "..............................o.",
            [V_CRASH] = "1..............................." },
    [2] = { [V_KICK]  = "X.....x.X.x.....X.....x.X.x...x.",
            [V_SNARE] = "....X.......X.......X.......X.oo",
            [V_OPEN]  = "x...x...x...x...x...x...x...x...",
            [V_CRASH] = "1..............................." },
    [3] = { [V_KICK]  = "X.....X....oX.....X.....",
            [V_SNARE] = "...X.....X.....X.....X.-",
            [V_HAT]   = "x.ox.ox.ox.ox.ox.ox.ox.." },
    [4] = { [V_KICK]  = "X.xxX.xxX.xxX.xxX.xxX.xxX.xxxxxx",
            [V_SNARE] = "....X.......X.......X.......X...",
            [V_HAT]   = "..o...o...o...o...o...o...o...o.",
            [V_OPEN]  = "x...x...x...x...x...x...x...x...",
            [V_CRASH] = "1..............................." },
    [5] = { [V_KICK]  = "X..x......x..x..X.x.......xx....",
            [V_SNARE] = "....X..-.-..X..-....X..-.-..X.-.",
            [V_HAT]   = "x-o-x-o-x-o-x-..x-o-x-o-x-o-x-o-",
            [V_OPEN]  = "..............o................." },
    [6] = { [V_KICK]  = "X.........o.....X.....o...o.....",
            [V_SNARE] = "........x...............x.....-.",
            [V_HAT]   = "o.-.o.-.o.-.o.-.o.-.o.-.o.-.o.-." },
    [7] = { [V_KICK]  = "X.....x.X.....x.X.....x.X.x...x.",
            [V_SNARE] = "....X.......X.......X.......X...",
            [V_HAT]   = "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.",
            [V_CRASH] = "1..............................." },
};
#define VEL_FIRST 255u                            /* grid value: full accent, first pass only */

/* ---- hand-over main -> audio ---- */
typedef struct { uint32_t bpm, pattern, on, start; float level; } ctl_t;   /* start: counts the 0 -> 1 changes */
static ctl_t s_user, s_stage, s_act;
static volatile uint32_t s_stage_seq;
static uint32_t s_act_seq;

/* ---- audio context ---- */
static uint8_t s_grid[DRUMS_PATTERNS][32][NV];    /* velocity in percent */
static uint8_t s_div[DRUMS_PATTERNS];             /* ticks per grid step: 3 = sixteenths, 4 = triplets */
static uint32_t s_started;                        /* start counter already handled */
static uint32_t s_phase, s_tick, s_first;         /* position; next tick; still in the first pass */
static int s_live;                                /* running or fading out */
static float s_run, s_lvl;                        /* start/stop fade; level * MASTER, both smoothed */
static uint32_t s_rng;
static float s_res;                               /* rest of a retriggered voice, fades within ~1 ms */
static struct { float ph, f, env, tick, last; } s_k;
static struct { float p1, p2, e1, e2, lp, last; } s_s;
static struct { float env, dec, y1, x1, y2, x2; } s_h;
static struct { float env, y1, x1; } s_c;
static struct { float ph, inc, env, last; } s_m;
static uint32_t s_met[6];                         /* square oscillators of the cymbals */

static void commit(void)
{
    __asm__ volatile("cpsid i");
    s_stage = s_user; s_stage_seq++;
    __asm__ volatile("cpsie i");
}
void drums_set_on(unsigned on)
{
    on = on ? 1u : 0u;
    if (on == s_user.on) return;
    if (on) s_user.start++;
    s_user.on = on; commit();
}
void drums_set_pattern(unsigned p) { s_user.pattern = p >= DRUMS_PATTERNS ? DRUMS_PATTERNS - 1u : p; commit(); }
void drums_set_tempo(unsigned b) { s_user.bpm = b < DRUMS_BPM_MIN ? DRUMS_BPM_MIN : b > DRUMS_BPM_MAX ? DRUMS_BPM_MAX : b; commit(); }
void drums_set_level(unsigned v)
{
    const float x = (float)(v > 100u ? 100u : v) * 0.01f;
    s_user.level = DR_GAIN * x * x;               /* square law: even steps for the ear */
    commit();
}

HOT static void voices_clear(void)
{
    s_k.env = s_k.tick = s_k.last = 0.0f;
    s_s.e1 = s_s.e2 = s_s.lp = s_s.last = 0.0f;
    s_h.env = s_h.y1 = s_h.x1 = s_h.y2 = s_h.x2 = 0.0f;
    s_c.env = s_c.y1 = s_c.x1 = 0.0f;
    s_m.env = s_m.last = 0.0f;
    s_res = 0.0f;
}

void drums_init(void)
{
    for (uint32_t p = 0; p < DRUMS_PATTERNS; p++) {
        s_div[p] = 3;
        for (uint32_t v = 0; v < NV; v++) {
            const char *t = s_src[p][v];
            uint32_t n = 0;
            for (uint32_t i = 0; i < 32u; i++) s_grid[p][i][v] = 0;
            if (!t) continue;
            for (; n < 32u && t[n]; n++) {
                const char c = t[n];
                s_grid[p][n][v] = c == 'X' ? 100 : c == 'x' ? 78 : c == 'o' ? 52 : c == '-' ? 24 : c == '1' ? VEL_FIRST : 0;
            }
            if (n == 24u) s_div[p] = 4;
        }
    }
    s_user = (ctl_t){ .bpm = 100, .pattern = 1, .on = 0, .start = 0, .level = 0.0f };
    s_rng = 0x1234567u; s_live = 0; s_run = 0.0f; s_lvl = 0.0f; s_started = 0; s_phase = 0; s_tick = 0; s_first = 0;
    for (uint32_t i = 0; i < 6u; i++) s_met[i] = 0;
    voices_clear();
    drums_set_level(60);
    s_act = s_stage; s_act_seq = s_stage_seq;
}

/* sin(2 pi x) for x in [0, 1): refined parabola, error below 0.2 % */
HOT static inline float sin1(float x)
{
    const float t = 0.5f - x, a = t < 0.0f ? -t : t, p = t * (8.0f - 16.0f * a), b = p < 0.0f ? -p : p;
    return p * (0.775f + 0.225f * b);
}
HOT static inline float noise(uint32_t *r) { *r = *r * 196314165u + 907633515u; return (float)(int32_t)*r * 4.6566129e-10f; }

HOT static void hit(uint32_t v, uint32_t pct)
{
    const float g = (float)pct * 0.01f;
    if (v == V_KICK) {                            /* the phase restarts at 0: the old value goes to the rest and fades */
        s_res += s_k.last; s_k.last = 0.0f; s_k.ph = 0.0f; s_k.f = 210.0f / 48000.0f; s_k.env = 1.05f * g; s_k.tick = 0.35f * g;
    } else if (v == V_SNARE) {
        s_res += s_s.last; s_s.last = 0.0f; s_s.p1 = s_s.p2 = 0.0f; s_s.e1 = 0.55f * g; s_s.e2 = 0.62f * g;
    } else if (v == V_HAT) {                      /* also chokes the open hat */
        s_h.env = 0.5f * g; s_h.dec = DECAY(22.0f);
    } else if (v == V_OPEN) {
        s_h.env = 0.45f * g; s_h.dec = DECAY(130.0f);
    } else if (v == V_CRASH) {
        s_c.env = 0.5f * g;
    } else {
        s_res += s_m.last; s_m.last = 0.0f; s_m.ph = 0.0f; s_m.env = 0.85f * g; s_m.inc = (pct >= 100u ? 1600.0f : 1067.0f) / 48000.0f;
    }
}

HOT static void tick(int offset)
{
    const uint32_t p = s_act.pattern, d = s_div[p];
    if (s_tick % d == 0u) {
        const uint8_t *g = s_grid[p][s_tick / d];
        for (uint32_t v = 0; v < NV; v++) {
            uint32_t a = g[v];
            if (a == VEL_FIRST) a = s_first ? 100u : 0u;
            if (a) { DRUMS_ON_HIT(v, a, offset); hit(v, a); }
        }
    }
    if (++s_tick >= DR_TICKS) { s_tick = 0; s_first = 0; }
}

HOT static void render(float *b, int n)           /* adds all sounding voices */
{
    if (s_k.env > 0.0f) {                         /* kick: sine falling from 260 to 50 Hz plus a short noise tick */
        float ph = s_k.ph, f = s_k.f, e = s_k.env, t = s_k.tick, y = 0.0f;
        uint32_t r = s_rng;
        for (int i = 0; i < n; i++) {
            y = sin1(ph) * e;
            b[i] += y + noise(&r) * t;
            ph += f + 50.0f / 48000.0f; if (ph >= 1.0f) ph -= 1.0f;
            f *= DECAY(16.0f); e *= DECAY(95.0f); t *= DECAY(1.2f);
        }
        if (e < ENV_END) { e = 0.0f; t = 0.0f; y = 0.0f; }
        s_rng = r; s_k.ph = ph; s_k.f = f; s_k.env = e; s_k.tick = t; s_k.last = y;
    }
    if (s_s.e2 > 0.0f) {                          /* snare: two drum-head modes plus high-passed noise */
        float p1 = s_s.p1, p2 = s_s.p2, e1 = s_s.e1, e2 = s_s.e2, lp = s_s.lp, y = 0.0f;
        uint32_t r = s_rng;
        for (int i = 0; i < n; i++) {
            const float w = noise(&r);
            lp += 0.16f * (w - lp);
            y = (sin1(p1) + 0.6f * sin1(p2)) * e1;
            b[i] += y + (w - lp) * e2;
            p1 += 188.0f / 48000.0f; if (p1 >= 1.0f) p1 -= 1.0f;
            p2 += 331.0f / 48000.0f; if (p2 >= 1.0f) p2 -= 1.0f;
            e1 *= DECAY(38.0f); e2 *= DECAY(62.0f);
        }
        if (e2 < ENV_END) { e1 = 0.0f; e2 = 0.0f; y = 0.0f; }
        s_rng = r; s_s.p1 = p1; s_s.p2 = p2; s_s.e1 = e1; s_s.e2 = e2; s_s.lp = lp; s_s.last = y;
    }
    if (s_h.env > 0.0f || s_c.env > 0.0f) {       /* cymbals: six detuned squares and noise, high-passed */
        uint32_t m0 = s_met[0], m1 = s_met[1], m2 = s_met[2], m3 = s_met[3], m4 = s_met[4], m5 = s_met[5], r = s_rng;
        float he = s_h.env, y1 = s_h.y1, x1 = s_h.x1, y2 = s_h.y2, x2 = s_h.x2, ce = s_c.env, cy = s_c.y1, cx = s_c.x1;
        const float hd = s_h.dec;
        for (int i = 0; i < n; i++) {
            m0 += PH(821.0); m1 += PH(1217.0); m2 += PH(1478.0); m3 += PH(2091.0); m4 += PH(2160.0); m5 += PH(3203.0);
            const uint32_t q = (m0 >> 31) + (m1 >> 31) + (m2 >> 31) + (m3 >> 31) + (m4 >> 31) + (m5 >> 31);     /* 0..6 */
            const float x = ((float)(int32_t)q - 3.0f) * 0.22f + noise(&r) * 0.7f;
            y1 = 0.55f * (y1 + x - x1); x1 = x;   /* two first-order high-passes, about 6 kHz */
            y2 = 0.55f * (y2 + y1 - x2); x2 = y1;
            cy = 0.72f * (cy + x - cx); cx = x;   /* crash: one high-pass, about 3 kHz */
            b[i] += y2 * he * 1.6f + cy * ce;
            he *= hd; ce *= DECAY(420.0f);
        }
        if (he < ENV_END) he = 0.0f;
        if (ce < ENV_END) ce = 0.0f;
        s_met[0] = m0; s_met[1] = m1; s_met[2] = m2; s_met[3] = m3; s_met[4] = m4; s_met[5] = m5; s_rng = r;
        s_h.env = he; s_h.y1 = y1; s_h.x1 = x1; s_h.y2 = y2; s_h.x2 = x2; s_c.env = ce; s_c.y1 = cy; s_c.x1 = cx;
    }
    if (s_m.env > 0.0f) {                         /* metronome click: short sine burst, higher on beat 1 */
        float ph = s_m.ph, e = s_m.env, y = 0.0f;
        const float inc = s_m.inc;
        for (int i = 0; i < n; i++) {
            y = sin1(ph) * e; b[i] += y;
            ph += inc; if (ph >= 1.0f) ph -= 1.0f;
            e *= DECAY(9.0f);
        }
        if (e < ENV_END) { e = 0.0f; y = 0.0f; }
        s_m.ph = ph; s_m.env = e; s_m.last = y;
    }
}

HOT static float slew(float v, float to, float step)
{
    return to > v + step ? v + step : to < v - step ? v - step : to;
}

HOT int drums_beat(float *beat)
{
    if (!s_live || !s_act.on || s_act.start != s_started) return 0;
    const uint32_t t = s_tick ? s_tick - 1u : DR_TICKS - 1u;      /* s_tick is the next one */
    *beat = ((float)t + (float)s_phase * (1.0f / (float)DR_UNIT)) * (8.0f / (float)DR_TICKS);
    return 1;
}

HOT int drums_mix(float *l, float *r, int n, float gain)
{
    static float bus[DR_BLOCK];
    if (s_act_seq != s_stage_seq) { s_act = s_stage; s_act_seq = s_stage_seq; }
    if (s_act.start != s_started) {               /* switched on (also off and on again between two blocks): beat 1 now */
        s_started = s_act.start;
        s_tick = 0; s_first = 1; s_phase = DR_UNIT;
        if (!s_live) { s_live = 1; s_run = 1.0f; s_lvl = s_act.level * gain; }      /* from silence: no fade needed */
    }
    if (!s_live) return 0;

    for (int i = 0; i < n; i++) bus[i] = 0.0f;
    for (int i = 0; i < n;) {
        int m = n - i;
        if (s_act.on) {
            if (s_phase >= DR_UNIT) { s_phase -= DR_UNIT; tick(i); }
            const uint32_t need = DR_UNIT - s_phase, bpm = s_act.bpm;
            if (bpm * (uint32_t)m > need) m = (int)((need + bpm - 1u) / bpm);        /* at most one division per tick */
            s_phase += bpm * (uint32_t)m;
        }
        render(bus + i, m);
        i += m;
    }

    /* fade out in 5 ms, back in within one block; level and MASTER glide */
    const float run1 = slew(s_run, s_act.on ? 1.0f : 0.0f, s_act.on ? 1.0f : 0.125f);
    const float lvl1 = slew(s_lvl, s_act.level * gain, SLEW);
    float g = s_run * s_lvl, rest = s_res;
    const float dg = (run1 * lvl1 - g) * (1.0f / DR_BLOCK);
    for (int i = 0; i < n; i++) {
        float x = bus[i] + rest;
        rest *= DECAY(0.7f);
        if (x > 1.5f) x = 1.5f;
        if (x < -1.5f) x = -1.5f;
        x *= 1.0f - x * x * (4.0f / 27.0f);       /* soft limit: slope 1 around 0, exactly +-1 at +-1.5 */
        g += dg;
        const float y = x * g;
        l[i] += y; r[i] += y;
    }
    s_res = rest < 1e-6f && rest > -1e-6f ? 0.0f : rest;
    s_run = run1; s_lvl = lvl1;
    if (!s_act.on && run1 <= 0.0f) { s_live = 0; voices_clear(); }
    return 1;
}
