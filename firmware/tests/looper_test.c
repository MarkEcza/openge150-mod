/* PC test of src/looper.c: alone against a simple model that keeps the loop in plain arrays, and in src/chain.c. */
#include "testutil.h"
#include "looper_host.c"
#include "chain.h"
#include "drums.h"
#include "tuner.h"

#define SEC 48000u
static uint32_t *mem;
static uint64_t g_t;                                             /* frames since the start: the input is a function of time */
static float inl(uint64_t t) { return 0.25f * sinf((float)(2 * M_PI * (double)(t * 331 % 48000) / 48000.0)); }
static float inr(uint64_t t) { return 0.20f * sinf((float)(2 * M_PI * (double)(t * 557 % 48000) / 48000.0)); }
static int g_mute;
static float outl[90 * SEC], outr[90 * SEC];
static looper_status_t st;
/* n blocks; playback only (without the live signal) in outl/outr */
static void run(uint32_t blocks)
{
    for (uint32_t b = 0; b < blocks; b++) {
        float a[32], c[32], l[32], r[32];
        for (int i = 0; i < 32; i++) { a[i] = g_mute ? 0 : inl(g_t + i); c[i] = g_mute ? 0 : inr(g_t + i); l[i] = r[i] = 0; }
        looper_mix(l, r, a, c, 32, 1.0f, 1.0f);
        if (b * 32 + 32 <= sizeof outl / 4) { memcpy(outl + b * 32, l, sizeof l); memcpy(outr + b * 32, r, sizeof r); }
        g_t += 32;
    }
    looper_get(&st);
}
static void press(unsigned a, uint32_t blocks) { looper_action(a); run(blocks); }
static float kink(const float *x, uint32_t a, uint32_t b) { float m = 0; for (uint32_t i = a + 2; i < b; i++) { const float d = fabsf(x[i] - 2 * x[i - 1] + x[i - 2]); if (d > m) m = d; } return m; }
static void fresh(void) { looper_init(mem); looper_set_level(80); g_mute = 0; run(1); }

static void states(void)
{
    static const char *n[6] = { "not available", "empty", "recording", "playing", "overdub", "stopped" };
    looper_init(0); run(1); int good = st.state == 0; looper_action(1); run(4); good &= st.state == 0 && st.len == 0;
    ok(good, "no memory: state stays 'not available', actions do nothing");
    struct { unsigned a; int want, fl; } seq[] = {
        { 2, 1, 0 }, { 3, 1, 0 }, { 4, 1, 0 }, { 1, 2, 0 }, { 3, 2, 0 }, { 1, 3, 0 }, { 3, 3, 0 }, { 1, 4, 1 }, { 1, 3, 1 }, { 3, 3, 2 }, { 3, 3, 1 }, { 2, 5, 1 }, { 2, 5, 1 },
        { 3, 5, 2 }, { 3, 5, 1 }, { 1, 3, 1 }, { 1, 4, 1 }, { 3, 3, 2 }, { 1, 4, 1 }, { 2, 5, 1 }, { 4, 1, 0 }, { 1, 2, 0 }, { 2, 5, 0 }, { 1, 3, 0 }, { 4, 1, 0 }, { 1, 2, 0 }, { 4, 1, 0 } };
    fresh(); int bad = 0;
    for (unsigned i = 0; i < sizeof seq / sizeof *seq; i++) { press(seq[i].a, 200); if (st.state != seq[i].want || st.flags != seq[i].fl) { printf("  step %u action %u: %s flags %u, expected %s %d\n", i, seq[i].a, n[st.state], st.flags, n[seq[i].want], seq[i].fl); bad++; } }
    ok(!bad, "state machine: %u steps, also stop/undo/clear when there is nothing to do", (unsigned)(sizeof seq / sizeof *seq));
}
static void length(void)
{
    static const uint32_t bl[3] = { 1500, 2347, 9001 };
    for (int k = 0; k < 3; k++) {
        fresh(); looper_action(1); run(bl[k]); looper_action(1); run(1);
        const uint32_t L = st.len; run(80 * 1500 - 1);
        uint32_t bad = 0, cnt = 0; const uint64_t N = 80ull * SEC - 32;
        for (uint64_t i = L; i + L < N; i++) { cnt++; if (outl[i] != outl[i + L] || outr[i] != outr[i + L]) bad++; }
        ok(L == bl[k] * 32 && !bad && st.len == L, "length: recorded %u frames, loop %u, %u samples repeat exactly over 80 s (%u differ)", bl[k] * 32, L, cnt, bad);
    }
    fresh(); looper_action(1); run(4); looper_action(1); run(400);
    ok(st.state == 3 && st.len == 4800, "very short press: loop is 0.1 s (%u frames)", st.len);
}
static void content(void)
{
    /* the loop is the input, sample for sample, except for the seam */
    fresh(); const uint64_t t0 = g_t; looper_action(1); run(1500); looper_action(1); run(1500 * 2);
    float e = 0; for (uint32_t i = 48000 + 256; i < 96000; i++) { const float d = fabsf(outl[i] - inl(t0 + i - 48000)), f = fabsf(outr[i] - inr(t0 + i - 48000)); if (d > e) e = d; if (f > e) e = f; }
    ok(e < 1.0f / 32768, "loop content is the input (largest error %.1e = rounding to 16 bit)", e);
    /* seam: 331 and 557 Hz do not fit into the loop; the seam must not be rougher than the tone */
    fresh(); looper_action(1); run(1507); looper_action(1); run(1507 * 3);
    const uint32_t L = 1507 * 32; const float in = kink(outl, L + 4000, L + 9000), se = kink(outl, 2 * L - 600, 2 * L + 600);
    ok(se < in * 1.15f + 3e-4f, "seam: kink %.5f, inside the loop %.5f", se, in);
}
static void overdub(void)
{
    /* overdub from the middle over 2.6 rounds, against a model in float */
    fresh(); static float ml[SEC * 2], m2[SEC * 2];
    looper_action(1); run(1000); looper_action(1); run(1000 * 2);
    const uint32_t L = 32000; for (uint32_t i = 0; i < L; i++) ml[i] = outl[L + i];
    run(333); const uint32_t p0 = st.pos; memcpy(m2, ml, sizeof m2);
    looper_action(1); const uint64_t t0 = g_t; run(2600); looper_action(1); run(1);
    for (uint32_t i = 0; i < 2600 * 32 + 256; i++) { float g = i < 256 ? (i + 1) / 256.0f : i >= 2600 * 32 ? 1 - (i + 1 - 2600 * 32) / 256.0f : 1; g = g * g * (3 - 2 * g); m2[(p0 + i) % L] += inl(t0 + i) * g; }
    ok(st.state == 3 && st.flags == 1, "overdub ended: playing, undo possible");
    run(40); const uint32_t p1 = st.pos; run(1000);
    float e = 0; for (uint32_t i = 0; i < L; i++) { const float d = fabsf(outl[i] - m2[(p1 + i) % L]); if (d > e) e = d; }
    ok(e < 1.2e-4f, "2.6 rounds of overdub from the middle: largest error %.1e", e);
    /* undo: exactly the old loop; redo: exactly the new one */
    static float dubbed[SEC]; for (uint32_t i = 0; i < L; i++) dubbed[(p1 + i) % L] = outl[i];
    press(3, 40); uint32_t p = st.pos; int fl = st.flags; run(1000); uint32_t bad = 0;
    for (uint32_t i = 0; i < L; i++) if (outl[i] != ml[(p + i) % L]) bad++;
    ok(!bad && fl == 2, "undo: every sample is back as before the overdub (%u differ)", bad);
    press(3, 40); p = st.pos; fl = st.flags; run(1000); bad = 0; for (uint32_t i = 0; i < L; i++) if (outl[i] != dubbed[(p + i) % L]) bad++;
    ok(!bad && fl == 1, "redo: every sample of the overdub is back (%u differ)", bad);
    /* a second overdub after undo builds on what is heard; undoing it leads back to that */
    press(3, 40); press(1, 700); press(1, 40); press(3, 40); p = st.pos; run(1000); bad = 0; for (uint32_t i = 0; i < L; i++) if (outl[i] != ml[(p + i) % L]) bad++;
    ok(!bad, "undo, new overdub, undo: the first loop again (%u differ)", bad);
    /* a third layer makes the second one final */
    press(3, 40); p = st.pos; run(1000); static float two[SEC]; for (uint32_t i = 0; i < L; i++) two[(p + i) % L] = outl[i];
    press(1, 1200); press(3, 40); p = st.pos; run(1000); bad = 0; for (uint32_t i = 0; i < L; i++) if (outl[i] != two[(p + i) % L]) bad++;
    ok(!bad && st.state == 3, "undo during an overdub ends it and takes back only this one (%u differ)", bad);
    /* 20 silent overdub rounds change nothing */
    p = st.pos; g_mute = 1; press(1, 20000); press(1, 40); p = st.pos; run(1000); bad = 0; for (uint32_t i = 0; i < L; i++) if (outl[i] != two[(p + i) % L]) bad++;
    ok(!bad, "20 rounds of silent overdub: no change (%u samples differ)", bad); g_mute = 0;
}
static void limit(void)
{
    fresh(); looper_action(1); run(80 * 1500 - 1); const int a = st.state; run(1); const int b = st.state; run(1);
    ok(a == 2 && b == 3 && st.len == LOOPER_MAX_FRAMES, "80 s: recording ends by itself and plays (%u frames)", st.len);
    looper_action(1); run(80 * 1500 + 100); looper_action(1); run(40); press(3, 40);
    ok(st.state == 3 && st.flags == 2 && mem[2 * LOOPER_MAX_FRAMES] == 0x12345678u, "overdub over 80 s + undo: nothing written behind the 30.72 MB");
}
static void clicks(void)
{
    static const char *nm[] = { "play from stop", "stop", "undo", "overdub on", "overdub off", "clear" }; int bad = 0;
    for (int k = 0; k < 6; k++) {
        fresh(); looper_action(1); run(1500); looper_action(1); run(1600); looper_action(1); run(1500); looper_action(1); run(300);
        if (k == 0) press(2, 100);
        if (k == 4) press(1, 300);
        run(100); const float ref = kink(outl, 0, 3200);
        static const unsigned ac[6] = { 1, 2, 3, 1, 1, 4 }; looper_action(ac[k]); run(100);
        const float at = kink(outl, 0, 3200), lim = (k == 0 ? 0.002f : ref) * 1.2f + 6e-4f;
        if (at > lim) { printf("  %s: kink %.5f, limit %.5f\n", nm[k], at, lim); bad++; }
    }
    ok(!bad, "no clicks: play, stop, undo, overdub on/off, clear");
    fresh(); looper_action(1); run(1500); looper_action(1); run(1600); looper_set_level(0); run(10);
    ok(outl[319] == 0, "level 0 is silent"); looper_set_level(80);
}
static void fuzz(void)
{
    fresh(); g_seed = 5; int bad = 0;
    for (int i = 0; i < 60000; i++) {
        const uint32_t r = (g_seed >> 9); rnd(); if (r % 7 == 0) looper_action(r % 41 == 0 ? 4 : 1 + (r >> 5) % 3);
        run(1 + (r >> 9) % 9);
        if (st.state < 1 || st.state > 5 || (st.len && st.pos >= st.len && st.state != 2) || st.len > LOOPER_MAX_FRAMES || (st.state > 2 && st.len < 4800)) bad++;
        for (int k = 0; k < 32; k++) if (!(fabsf(outl[k]) <= 1.01f)) bad++;
    }
    ok(!bad && mem[2 * LOOPER_MAX_FRAMES] == 0x12345678u, "60000 steps of random foot switches: state, position and memory limits hold (%d errors)", bad);
}
static void in_chain(void)
{
    /* no drums in the loop; playback follows MASTER; the recording does not */
    static float a[SEC], b[SEC]; float x[32], l[32], r[32];
    looper_init(mem); looper_set_level(80); chain_init(); chain_params_t p; chain_get_params(&p); p.amp_on = false; p.out_db = -6; p.master_db = 0; chain_set_params(&p);
    for (int pass = 0; pass < 2; pass++) {
        looper_action(4); for (int i = 0; i < 32; i++) x[i] = 0; for (int i = 0; i < 100; i++) chain_process(x, l, r, 32);
        p.master_db = pass ? -12.0f : 0; p.out_db = -6 + p.master_db; chain_set_params(&p);
        if (pass) { drums_set_level(100); drums_set_on(1); }
        g_t = 0; looper_action(1);
        for (int k = 0; k < 1500; k++, g_t += 32) { for (int i = 0; i < 32; i++) x[i] = inl(g_t + i); chain_process(x, l, r, 32); }
        drums_set_on(0); looper_action(1); for (int i = 0; i < 32; i++) x[i] = 0;
        for (int k = 0; k < 1500; k++) chain_process(x, l, r, 32);
        for (int k = 0; k < 1500; k++) { chain_process(x, l, r, 32); memcpy((pass ? b : a) + k * 32, l, sizeof l); }
    }
    float e = 0, m = 0; for (uint32_t i = 512; i < SEC; i++) { const float d = fabsf(a[i] * 0.2511886f - b[i]); if (d > e) e = d; if (fabsf(a[i]) > m) m = fabsf(a[i]); }
    ok(e < 5e-5f && m > 0.1f, "in the chain: drums are not recorded, playback follows MASTER once (-12 dB, largest error %.1e)", e);
    tuner_set(1); for (int k = 0; k < 40; k++) chain_process(x, l, r, 32); float t = 0; for (int i = 0; i < 32; i++) t += fabsf(l[i]);
    tuner_set(0); ok(t == 0, "tuner on: loop is silent");
}
static void demo(void)
{
    if (!g_dir) return;
    static float g[8 * SEC], w[2 * 24 * SEC]; guitar(g, 8 * SEC); fresh(); g_seed = 11;
    for (uint32_t b = 0; b < 24 * 1500; b++) {                    /* 4 s recorded, overdub 8..12 s, undo 16 s, redo 20 s */
        if (b == 0 || b == 6000 || b == 12000 || b == 18000) looper_action(1);
        if (b == 24000 || b == 30000) looper_action(3);
        float a[32], l[32]; for (int i = 0; i < 32; i++) l[i] = a[i] = b < 6000 ? g[b * 32 + i] : b >= 12000 && b < 18000 ? g[3 * SEC + (b - 12000) * 32 + i] : 0;
        float r[32]; memcpy(r, l, sizeof r); looper_mix(l, r, a, a, 32, 1, 1);
        for (int i = 0; i < 32; i++) { w[2 * (b * 32 + i)] = l[i]; w[2 * (b * 32 + i) + 1] = r[i]; }
    }
    wav2("looper_record_play_overdub_undo_redo", w, 24 * SEC);
}
int main(int argc, char **argv)
{
    g_dir = argc > 1 ? argv[1] : 0;
    mem = malloc(LOOPER_MEM_BYTES + 4); if (!mem) return 2;
    memset(mem, 0x5A, LOOPER_MEM_BYTES); mem[2 * LOOPER_MAX_FRAMES] = 0x12345678u;
    states(); length(); content(); overdub(); limit(); clicks(); fuzz(); in_chain(); demo();
    puts(fails ? "FAILED" : "looper: all ok"); return fails != 0;
}
