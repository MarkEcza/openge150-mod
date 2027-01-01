/* Changing amp, cab, level or on/off while a note rings must not pop. A pop is a jump: the largest second difference of the output around the change may not exceed
 * that of the settled sound before and after it. Also: the gap is short, the new sound is the same as after a fresh start, and settings that arrive one by one count as one change. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "chain.h"
#include "effects.h"
#define B 900                                                      /* blocks before and after the change, 0.6 s each */
static float w[2][1871], ir[2][560], l[2 * B * 32], q[2 * B * 32]; static int fails;
static void ok(int c, const char *f, ...) { va_list a; va_start(a, f); printf(c ? "ok   " : "FAIL "); vprintf(f, a); puts(""); va_end(a); fails += !c; }
static float jump(const float *y, int a, int b) { float m = 0; for (int i = a * 32; i < b * 32; i++) m = fmaxf(m, fabsf(y[i] - 2 * y[i - 1] + y[i - 2])); return m; }
static float peak(const float *y, int a, int b) { float m = 0; for (int i = a * 32; i < b * 32; i++) m = fmaxf(m, fabsf(y[i])); return m; }
static void start(void) { effects_init(); chain_init(); chain_load_ir48(1, ir[0], 560); chain_load_ir48(2, ir[1], 560); chain_set_model(w[0], -3.0f); }
static void play(float *o, int a, int b) { float x[32], r[32]; for (int k = a; k < b; k++) { for (int i = 0; i < 32; i++) x[i] = 0.12f * sinf(6.2831853f * 200.0f * (float)((k * 32 + i) % 48000) / 48000.0f); chain_process(x, o + k * 32, r, 32); } }
int main(int c, char **v)
{
    FILE *f = fopen(v[c - 1], "rb"); static unsigned char pk[200000]; const size_t n = fread(pk, 1, sizeof pk, f); fclose(f); (void)n;
    unsigned off; memcpy(&off, pk + 64 + 40, 4); memcpy(w[0], pk + off, sizeof w[0]); memcpy(w[1], w[0], sizeof w[0]); w[1][1870] *= -0.8f; w[1][1869] += 0.05f;      /* a second amp: other polarity, level and resting value */
    for (int i = 0; i < 560; i++) { ir[0][i] = expf(-i * 0.03f) * cosf(i * 0.2f) * 0.3f; ir[1][i] = -expf(-i * 0.02f) * cosf(i * 0.11f) * 0.3f; }
    chain_params_t A; start(); chain_get_params(&A); A.amp_on = true; A.cab_on = true; A.ir_slot = 1; A.ir_slot_r = -1; A.out_db = -6; A.in_gain_db = 0; A.gate_on = false;
    static const char *name[] = { "amp", "cab", "amp off", "cab off", "second cab", "level -20 dB", "gain +15 dB", "amp + cab + level, one after the other" };
    for (int t = 0; t < 8; t++) {
        chain_params_t p = A; int model = 0;
        if (t == 0 || t == 7) model = 1;
        if (t == 1 || t == 7) p.ir_slot = 2;
        if (t == 2) p.amp_on = false;
        if (t == 3) p.cab_on = false;
        if (t == 4) p.ir_slot_r = 2;
        if (t == 5) p.out_db = -26;
        if (t == 6) p.in_gain_db = 15;
        if (t == 7) p.out_db = 0;
        start(); chain_set_params(&p); if (model) chain_set_model(w[1], 2.0f); play(q, 0, 2 * B);                    /* the new sound from the start */
        start(); chain_set_params(&A); play(l, 0, B);
        if (t == 7) { chain_params_t s = A; s.out_db = 0; chain_set_params(&s); play(l, B, B + 3); chain_set_model(w[1], 2.0f); play(l, B + 3, B + 9); s.ir_slot = 2; chain_set_params(&s); play(l, B + 9, 2 * B); }
        else { if (model) chain_set_model(w[1], 2.0f); chain_set_params(&p); play(l, B, 2 * B); }
        const float lim = fmaxf(jump(l, B - 200, B), jump(q, 2 * B - 200, 2 * B)), j = jump(l, B, B + 400); float e = 0; for (int i = (2 * B - 200) * 32; i < 2 * B * 32; i++) e = fmaxf(e, fabsf(l[i] - q[i]));
        int gap = 0; const float low = 0.05f * fminf(peak(l, B - 200, B), peak(q, 2 * B - 200, 2 * B)); for (int k = B; k < 2 * B - 8; k++) gap += peak(l, k, k + 8) < low;
        ok(j < lim * 1.15f && e < 2e-3f && gap < 240, "%-40s jump %.4f, settled sound %.4f; %3.0f ms silent; differs from a fresh start by %.0e", name[t], j, lim, gap * 0.667, e);
    }
    puts(fails ? "FAILED" : "switch: all ok"); return fails != 0;
}
