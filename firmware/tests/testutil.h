/* Shared by the PC tests of drums, effects and looper: result lines, WAV files, a synthetic plucked guitar. */
#pragma once
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

static int fails;
static void ok(int c, const char *fmt, ...)
{
    va_list l; va_start(l, fmt); printf("%s ", c ? "ok  " : "FAIL"); vprintf(fmt, l); putchar('\n'); va_end(l);
    if (!c) fails++;
}
static const char *g_dir;
/* interleaved stereo, 48 kHz, 16 bit */
static void wav2(const char *name, const float *x, uint32_t frames)
{
    if (!g_dir) return;
    char p[600]; snprintf(p, sizeof p, "%s/%s.wav", g_dir, name);
    FILE *f = fopen(p, "wb"); if (!f) { perror(p); exit(2); }
    uint32_t h[11] = { 0x46464952, 36 + frames * 4, 0x45564157, 0x20746D66, 16, 1 | 2 << 16, 48000, 192000, 4 | 16 << 16, 0x61746164, frames * 4 };
    fwrite(h, 4, 11, f);
    for (uint32_t i = 0; i < frames * 2; i++) { float v = x[i]; v = v > 1 ? 1 : v < -1 ? -1 : v; int16_t s = (int16_t)lrintf(v * 32767.0f); fwrite(&s, 2, 1, f); }
    fclose(f);
}
static uint32_t g_seed = 1;
static float rnd(void) { g_seed = g_seed * 1664525u + 1013904223u; return (float)(int32_t)g_seed * (1.0f / 2147483648.0f); }
/* Karplus-Strong string, added to x */
static void pluck(float *x, uint32_t n, uint32_t at, float hz, float amp, float sec)
{
    static float d[2048]; const double per = 48000.0 / hz - 0.5; const uint32_t L = (uint32_t)per; const float fr = (float)(per - L);
    float lp = 0;
    for (uint32_t i = 0; i <= L; i++) { lp += 0.35f * (rnd() - lp); d[i] = lp; }
    float mean = 0; for (uint32_t i = 0; i <= L; i++) mean += d[i]; mean /= (float)(L + 1);
    float pk = 0; for (uint32_t i = 0; i <= L; i++) { d[i] -= mean; if (fabsf(d[i]) > pk) pk = fabsf(d[i]); }
    const float g = powf(0.001f, 1.0f / (sec * hz)); uint32_t p = 0; float last = 0;
    for (uint32_t i = at; i < n; i++) {
        const uint32_t q = (p + 1) % (L + 1), q2 = (q + 1) % (L + 1);
        const float a = d[q] * fr + d[q2] * (1 - fr);        /* fractional period */
        const float y = g * 0.5f * (a + last); last = a;
        x[i] += amp / pk * d[p]; d[p] = y; p = q;
    }
}
/* 8 s: single notes, then chords, last second quiet decay */
static void guitar(float *x, uint32_t n)
{
    static const float note[8] = { 110.0f, 164.8f, 196.0f, 246.9f, 220.0f, 164.8f, 146.8f, 123.5f }, ch[2][4] = { { 110.0f, 164.8f, 220.0f, 277.2f }, { 98.0f, 146.8f, 196.0f, 246.9f } };
    memset(x, 0, n * sizeof *x); g_seed = 7;
    for (int i = 0; i < 8; i++) pluck(x, n, (uint32_t)i * 18000u, note[i], 0.14f, 1.6f);
    for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) pluck(x, n, 156000u + (uint32_t)c * 84000u + (uint32_t)k * 500u, ch[c][k], 0.09f, 3.0f);
}
static double rms(const float *x, uint32_t n) { double e = 0; for (uint32_t i = 0; i < n; i++) e += (double)x[i] * x[i]; return sqrt(e / n); }
