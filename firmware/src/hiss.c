#include <string.h>
#include "hiss.h"
#define HOT __attribute__((section(".ramfunc")))
#define FAST __attribute__((section(".data")))     /* the data cache is off: a table in flash costs about 1 us per read (v0.7: up to 16 % load) */
#define SPLIT (HISS_BANDS - 1)
#define DEPTH 0.1f                       /* a closed band is 20 dB down */
#define SPAN 8.0f                        /* power: the learned floor stays within +-9 dB of the measured one */
#define WIN 375                          /* 0.25 s in blocks */

/* Low passes without resonance (two equal poles) at 150, 600, 1800 and 4500 Hz: b0 (b1 = 2 b0, b2 = b0), a1, a2. Each band is taken out of the rest, so the sum of all bands is the input itself. */
static float C[SPLIT][3] FAST = {
    { 9.45239057e-05f, -1.96111064f, 0.961488733f }, { 0.00142919944f, -1.84878098f, 0.854497781f },
    { 0.0112003662f, -1.57667287f, 0.621474334f }, { 0.0541699706f, -1.06902227f, 0.285702154f } };
/* mean power of the input noise in each band, measured on the device with nobody playing (31.12.2026, -49.5 dBFS in total) */
static float NOISE[HISS_BANDS] FAST = { 3.63e-07f, 3.47e-07f, 4.69e-07f, 1.17e-06f, 1.21e-05f };

/* power against the noise floor: closed below LO, fully open from HI. The narrow low bands fluctuate more and need more distance. */
static float LO[HISS_BANDS] FAST = { 2.5f, 2.2f, 1.8f, 1.6f, 1.45f }, HI[HISS_BANDS] FAST = { 8.0f, 6.0f, 4.5f, 3.8f, 3.2f };

static float s_z[SPLIT][2], s_g[HISS_BANDS], s_fast[HISS_BANDS], s_slow[HISS_BANDS], s_floor[HISS_BANDS], s_sum[HISS_BANDS];
static int s_win, s_idle, s_run;

void hiss_reset(void)
{
    memset(s_z, 0, sizeof s_z); memset(s_sum, 0, sizeof s_sum); s_win = 0; s_idle = 1; s_run = 0;
    for (int b = 0; b < HISS_BANDS; b++) { s_g[b] = 1.0f; s_floor[b] = NOISE[b]; s_fast[b] = s_slow[b] = NOISE[b]; }
}

HOT void hiss_process(const float *in, float *out, int n, int on)
{
    if (!on && !s_run) { if (out != in) memcpy(out, in, (size_t)n * sizeof(float)); return; }
    float r[32], y[32], acc[32], p[HISS_BANDS], open = 1.0f;
    s_run = 1;
    for (int i = 0; i < n; i++) { r[i] = in[i]; acc[i] = 0.0f; }
    for (int b = 0; b < HISS_BANDS; b++) {
        float e = 0.0f;
        if (b < SPLIT) {
            const float b0 = C[b][0], a1 = C[b][1], a2 = C[b][2]; float z1 = s_z[b][0], z2 = s_z[b][1];
            for (int i = 0; i < n; i++) {
                const float x = r[i], bx = b0 * x, v = bx + z1;
                z1 = 2.0f * bx - a1 * v + z2; z2 = bx - a2 * v;
                y[i] = v; r[i] = x - v; e += v * v;
            }
            s_z[b][0] = z1; s_z[b][1] = z2;
        } else for (int i = 0; i < n; i++) { y[i] = r[i]; e += r[i] * r[i]; }
        e /= (float)n; p[b] = e;
        /* a clear rise opens at once; otherwise the average over some 25 ms decides, so that the noise itself does not make the band flutter */
        s_fast[b] += (e - s_fast[b]) * 0.027f;
        if (e > s_floor[b] * 10.0f && e > s_fast[b]) s_fast[b] = e;
        float t = (s_fast[b] / s_floor[b] - LO[b]) / (HI[b] - LO[b]);
        t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
        if (!on) t = 1.0f;
        const float tgt = DEPTH + (1.0f - DEPTH) * t, g0 = s_g[b];
        float g1 = g0 + (tgt - g0) * (tgt > g0 ? 0.35f : 0.006f);              /* opens in about 2 ms, closes in about 110 ms */
        if (g1 > 0.9999f) g1 = 1.0f;
        const float d = (g1 - g0) / (float)n; float g = g0;
        for (int i = 0; i < n; i++) { g += d; acc[i] += y[i] * (g - 1.0f); }   /* only what is taken away: with all bands open the input stays bit-identical */
        s_g[b] = g1; if (g1 < open) open = g1;
    }
    for (int i = 0; i < n; i++) out[i] = in[i] + acc[i];
    if (!on && open >= 1.0f) { s_run = 0; return; }
    /* learn the noise floor in steps of 0.25 s, only while the whole input is quiet: playing never counts as noise */
    for (int b = 0; b < HISS_BANDS; b++) { s_sum[b] += p[b]; if (p[b] > NOISE[b] * 60.0f) s_idle = 0; }
    if (++s_win < WIN) return;
    for (int b = 0; b < HISS_BANDS; b++) { s_slow[b] = s_sum[b] / (float)WIN; s_sum[b] = 0.0f; if (s_slow[b] > NOISE[b] * SPAN) s_idle = 0; }
    if (s_idle) for (int b = 0; b < HISS_BANDS; b++) {
        float f = s_floor[b] + (s_slow[b] - s_floor[b]) * (s_slow[b] < s_floor[b] ? 0.3f : 0.1f);
        if (f < NOISE[b] / SPAN) f = NOISE[b] / SPAN;
        s_floor[b] = f;
    }
    s_win = 0; s_idle = 1;
}
