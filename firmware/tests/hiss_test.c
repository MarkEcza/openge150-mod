/* Hiss filter: off = bit-identical, idle noise goes down, playing stays, no clicks when switched, floor is learnt only while nobody plays; and all 16 cab slots work. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "hiss.h"
#include "chain.h"
#define N (48000 * 12)
static float x[N], y[N], nz[N]; static int fails; static unsigned rs = 1;
static void ok(int c, const char *f, ...) { va_list a; va_start(a, f); printf(c ? "ok   " : "FAIL "); vprintf(f, a); puts(""); va_end(a); fails += !c; }
static float rnd(void) { float s = 0; for (int i = 0; i < 12; i++) { rs = rs * 1664525u + 1013904223u; s += (float)(rs >> 8) / 16777216.0f; } return s - 6.0f; }
static double db(const float *p, int a, int b) { double s = 0; for (int i = a; i < b; i++) s += (double)p[i] * p[i]; return 10 * log10(s / (b - a) + 1e-20); }
static void run(int a, int b, int on) { for (int i = a; i < b; i += 32) hiss_process(x + i, y + i, 32, on); }
int main(void)
{
    for (int i = 0; i < N; i++) nz[i] = rnd() * 0.00335f;                        /* -49.5 dBFS white, as measured */
    memcpy(x, nz, sizeof x); hiss_reset(); run(0, N, 0); ok(!memcmp(x, y, sizeof x), "off: bit-identical");
    static const float gain[3] = { 0.5f, 1.0f, 2.0f };
    for (int k = 0; k < 3; k++) {
        for (int i = 0; i < N; i++) x[i] = nz[i] * gain[k];
        hiss_reset(); run(0, N, 1); const double d = db(y, N - 96000, N) - db(x, N - 96000, N);
        ok(d < -14, "idle noise at %+.0f dB: %.1f dB after 10 s", 20 * log10(gain[k]), d);
    }
    /* chord with all bands well above the noise: unchanged; afterwards the noise is quiet again within half a second */
    static const float f[5] = { 110, 330, 1100, 3000, 7000 };
    for (int i = 0; i < N; i++) { float s = 0; if (i > 96000 && i < 384000) for (int k = 0; k < 5; k++) s += 0.04f * sinf(6.2831853f * f[k] * (float)(i % 48000) / 48000.0f); x[i] = s + nz[i]; }
    hiss_reset(); run(0, N, 1); double e = 0; for (int i = 100800; i < 384000; i++) e += pow(y[i] - x[i], 2);
    e = 10 * log10(e / 283200 + 1e-20) - db(x, 100800, 384000); ok(e < -60, "6 s chord: difference %.0f dB", e);
    ok(db(y, 432000, N) - db(x, 432000, N) < -14, "noise 1 s after the chord: %.1f dB (playing was not learnt as noise)", db(y, 432000, N) - db(x, 432000, N));
    /* since v0.14 the input is some 60 dB quieter than where learning starts: the floor follows, and then quiet notes pass */
    for (int i = 0; i < N; i++) { x[i] = nz[i] * 0.0012f; if (i > N - 96000) x[i] += 0.00004f * sinf(6.2831853f * 220.0f * (float)(i % 48000) / 48000.0f); }
    hiss_reset(); run(0, N, 1); ok(db(y, N - 192000, N - 100000) - db(x, N - 192000, N - 100000) < -14, "input noise of %.0f dB: %.1f dB after 8 s", db(x, 0, 48000), db(y, N - 192000, N - 100000) - db(x, N - 192000, N - 100000));
    ok(fabs(db(y, N - 48000, N) - db(x, N - 48000, N)) < 0.5, "a note at -91 dB above it: %+.2f dB", db(y, N - 48000, N) - db(x, N - 48000, N));
    /* notes played quietly for 10 s (each fades, every 1.2 s the next) are not learnt */
    for (int i = 0; i < N; i++) { const int k = i % 57600; x[i] = nz[i] * 0.01f + 0.004f * expf(-(float)k / 30000.0f) * sinf(6.2831853f * 196.0f * (float)(i % 48000) / 48000.0f); }
    hiss_reset(); run(0, N, 1); ok(fabs(db(y, N - 57600, N) - db(x, N - 57600, N)) < 0.5, "12 s of quiet notes: %+.2f dB at the end", db(y, N - 57600, N) - db(x, N - 57600, N));
    /* strength and threshold */
    static const int sg[4] = { 0, 25, 50, 100 }; double rd[4];
    for (int k = 0; k < 4; k++) { memcpy(x, nz, sizeof x); hiss_config((unsigned)sg[k], 0); hiss_reset(); run(0, N, 1); rd[k] = db(y, N - 96000, N) - db(x, N - 96000, N); if (!k) ok(!memcmp(x, y, sizeof x), "strength 0: bit-identical"); }
    ok(rd[1] < -7 && rd[1] > -12 && rd[2] < -14 && rd[2] > -22 && rd[3] < rd[2] - 6, "strength 25, 50, 100: %.1f, %.1f, %.1f dB", rd[1], rd[2], rd[3]);
    double th[3]; for (int k = 0; k < 3; k++) { for (int i = 0; i < N; i++) x[i] = nz[i] * (i > N / 2 ? 2.2f : 1.0f); hiss_config(50, (k - 1) * 9); hiss_reset(); run(0, N, 1); th[k] = db(y, N / 2 + 24000, N / 2 + 96000) - db(x, N / 2 + 24000, N / 2 + 96000); }
    ok(th[0] > -1 && th[2] < -14 && th[1] > th[2], "noise that gets 7 dB louder, threshold -9, 0, +9: %.1f, %.1f, %.1f dB", th[0], th[1], th[2]);
    hiss_config(50, 0);
    /* switching must not click: largest step stays that of the noise */
    memcpy(x, nz, sizeof x); hiss_reset(); float st = 0, sx = 0; for (int i = 0; i < N; i += 32) hiss_process(x + i, y + i, 32, i / 24000 & 1);
    for (int i = 1; i < N; i++) { st = fmaxf(st, fabsf(y[i] - y[i - 1])); sx = fmaxf(sx, fabsf(x[i] - x[i - 1])); }
    ok(st <= sx * 1.05f, "on and off 24 times: largest step %.4f, of the input %.4f", st, sx);
    hiss_process(x, y, 32, 0); int same = 0; for (int i = 0; i < 48000; i += 32) { hiss_process(x + i, y + i, 32, 0); same = !memcmp(x + i, y + i, 128); } ok(same, "off again: bit-identical after 1 s");
    /* cab slots: slot k delays by k + 1 samples */
    chain_init(); int bad = 0;
    for (int k = 0; k < 16; k++) { float h[32] = { 0 }; h[k + 1] = 1; chain_load_ir48(k, h, 32); }
    for (int k = 0; k < 16; k++) {
        chain_params_t p; chain_get_params(&p); p.amp_on = false; p.cab_on = true; p.ir_slot = k; p.ir_slot_r = 15 - k; p.out_db = p.master_db = 0; chain_set_params(&p);
        float i[32] = { 0 }, l[32], r[32]; for (int b = 0; b < 80; b++) chain_process(i, l, r, 32);      /* the change of cab fades: 54 blocks */
        i[0] = 0.5f; chain_process(i, l, r, 32); bad += fabsf(l[k + 1] - 0.5f) > 1e-3f || fabsf(r[16 - k] - 0.5f) > 1e-3f;
    }
    ok(!bad, "all 16 cab slots play, left and right (%d wrong)", bad);
    puts(fails ? "FAILED" : "hiss: all ok"); return fails != 0;
}
