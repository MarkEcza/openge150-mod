/* Effect blocks: FX (compressor, boost, auto wah, foot wah, whammy, synth lead, synth bass, arpeggio, pitch arp, octaver, swell, bit crush),
 * DRIVE (overdrive, distortion, fuzz), MOD (chorus, flanger, phaser, tremolo, rotary, ring mod, slicer), DELAY (digital, analog, ping pong,
 * reverse), REVERB (room, hall, plate, shimmer). Own algorithms, float only.
 *
 * Rules that hold for every block:
 *  - Settings are smoothed (about 8 ms), so no change makes a click. On/off fades over 16 audio blocks (10.7 ms). A new type fades
 *    out, starts with empty memory and fades in. Delay lines get their input through the same fade.
 *  - Off and faded out: the block returns before it reads or writes a sample.
 *  - exp2, sin and divisions run a few times per audio block, never per sample.
 *  - Every feedback path has a gain below 1 at all frequencies and all settings, so everything decays.
 *  - Recursive filters get a constant of 1e-20 or are flushed once per block: no denormal numbers in long tails.
 * Memory: DELAY and REVERB run at 24 kHz. Delay lines are 16 bit with 12 dB headroom (left OCRAM, right DTCM). No SDRAM.
 * The whammy keeps 85 ms of the guitar in OCRAM (float) and 69 ms at 12 kHz for its period search in DTCM.
 * Everything the audio touches is in ITCM/DTCM/OCRAM: tables carry a .data section, or GCC would leave them in the slow flash. */
#include <string.h>
#include "effects.h"

#define HOT __attribute__((section(".ramfunc")))
#define INL static inline __attribute__((always_inline))
#define DTCM_TAB __attribute__((section(".data.effects")))
#define N 32                                      /* audio block */
#define H 16                                      /* the same block at 24 kHz */
#define FS 48000.0f
#define TINY 1e-20f
#define DB(x) ((x) * 0.166096405f)                /* dB -> exponent of 2 */

/* ---------------------------------------------------------------- maths */
INL float ex2(float x)                            /* 2^x, relative error < 1e-5 */
{
    if (x < -100.0f) x = -100.0f;
    if (x > 60.0f) x = 60.0f;
    int i = (int)x; if ((float)i > x) i--;
    const float f = x - (float)i;
    union { float f; int i; } u;
    u.f = 1.0f + f * (0.693147182f + f * (0.240226507f + f * (0.0555041087f + f * (0.00961812911f + f * 0.0014882f))));
    u.i += i << 23;
    return u.f;
}
INL float lg2(float x)                            /* log2, x > 0, error < 0.01 */
{
    union { float f; int i; } u; u.f = x;
    const float e = (float)((u.i >> 23) - 128);
    u.i = (u.i & 0x007FFFFF) | 0x3F800000;
    return e + (-0.34484843f * u.f + 2.02466578f) * u.f - 0.67487759f;
}
INL float sin1(float p)                           /* sin(2 pi p), 0 <= p < 2, error < 1e-3 */
{
    if (p >= 1.0f) p -= 1.0f;
    float x = p < 0.5f ? p : p - 0.5f;            /* half wave as a parabola, then corrected */
    x = 16.0f * x * (0.5f - x);
    x = x * (0.775f + 0.225f * x);
    return p < 0.5f ? x : -x;
}
INL float absf(float x) { return x < 0.0f ? -x : x; }
INL float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
INL float flush(float x) { return absf(x) < 1e-15f ? 0.0f : x; }
INL float onepole(float hz, float fs) { return 1.0f - ex2(-9.06472028f * hz / fs); }       /* 1 - exp(-2 pi f / fs) */
INL float soft(float x)                           /* cubic: slope 1 at 0, reaches +-1 at +-1.5 with slope 0 */
{
    x = clampf(x, -1.5f, 1.5f);
    return x - 0.148148148f * x * x * x;
}
INL float level_gain(float p)                     /* Level: 0 = silent, 0.5 = unity, 1 = +15 dB */
{
    return p <= 0.5f ? 4.0f * p * p : ex2(DB(30.0f) * (p - 0.5f));
}

/* ---------------------------------------------------------------- half-band filters (2:1), length 4M-1, own Kaiser design */
#define M1 6                                      /* 48 <-> 96 kHz: flat to 18 kHz, -67 dB from 34 kHz */
#define M2 2                                      /* 96 <-> 192 kHz */
#define M3 10                                     /* 24 <-> 48 kHz: flat to 10 kHz, -46 dB from 14 kHz */
static float s_h1[M1] DTCM_TAB = { -0.001062007f, 0.005727762f, -0.016676371f, 0.039210421f, -0.089587838f, 0.312388033f };
static float s_h2[M2] DTCM_TAB = { -0.031250000f, 0.281250000f };
static float s_h3[M3] DTCM_TAB = { -0.000514296f, 0.001653610f, -0.003718400f, 0.007106416f, -0.012363820f, 0.020359736f,
                                   -0.032801735f, 0.054036588f, -0.100099023f, 0.316340923f };

/* sum of h[j] * (x[j] + x[2m-1-j]) for two neighbouring outputs at once: every sample is loaded once and the two sums do not wait for each other */
INL void sym2(const float *h, int m, const float *x, float *o0, float *o1)
{
    float a = 0.0f, b = 0.0f, lo = x[0], hi = x[2 * m];
#pragma GCC unroll 10
    for (int j = 0; j < m; j++) {
        const float l1 = x[j + 1], h1 = x[2 * m - 1 - j];
        a += h[j] * (lo + h1); b += h[j] * (l1 + hi);
        lo = l1; hi = h1;
    }
    *o0 = a; *o1 = b;
}
/* n in (even), 2n out; hist holds the last 2M-1 inputs */
INL void hb_up(const float *h, int m, float *hist, const float *in, float *out, int n)
{
    float b[2 * M3 - 1 + 2 * N];
    const int k = 2 * m - 1;
    for (int i = 0; i < k; i++) b[i] = hist[i];
    for (int i = 0; i < n; i++) b[k + i] = in[i];
    for (int i = 0; i < n; i += 2) {
        const float *x = b + i;                   /* x[k] = newest */
        float a0, a1; sym2(h, m, x, &a0, &a1);
        out[2 * i] = 2.0f * a0; out[2 * i + 1] = x[m]; out[2 * i + 2] = 2.0f * a1; out[2 * i + 3] = x[m + 1];
    }
    for (int i = 0; i < k; i++) hist[i] = b[n + i];
}
/* 2n in, n out (even); hist: 2M-1 odd inputs, then M-1 even inputs */
INL void hb_down(const float *h, int m, float *hist, const float *in, float *out, int n)
{
    float o[2 * M3 - 1 + 2 * N], e[M3 - 1 + 2 * N];
    const int k = 2 * m - 1;
    for (int i = 0; i < k; i++) o[i] = hist[i];
    for (int i = 0; i < m - 1; i++) e[i] = hist[k + i];
    for (int i = 0; i < n; i++) { e[m - 1 + i] = in[2 * i]; o[k + i] = in[2 * i + 1]; }
    for (int i = 0; i < n; i += 2) {
        float a0, a1; sym2(h, m, o + i, &a0, &a1);
        out[i] = a0 + 0.5f * e[i]; out[i + 1] = a1 + 0.5f * e[i + 1];
    }
    for (int i = 0; i < k; i++) hist[i] = o[n + i];
    for (int i = 0; i < m - 1; i++) hist[k + i] = e[n + i];
}

/* ---------------------------------------------------------------- settings: main context -> audio */
typedef struct { bool on; unsigned char type; float p[3]; } set_t;
static set_t s_stage[EFFECTS_BLOCKS], s_set[EFFECTS_BLOCKS];
static volatile unsigned s_stage_seq, s_set_seq;

typedef struct { int type; float w, q[3], p[3]; bool fresh; } run_t;  /* w: fade 0..1; p: smoothed settings (two poles, q in between) */
static run_t s_run[EFFECTS_BLOCKS];

void effects_set(int b, bool on, unsigned type, unsigned p0, unsigned p1, unsigned p2)
{
    if (b < 0 || b >= EFFECTS_BLOCKS) return;
    static const unsigned char last[EFFECTS_BLOCKS] = { 11, 2, 6, 3, 3 };
    const unsigned tmax = last[b];
    set_t s;
    s.on = on; s.type = (unsigned char)(type > tmax ? tmax : type);
    if (b == EFF_DELAY) s.p[0] = (float)(p0 < 20u ? 20u : p0 > 1000u ? 1000u : p0);          /* ms */
    else s.p[0] = (float)(p0 > 100u ? 100u : p0) * 0.01f;
    s.p[1] = (float)(p1 > 100u ? 100u : p1) * 0.01f;
    s.p[2] = (float)(p2 > 100u ? 100u : p2) * 0.01f;
    __asm__ volatile("cpsid i");
    s_stage[b] = s; s_stage_seq++;
    __asm__ volatile("cpsie i");
}

static volatile float s_ped_stage = 1.0f;         /* expression pedal, 0 heel .. 1 toe: foot wah and whammy */
void effects_pedal(float pos) { s_ped_stage = clampf(pos, 0.0f, 1.0f); }

/* One step of on/off, type change and smoothing. Returns 0 when the block is out of the signal path. *a, *b = share at the start and
 * the end of this audio block; r->fresh = start with empty memory. */
INL int step(run_t *r, const set_t *s, float *a, float *b)
{
    bool want = s->on && s->type == r->type;
    r->fresh = false;
    if (r->w == 0.0f) {
        if (!s->on) return 0;
        r->type = s->type; r->fresh = want = true;
        for (int i = 0; i < 3; i++) r->p[i] = r->q[i] = s->p[i];
    }
    if (s->type == r->type) for (int i = 0; i < 3; i++) {
        const float d = s->p[i] - r->q[i];
        r->q[i] = absf(d) < 1e-4f ? s->p[i] : r->q[i] + 0.16f * d;
        const float e = r->q[i] - r->p[i];
        r->p[i] = absf(e) < 1e-4f ? r->q[i] : r->p[i] + 0.16f * e;
    }
    *a = r->w * r->w * (3.0f - 2.0f * r->w);      /* S-curve, exactly 0 and 1 at the ends */
    r->w = want ? (r->w < 1.0f ? r->w + 0.0625f : 1.0f) : r->w - 0.0625f;
    *b = r->w * r->w * (3.0f - 2.0f * r->w);
    return 1;
}

/* ---------------------------------------------------------------- beat clock, note starts */
/* Position in 2^-24 beats, modulo 48 beats: every note length below fits into 48 beats a whole number of times. */
#define BEAT 16777216u
static volatile unsigned s_bpm = 100;
static struct { unsigned pos; float sync; } s_ck = { 0, -1.0f };
void effects_tempo(unsigned bpm) { s_bpm = bpm < 40u ? 40u : bpm > 240u ? 240u : bpm; }
HOT void effects_clock(float beat) { s_ck.sync = beat; }
INL void clock_step(void)
{
    s_ck.pos += (unsigned)((float)s_bpm * ((float)N / (60.0f * FS) * (float)BEAT) + 0.5f);
    if (s_ck.sync >= 0.0f) s_ck.pos += 48u * BEAT + (unsigned)((((int)(s_ck.sync * (float)BEAT) - (int)(s_ck.pos % (8u * BEAT))) << 5) >> 5);       /* nearest place with the phase of the drums */
    s_ck.pos %= 48u * BEAT;
}
/* Speed 0, 10 .. 100: 1/2, 1/4., 1/4, 1/8., 1/4T, 1/8, 1/16., 1/8T, 1/16, 1/16T, 1/32; as steps in 48 beats */
static short s_div48[11] DTCM_TAB = { 24, 32, 48, 64, 72, 96, 128, 144, 192, 288, 384 };
INL int tenth(float p) { return ((int)(p * 100.0f + 0.5f) + 5) / 10; }
INL int clock_index(unsigned from, int n)         /* steps of 1/n since from */
{
    const unsigned d = s_ck.pos >= from ? s_ck.pos - from : s_ck.pos + 48u * BEAT - from;
    return (int)((float)d * (1.0f / (48.0f * (float)BEAT)) * (float)n + 1e-4f);
}

/* A picked string: the level jumps above what is left of the last note */
static struct { float p; int hold; } s_on;
INL float peak(const float *x) { float p = 0.0f; for (int i = 0; i < N; i++) { const float a = absf(x[i]); if (a > p) p = a; } return p; }
INL bool onset(float pk, float ratio)
{
    const float p = s_on.p;
    s_on.p = pk > p ? pk : p * 0.985f + 1e-9f;    /* 45 ms */
    if (s_on.hold > 0) { s_on.hold--; return false; }
    if (pk < 0.005f || pk < ratio * p) return false;
    s_on.hold = 75;                               /* 50 ms */
    return true;
}

/* Arpeggio: semitones above the played note. A new note starts at the first one; the steps follow the beat clock (with the drums: on their grid). */
typedef struct { signed char n, s[8]; } arp_t;
static arp_t s_arp[11] DTCM_TAB = {
    { 2, { 0, 12 } }, { 4, { 0, 7, 12, 7 } }, { 4, { 0, 4, 7, 12 } }, { 4, { 0, 3, 7, 12 } }, { 6, { 0, 3, 7, 12, 7, 3 } }, { 4, { 0, 5, 7, 12 } },
    { 8, { 0, 4, 7, 11, 12, 11, 7, 4 } }, { 8, { 0, 3, 7, 10, 12, 10, 7, 3 } }, { 8, { 0, 3, 6, 9, 12, 9, 6, 3 } }, { 8, { 0, 3, 5, 7, 10, 12, 15, 12 } }, { 8, { 0, 12, 24, 12, 7, 19, 0, 24 } },
};
static struct { unsigned org; int i0, i, div; float env; } s_ar;
INL bool arp_step(bool start, const float *p, float *semi)      /* true: a new step begins */
{
    const int n = s_div48[tenth(p[1])]; const arp_t *a = &s_arp[tenth(p[0])];
    if (start || n != s_ar.div) { s_ar.org = s_ck.sync >= 0.0f ? 0u : s_ck.pos; s_ar.div = n; s_ar.i0 = clock_index(s_ar.org, n); s_ar.i = s_ar.i0 - 1; }
    const int i = clock_index(s_ar.org, n); const bool edge = i != s_ar.i;
    if (edge) { if (i < s_ar.i) s_ar.i0 += i - s_ar.i - 1; s_ar.i = i; s_ar.env = 1.0f; }       /* the clock starts over after 48 beats: the pattern goes on */
    else s_ar.env *= ex2((float)n * (float)s_bpm * (-1.9f * (float)N / (48.0f * 60.0f * FS)));
    int k = (i - s_ar.i0) % a->n; if (k < 0) k += a->n;
    *semi = (float)a->s[k];
    return edge;
}

/* ---------------------------------------------------------------- FX */
static struct {
    float gr, gain;                               /* compressor: reduction in dB, gain */
    float lp, g0, g1, g2;                         /* boost: tone filter, gains of the last block */
    float env, ic1, ic2;                          /* auto wah, foot wah */
    float pq, ped;                                /* pedal position, smoothed (two poles, about 8 ms) */
} s_fx;

/* ---- Whammy: the pedal bends the pitch up to the chosen interval. A read position runs through the last 85 ms faster or slower than the
 * input. When it gets too close to the newest sample (or too far away) it jumps by a whole number of periods of the note, cross-faded, so
 * the two parts fit together. The period is the lag with the highest normalised correlation, searched all the time in small portions. */
#define WB 4096                                   /* input memory, 48 kHz */
#define WW 192                                    /* correlation window at 12 kHz: 16 ms */
#define WL0 48                                    /* lags 4 .. 40 ms: periods of single notes, and the common period of many chords */
#define WL1 480
#define WPB 24                                    /* lags per audio block */
#define WD (WW + WL1 + 8 * ((WL1 - WL0 + WPB - 1) / WPB + 1))
static float s_wb[WB] __attribute__((section(".ocram")));
static float s_wd[WD];
static float s_wh_iv[11] DTCM_TAB = { -24, -12, -5, 5, 7, 12, 14, 16, 17, 19, 24 };        /* p0 = 0, 10 .. 100: semitones at the toe */
/* correlation of w[0 .. 191] with itself, lag .. lag + 3 samples earlier: every sample is loaded once */
INL void corr4(const float *a, int lag, float *c)
{
    float c0 = 0.0f, c1 = 0.0f, c2 = 0.0f, c3 = 0.0f; const float *b = a - lag; float b1 = b[-1], b2 = b[-2], b3 = b[-3];
    for (int i = 0; i < WW; i += 2) {
        const float y = a[i], b0 = b[i], z = a[i + 1], bn = b[i + 1];
        c0 += y * b0; c1 += y * b1; c2 += y * b2; c3 += y * b3;
        c0 += z * bn; c1 += z * b0; c2 += z * b1; c3 += z * b2;
        b3 = b1; b2 = b0; b1 = bn;
    }
    c[0] = c0; c[1] = c1; c[2] = c2; c[3] = c3;
}
static struct {
    int wp, fill, xf, nx;                         /* xf: blocks left of the running cross-fade of nx blocks */
    float d0, d1, semi, mix, lev, ct;             /* delay of the two read positions in samples; mix: 0 at the heel, then the input passes */
    float i1, i2, t1, t2;                         /* filters before and after */
    int age, lag, bl; float period, e0, e, best, c, cb, ca, cn; bool nxt;               /* search */
    float g; bool last;                           /* share of the new position */
    float hp, up, gs, gu;                         /* octaver: rectifier, levels */
} s_wh;

HOT static __attribute__((noinline)) void whammy_search(const float *x)
{
    memmove(s_wd, s_wd + 8, (WD - 8) * sizeof(float));
    for (int i = 0; i < 8; i++) s_wd[WD - 8 + i] = 0.25f * (x[4 * i] + x[4 * i + 1] + x[4 * i + 2] + x[4 * i + 3]) + TINY;
    s_wh.age += 8;
    if (s_wh.lag >= WL1) {                        /* next search: starts at the newest sample */
        const float *a = s_wd + WD - WW;
        float e0 = 1e-12f, e = 1e-12f;
        for (int i = 0; i < WW; i++) { e0 += a[i] * a[i]; e += a[i - WL0] * a[i - WL0]; }
        s_wh.age = 0; s_wh.lag = s_wh.bl = WL0; s_wh.e0 = e0; s_wh.e = e; s_wh.best = 0.0f; s_wh.c = s_wh.cb = s_wh.ca = s_wh.cn = 0.0f; s_wh.nxt = false;
    }
    const float *a = s_wd + WD - WW - s_wh.age;   /* window; a[i - lag] is compared with a[i] */
    int lag = s_wh.lag;
    for (int k = 0; k < WPB && lag < WL1; k += 4, lag += 4) {
        float c[4]; corr4(a, lag, c);
        for (int j = 0; j < 4; j++) {
            const int l = lag + j; const float v = c[j];
            if (s_wh.nxt) { s_wh.cn = v; s_wh.nxt = false; }
            const float q = v > 0.0f ? v * v / (s_wh.e > 1e-12f ? s_wh.e : 1e-12f) * (1.0f - 0.0004f * (float)(l - WL0)) : 0.0f;   /* nearly equal: the shorter one */
            if (q > s_wh.best) { s_wh.best = q; s_wh.bl = l; s_wh.ca = s_wh.c; s_wh.cb = v; s_wh.nxt = true; }
            s_wh.c = v;
            s_wh.e += a[-l - 1] * a[-l - 1] - a[WW - 1 - l] * a[WW - 1 - l];
        }
    }
    s_wh.lag = lag;
    if (lag >= WL1 && s_wh.best > 1e-9f) {        /* done: a parabola through the three points gives the fraction */
        const float den = s_wh.ca - 2.0f * s_wh.cb + s_wh.cn;
        const float f = (s_wh.ca != 0.0f && s_wh.cn != 0.0f && den < 0.0f) ? clampf(0.5f * (s_wh.ca - s_wh.cn) / den, -0.5f, 0.5f) : 0.0f;
        s_wh.period = 4.0f * ((float)s_wh.bl + f);
    }
}
INL void whammy_read(float d, float ratio, float *o)
{
    float b[N * 4 + 16];                          /* ratio is at most 4 */
    if (d < 3.0f) d = 3.0f;
    const int ib = -(int)d - 2, n = (int)(31.0f * ratio) + 6, z = -s_wh.fill - ib;       /* first sample; those older than the start are silent */
    const int e = N - ib < n ? N - ib : n;        /* the newest sample is e - 1: nothing behind it is written yet, so it is held */
    int p = (s_wh.wp + ib) & (WB - 1);
    for (int k = 0; k < e; k++) { b[k] = k < z ? 0.0f : s_wb[p]; p = (p + 1) & (WB - 1); }
    for (int k = e; k < n; k++) b[k] = b[e - 1];
    float pos = -d - (float)ib;
    for (int i = 0; i < N; i++) {
        const int k = (int)pos; const float f = pos - (float)k, a = b[k - 1], c = b[k], e = b[k + 1], g = b[k + 2];
        const float c1 = 0.5f * (e - a), c2 = a - 2.5f * c + 2.0f * e - 0.5f * g, c3 = 0.5f * (g - a) + 1.5f * (c - e);
        o[i] = ((c3 * f + c2) * f + c1) * f + c;
        pos += ratio;
    }
}
/* The same machine plays the whammy (type 4), the pitch arpeggio (8: the interval comes from the pattern, every step is accented) and the
 * octaver (9: an octave down beside the guitar, an octave up from a rectifier). */
HOT static __attribute__((noinline)) void whammy_run(float *x, run_t *r, float w, float w1)
{
    const int type = r->type;
    const float lev = level_gain(r->p[2]), ct = type == 4 ? onepole(1500.0f * ex2(3.6f * r->p[1]), FS) : type == 8 ? 0.9f : 0.145f;
    float want = -12.0f, acc = 1.0f;
    if (type == 4) want = s_wh_iv[tenth(s_set[EFF_FX].p[0])] * s_fx.ped;
    else if (type == 8) {
        if (r->fresh) { memset(&s_on, 0, sizeof s_on); memset(&s_ar, 0, sizeof s_ar); }
        arp_step(onset(peak(x), 1.5f), s_set[EFF_FX].p, &want);
        acc = 0.4f + 0.9f * s_ar.env;
    }
    if (r->fresh) {
        memset(&s_wh, 0, sizeof s_wh); memset(s_wd, 0, sizeof s_wd); memset(s_wb, 0, sizeof s_wb);     /* OCRAM holds anything after power-on */
        s_wh.d0 = 12.0f; s_wh.period = 480.0f; s_wh.lag = WL1; s_wh.semi = want; s_wh.lev = lev * acc; s_wh.ct = ct;
    }
    s_wh.semi += (type == 8 ? 0.6f : 0.25f) * (want - s_wh.semi);
    const float ratio = ex2(s_wh.semi * (1.0f / 12.0f)), c = (ratio - 1.0f) * (float)N;    /* c: samples the delay shrinks per block */
    /* low pass on the way in: what would end above 24 kHz must not come back as other notes */
    const float hz = ratio > 1.0f ? 18000.0f / ratio : 18000.0f, u = 6.5449847e-5f * hz, t = u * (1.0f + 0.333333f * u * u);
    const float a1 = 1.0f / (1.0f + t * (t + 1.414f)), a2 = t * a1, a3 = t * a2;
    float i1 = s_wh.i1, i2 = s_wh.i2;
    float *wb = s_wb + s_wh.wp;                   /* wp is a multiple of N */
    for (int i = 0; i < N; i++) {
        const float v3 = x[i] - i2, v1 = a1 * i1 + a2 * v3, v2 = i2 + a2 * i1 + a3 * v3;
        i1 = 2.0f * v1 - i1; i2 = 2.0f * v2 - i2; wb[i] = v2 * (w + (w1 - w) * (1.0f / N) * (float)(i + 1)) + TINY;         /* starts from silence without a step */
    }
    s_wh.i1 = flush(i1); s_wh.i2 = flush(i2);
    whammy_search(x);

    const bool bend = absf(s_wh.semi) > 0.03f;    /* heel: the untouched input */
    const float m0 = s_wh.mix;
    s_wh.mix = bend ? (m0 < 1.0f ? m0 + 0.125f : 1.0f) : (m0 > 0.0f ? m0 - 0.125f : 0.0f);
    float y[N] = { 0 };
    if (m0 > 0.0f || s_wh.mix > 0.0f) {
        if (s_wh.xf == 0) {
            const int nx = absf(c) > 40.0f ? 4 : 8; const float need = absf(c) * (float)(nx + 1), p = s_wh.period;
            float j = p; while (j < need) j += p;
            if (c > 0.0f && s_wh.d0 - need < 8.0f) { s_wh.d1 = s_wh.d0 + j; s_wh.xf = s_wh.nx = nx; }
            else if (c <= 0.0f && s_wh.d0 > j + 8.0f) { s_wh.d1 = s_wh.d0 - j; s_wh.xf = s_wh.nx = nx; }
        }
        whammy_read(s_wh.d0, ratio, y);
        if (s_wh.xf) {
            if (c > 0.0f && s_wh.d0 - 2.0f * c < 8.0f) s_wh.last = true;             /* the pedal moved so fast that the old position runs out: end the fade in this block */
            float y1[N], g = s_wh.g; const float dg = s_wh.last ? (1.0f - g) * (1.0f / N) : 1.0f / (float)(s_wh.nx * N);
            whammy_read(s_wh.d1, ratio, y1);
            for (int i = 0; i < N; i++) { g += dg; y[i] += g * (y1[i] - y[i]); }
            s_wh.g = g;
            if (--s_wh.xf == 0 || s_wh.last) { s_wh.d0 = s_wh.d1; s_wh.xf = 0; s_wh.g = 0.0f; s_wh.last = false; }
        }
        s_wh.d0 = clampf(s_wh.d0 - c, 3.0f, (float)(WB - 256)); s_wh.d1 = clampf(s_wh.d1 - c, 3.0f, (float)(WB - 256));
    } else { s_wh.d0 = 12.0f; s_wh.xf = 0; s_wh.g = 0.0f; s_wh.last = false; s_wh.t1 = s_wh.t2 = 0.0f; }
    s_wh.wp = (s_wh.wp + N) & (WB - 1);
    s_wh.fill = s_wh.fill + N > WB - N ? WB - N : s_wh.fill + N;

    const float dw = (w1 - w) * (1.0f / N), dl = (lev * acc - s_wh.lev) * (1.0f / N), dm = (s_wh.mix - m0) * (1.0f / N), dc = (ct - s_wh.ct) * (1.0f / N);
    float l = s_wh.lev, m = m0, t1 = s_wh.t1, t2 = s_wh.t2, k = s_wh.ct;
    if (type == 9) {
        const float sub1 = 1.2f * r->p[0], up1 = 2.2f * r->p[1]; float hp = s_wh.hp, u = s_wh.up, sub = r->fresh ? sub1 : s_wh.gs, up = r->fresh ? up1 : s_wh.gu;
        const float ds = (sub1 - sub) * (1.0f / N), du = (up1 - up) * (1.0f / N); s_wh.gs = sub1; s_wh.gu = up1;
        for (int i = 0; i < N; i++) {
            w += dw; l += dl; sub += ds; up += du;
            t1 += k * (y[i] - t1); t2 += k * (t1 - t2);
            const float a = absf(x[i]); hp += 0.02f * (a - hp); u += 0.35f * (a - hp - u);        /* full-wave rectified: twice the frequency */
            x[i] += w * (l * (x[i] + 2.0f * soft(0.5f * (sub * t2 + up * u))) - x[i]);
        }
        s_wh.lev = lev; s_wh.t1 = flush(t1); s_wh.t2 = flush(t2); s_wh.hp = flush(hp); s_wh.up = flush(u);
        return;
    }
    for (int i = 0; i < N; i++) {
        w += dw; l += dl; m += dm; k += dc;
        t1 += k * (y[i] - t1); t2 += k * (t1 - t2);
        x[i] += w * (l * (x[i] + m * (t2 - x[i])) - x[i]);
    }
    s_wh.lev = lev * acc; s_wh.ct = ct; s_wh.t1 = flush(t1); s_wh.t2 = flush(t2);
}

/* ---- Note tracker for the synth: the lag (0.6 .. 17 ms) at which the last 16 ms look most like what came before, a new answer every 4.7 ms.
 * Of several nearly equal lags the shortest is the period; its multiples then give the exact value. For single notes, 60 Hz to 1.6 kHz. */
#define TL0 7
#define TL1 203
#define TPB 28
static float s_tq[TL1 + 1];
static struct { float l1, l2, e0, e, cur, cand; int age, lag, wait; bool ok, got; } s_tr;   /* cur: log2 of the frequency in Hz */
INL float log2x(float x) { const float y = lg2(x); return y + (x * ex2(-y) - 1.0f) * 1.44269504f; }
INL float height(int l)                           /* of a peak, between the samples: short periods fall between two lags */
{
    const float a = s_tq[l - 1], b = s_tq[l], c = s_tq[l + 1], d = a - 2.0f * b + c;
    const float h = d < 0.0f ? b - 0.125f * (a - c) * (a - c) / d : b;
    return h > 1.0f ? 1.0f : h;                   /* the parabola overshoots on narrow peaks; a square of a correlation cannot */
}
INL float vertex(int l)                           /* place of the peak between the samples */
{
    const float a = s_tq[l - 1], b = s_tq[l], c = s_tq[l + 1], d = a - 2.0f * b + c;
    return (float)l + (d < 0.0f ? clampf(0.5f * (a - c) / d, -0.5f, 0.5f) : 0.0f);
}
HOT static __attribute__((noinline)) bool track(const float *x)      /* true: s_tr.cur is a new reliable value */
{
    bool res = false;
    memmove(s_wd, s_wd + 8, (WD - 8) * sizeof(float));
    float l1 = s_tr.l1, l2 = s_tr.l2;
    for (int i = 0; i < 8; i++) {
        float s = 0.0f;
        for (int j = 0; j < 4; j++) { l1 += 0.18f * (x[4 * i + j] - l1); l2 += 0.18f * (l1 - l2); s += l2; }
        s_wd[WD - 8 + i] = s + TINY;
    }
    s_tr.l1 = flush(l1); s_tr.l2 = flush(l2);
    s_tr.age += 8;
    if (s_tr.lag >= TL1) {
        const float *a = s_wd + WD - WW; float e0 = 1e-9f, e = 1e-9f;
        for (int i = 0; i < WW; i++) { e0 += a[i] * a[i]; e += a[i - TL0] * a[i - TL0]; }
        s_tr.e0 = e0; s_tr.e = e; s_tr.age = 0; s_tr.lag = TL0;
    }
    const float *a = s_wd + WD - WW - s_tr.age; int lag = s_tr.lag;
    for (int k = 0; k < TPB && lag < TL1; k += 4, lag += 4) {
        float c[4]; corr4(a, lag, c);
        for (int j = 0; j < 4; j++) {
            const int l = lag + j; const float v = c[j];
            s_tq[l] = v > 0.0f ? v * v / (s_tr.e0 * (s_tr.e > 1e-9f ? s_tr.e : 1e-9f)) : 0.0f;
            s_tr.e += a[-l - 1] * a[-l - 1] - a[WW - 1 - l] * a[WW - 1 - l];
        }
    }
    s_tr.lag = lag;
    if (lag < TL1) return false;
    float best = 0.0f; int l = TL0 + 1;
    for (; l < TL1 - 1; l++) if (s_tq[l] > 0.5f && s_tq[l] >= s_tq[l - 1] && s_tq[l] >= s_tq[l + 1]) { const float h = height(l); if (h > best) best = h; }
    if (best < 0.6f || s_tr.e0 < 1e-4f) { s_tr.cand = 0.0f; return false; }
    for (l = TL0 + 1; l < TL1 - 2; l++) if (s_tq[l] > 0.4f && s_tq[l] >= s_tq[l - 1] && s_tq[l] >= s_tq[l + 1] && height(l) >= (l < 24 ? 0.72f : 0.85f) * best) break;       /* above 500 Hz the peaks are only a few lags wide and come out too low */
    float p = vertex(l);
    for (int m = 2; (float)m * p < (float)(TL1 - 3); m++) {
        int c = (int)((float)m * p + 0.5f);
        const int c0 = c; if (s_tq[c0 + 1] > s_tq[c]) c = c0 + 1; if (s_tq[c0 - 1] > s_tq[c]) c = c0 - 1;
        if (height(c) < 0.8f * best || s_tq[c] < s_tq[c - 1] || s_tq[c] < s_tq[c + 1]) break;
        p = vertex(c) / (float)m;
    }
    const float n = log2x(12000.0f / p);
    if (s_tr.ok && absf(n - s_tr.cur) < 0.06f) { s_tr.cur += 0.5f * (n - s_tr.cur); res = true; }     /* bends and vibrato */
    else if (absf(n - s_tr.cand) < 0.06f) { s_tr.cur = n; s_tr.ok = res = true; }                      /* another note: only when seen twice */
    s_tr.cand = n;
    return res;
}

/* ---- Synth voice: two oscillators into a resonant low pass. Lead (5): two saws, glide. Bass (6): square an octave down plus saw, the filter
 * snaps like on an acid bass. Arpeggio (7): saw and square, every step plucked. The loudness follows the string, but more evenly. */
static struct { float ph[2], f, a, fe, g, i1, i2, amp, lev; bool gate; } s_sy;
INL float blep(float t, float dt, float idt)
{
    if (t < dt) { t *= idt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) * idt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
INL float saw(float t, float dt, float idt) { return 2.0f * t - 1.0f - blep(t, dt, idt); }
HOT static __attribute__((noinline)) void synth_run(float *x, run_t *r, float w, float w1)
{
    const int type = r->type; const float lev = level_gain(r->p[2]);
    if (r->fresh) {
        memset(&s_sy, 0, sizeof s_sy); memset(&s_tr, 0, sizeof s_tr); memset(&s_on, 0, sizeof s_on); memset(&s_ar, 0, sizeof s_ar); memset(s_wd, 0, sizeof s_wd);
        s_tr.lag = TL1; s_sy.ph[1] = 0.37f;
    }
    const float pk = peak(x); const bool pick = onset(pk, 1.5f), fresh = track(x);
    /* after a pick the old note holds until the tracker has seen the new one twice in clean samples (17 ms) */
    bool start = false;
    if (pick) { s_tr.wait = 60; s_tr.cand = 0.0f; }
    else if (s_tr.wait > 0) { s_tr.wait--; if ((fresh && s_tr.wait < 35) || s_tr.wait == 0) { s_tr.wait = 0; start = s_tr.ok; } }
    if (s_on.p > 0.005f) s_sy.gate = true; else if (s_on.p < 0.0025f) { s_sy.gate = false; }
    if (s_tr.wait == 0) s_sy.amp = s_sy.gate && s_tr.ok ? s_on.p / (s_on.p + 0.08f) : 0.0f;
    if (!s_sy.gate && s_sy.a < 1e-4f) s_tr.ok = false;

    float semi = 0.0f, env = 1.0f;
    if (type == 7) { const bool e = arp_step(start, s_set[EFF_FX].p, &semi); env = s_ar.env; if (e) s_sy.fe = 1.0f; }
    else if (start) s_sy.fe = 1.0f;
    s_sy.fe *= type == 5 ? 0.9958f : type == 6 ? 0.9935f : 0.99f;       /* 160, 100, 66 ms */
    const float want = s_tr.cur + semi * (1.0f / 12.0f) - (type == 6 ? 1.0f : 0.0f), f0 = s_sy.f;
    const float gl = type == 5 && r->p[1] > 0.005f ? 0.35f * ex2(-6.0f * r->p[1]) : 0.6f;
    s_sy.f = f0 == 0.0f || (start && s_sy.a < 0.01f) ? want : f0 + gl * (want - f0);
    const float hz = clampf(ex2(s_sy.f), 20.0f, 7000.0f), d0 = hz * (type == 5 ? 0.9965f : 1.0f) * (1.0f / FS), d1 = hz * (type == 5 ? 1.0035f : type == 6 ? 2.0f : 1.002f) * (1.0f / FS);
    const float id0 = 1.0f / d0, id1 = 1.0f / d1;

    const float a1 = s_sy.amp * env, a0 = s_sy.a; s_sy.a = a0 + (a1 > a0 ? 0.35f : 0.12f) * (a1 - a0);
    const float cut = type == 7 ? 0.62f : r->p[0], q = type == 6 ? 0.8f + 9.0f * r->p[1] * r->p[1] : type == 5 ? 1.6f : 1.8f, kq = 1.0f / q;
    float fc = 90.0f * ex2(6.6f * cut + (type == 6 ? 2.6f : 1.7f) * s_sy.fe * (0.4f + 0.6f * s_sy.amp));
    if (fc < 1.2f * hz) fc = 1.2f * hz;           /* the note itself always passes */
    fc = clampf(fc, 60.0f, 11000.0f);
    const float u = 6.5449847e-5f * fc, uu = u * u, t = u * (1.0f + uu * (0.333333f + uu * (0.133333f + 0.055f * uu)));
    const float g1 = s_sy.g == 0.0f ? t : s_sy.g; s_sy.g = t;
    float p0 = s_sy.ph[0], p1 = s_sy.ph[1], i1 = s_sy.i1, i2 = s_sy.i2, a = a0;
    const float da = (s_sy.a - a0) * (1.0f / N), dw = (w1 - w) * (1.0f / N), gn = 1.5f * lev * (type == 6 ? 0.135f : type == 5 ? 0.18f : 0.17f);
    float gain = r->fresh ? gn : s_sy.lev; const float dgn = (gn - gain) * (1.0f / N); s_sy.lev = gn;
    for (int j = 0; j < N; j += 8) {
        const float tj = g1 + (t - g1) * (float)(j + 8) * (1.0f / N), b1 = 1.0f / (1.0f + tj * (tj + kq)), b2 = tj * b1, b3 = tj * b2;
        for (int i = j; i < j + 8; i++) {
            float o;
            const float s0 = saw(p0, d0, id0), s1 = saw(p1, d1, id1);
            if (type == 5) o = 0.7f * (s0 + s1);
            else { float h = p0 + 0.5f; if (h >= 1.0f) h -= 1.0f; o = 0.8f * (s0 - saw(h, d0, id0)) + 0.45f * s1; }
            p0 += d0; if (p0 >= 1.0f) p0 -= 1.0f;
            p1 += d1; if (p1 >= 1.0f) p1 -= 1.0f;
            a += da;
            const float v3 = o * a - i2, v1 = b1 * i1 + b2 * v3, v2 = i2 + b2 * i1 + b3 * v3;
            i1 = 2.0f * v1 - i1; i2 = 2.0f * v2 - i2;
            w += dw; gain += dgn; x[i] += w * (gain * soft(v2 * 0.6667f) - x[i]);
        }
    }
    s_sy.ph[0] = p0; s_sy.ph[1] = p1; s_sy.i1 = flush(i1); s_sy.i2 = flush(i2); s_sy.a = flush(s_sy.a);
}

/* ---- Swell (10): every pick fades in like a bow or a volume pedal. Bit crush (11): fewer samples per second, fewer steps. */
static struct { float g, v, h, ph; int fall; } s_lo;
HOT static __attribute__((noinline)) void lofi_run(float *x, run_t *r, float w, float w1)
{
    const float lev = level_gain(r->p[2]), dw = (w1 - w) * (1.0f / N);
    if (r->fresh) { memset(&s_lo, 0, sizeof s_lo); memset(&s_on, 0, sizeof s_on); s_lo.v = lev; }
    if (r->type == 10) {
        const float g0 = s_lo.g * s_lo.g * 1.4f * s_lo.v;
        if (onset(peak(x), 3.0f - 1.8f * r->p[1])) s_lo.fall = 3;
        if (s_lo.fall > 0) s_lo.g *= (float)(--s_lo.fall) * (1.0f / 3.0f);
        else { s_lo.g += (N / FS / 0.03f) * ex2(-6.0f * r->p[0]); if (s_lo.g > 1.0f) s_lo.g = 1.0f; }        /* 30 ms .. 1.9 s */
        const float g1 = s_lo.g * s_lo.g * 1.4f * lev; float g = g0; const float dg = (g1 - g0) * (1.0f / N);
        for (int i = 0; i < N; i++) { g += dg; w += dw; x[i] += w * (x[i] * g - x[i]); }
        s_lo.v = lev;
    } else {
        const float inc = ex2(-5.0f * r->p[0]), st = ex2(11.0f - 9.0f * r->p[1]), ist = 0.25f / st;           /* 48 .. 1.5 kHz; 12 .. 3 bits */
        float h = s_lo.h, ph = s_lo.ph, l = s_lo.v; const float dl = (lev - l) * (1.0f / N);
        for (int i = 0; i < N; i++) {
            ph += inc;
            if (ph >= 1.0f) { ph -= 1.0f; const float y = clampf(4.0f * x[i], -4.0f, 4.0f) * st; h = (float)(int)(y + (y < 0.0f ? -0.5f : 0.5f)) * ist; }
            l += dl; w += dw; x[i] += w * (h * l - x[i]);
        }
        s_lo.h = h; s_lo.ph = ph; s_lo.v = lev;
    }
}

HOT static __attribute__((noinline)) void fx_run(float *x, run_t *r, float w, float w1)
{
    const float dw = (w1 - w) * (1.0f / N), lev = level_gain(r->p[2]), ped0 = s_fx.ped;
    if (r->type >= 5) {
        if (r->type <= 7) synth_run(x, r, w, w1); else if (r->type <= 9) whammy_run(x, r, w, w1); else lofi_run(x, r, w, w1);
        return;
    }
    if (r->type >= 3) {                           /* the pedal arrives in steps */
        const float v = s_ped_stage;
        if (r->fresh) s_fx.pq = s_fx.ped = v;
        s_fx.pq += 0.16f * (v - s_fx.pq); s_fx.ped += 0.16f * (s_fx.pq - s_fx.ped);
        if (absf(v - s_fx.ped) < 1e-4f && absf(v - s_fx.pq) < 1e-4f) s_fx.pq = s_fx.ped = v;
        if (r->type == 4) { whammy_run(x, r, w, w1); return; }
    }
    if (r->type == 0) {                           /* compressor: peak level of the block, 5:1 with a soft knee, gain as a ramp */
        float pk = 1e-6f;
        for (int i = 0; i < N; i++) { const float a = absf(x[i]); if (a > pk) pk = a; }
        const float thr = -12.0f - 30.0f * r->p[0], over = 6.02059991f * lg2(pk) - thr;
        const float red = over <= -4.0f ? 0.0f : over >= 4.0f ? 0.8f * over : 0.05f * (over + 4.0f) * (over + 4.0f);
        if (r->fresh) s_fx.gr = red;
        /* attack 1..60 ms, release 160 ms, both as time constants */
        s_fx.gr += (red - s_fx.gr) * (red > s_fx.gr ? 1.0f - ex2(-0.9617967f * ex2(-5.907f * r->p[1])) : 0.0041580f);
        const float make = thr < -18.0f ? 0.8f * (-18.0f - thr) : 0.0f;         /* a -18 dBFS note keeps its level */
        const float g1 = ex2(DB(make - s_fx.gr)) * lev;
        float g = r->fresh ? g1 : s_fx.gain;
        const float dg = (g1 - g) * (1.0f / N);
        for (int i = 0; i < N; i++) { g += dg; w += dw; x[i] += w * (x[i] * g - x[i]); }
        s_fx.gain = g1;
    } else if (r->type == 1) {                    /* boost: up to +24 dB into soft clipping, tilt tone around 800 Hz */
        const float t = 2.0f * r->p[1] - 1.0f, c = 0.0994f;
        const float a0 = ex2(DB(24.0f) * r->p[0]) * 0.5f, a1 = 2.0f * lev * ex2(-t), a2 = 2.0f * lev * ex2(t);
        if (r->fresh) { s_fx.lp = 0.0f; s_fx.g0 = a0; s_fx.g1 = a1; s_fx.g2 = a2; }
        float g0 = s_fx.g0, g1 = s_fx.g1, g2 = s_fx.g2, lp = s_fx.lp;
        const float d0 = (a0 - g0) * (1.0f / N), d1 = (a1 - g1) * (1.0f / N), d2 = (a2 - g2) * (1.0f / N);
        for (int i = 0; i < N; i++) {
            g0 += d0; g1 += d1; g2 += d2; w += dw;
            const float y = soft(x[i] * g0);
            lp += c * (y - lp);
            x[i] += w * (lp * g1 + (y - lp) * g2 - x[i]);
        }
        s_fx.g0 = a0; s_fx.g1 = a1; s_fx.g2 = a2; s_fx.lp = flush(lp);
    } else {                                      /* auto wah: envelope moves a band pass from 280 Hz to 2.4 kHz; foot wah: the pedal, from 350 Hz to 1.3 .. 4 kHz */
        const bool foot = r->type == 3;
        const float sens = ex2(-1.0f + 6.0f * r->p[0]), q = foot ? 2.0f + 6.0f * r->p[1] : 1.3f + 6.7f * r->p[1] * r->p[1], k = 1.0f / q;
        const float lo = 6.5449847e-5f * (foot ? 350.0f : 280.0f), oct = foot ? 1.9f + 1.6f * r->p[0] : 3.1f, ps = r->fresh ? s_fx.ped : ped0;
        const float gl1 = lev * (1.15f + 0.22f * q), gb1 = gl1 * k;
        if (r->fresh) { s_fx.env = s_fx.ic1 = s_fx.ic2 = 0.0f; s_fx.g0 = gb1; s_fx.g1 = gl1 * 0.12f; }
        float gb = s_fx.g0, gl = s_fx.g1, i1 = s_fx.ic1, i2 = s_fx.ic2;
        const float db = (gb1 - gb) * (1.0f / N), dl = (gl1 * 0.12f - gl) * (1.0f / N);
        for (int j = 0; j < N; j += 8) {
            float pk = 0.0f;
            for (int i = j; i < j + 8; i++) { const float a = absf(x[i]); if (a > pk) pk = a; }
            s_fx.env += (pk - s_fx.env) * (pk > s_fx.env ? 0.035f : 0.0012f);      /* about 5 ms up, 140 ms down */
            float e = s_fx.env * sens; e = e > 1.0f ? 1.0f : e;
            if (foot) e = ps + (s_fx.ped - ps) * (float)(j + 8) * (1.0f / N);
            const float u = lo * ex2(oct * e);    /* pi f / fs, below 0.27 */
            const float t = u * (1.0f + 0.333333f * u * u), a1 = 1.0f / (1.0f + t * (t + k)), a2 = t * a1, a3 = t * a2;
            for (int i = j; i < j + 8; i++) {     /* state-variable filter, trapezoidal: stable for any change of f and Q */
                const float v3 = x[i] - i2, v1 = a1 * i1 + a2 * v3, v2 = i2 + a2 * i1 + a3 * v3;
                i1 = 2.0f * v1 - i1; i2 = 2.0f * v2 - i2;
                gb += db; gl += dl; w += dw;
                x[i] += w * (v1 * gb + v2 * gl - x[i]);
            }
        }
        s_fx.g0 = gb1; s_fx.g1 = gl1 * 0.12f; s_fx.ic1 = flush(i1); s_fx.ic2 = flush(i2); s_fx.env = flush(s_fx.env);
    }
}

/* ---------------------------------------------------------------- DRIVE: clipping at 192 kHz */
static struct {
    float hp, g, t1, t2, x1, dc, out;
    float u1[2 * M1 - 1], u2[2 * M2 - 1], d2[3 * M2 - 2], d1[3 * M1 - 2];
} s_dr;
typedef struct { float hp, g0, g1, bias, second, lo, oct, out, comp; } drive_t;
/* hp: low cut in front (coefficient), g0/g1: gain in dB at Gain 0/100, bias: asymmetry, second: gain of a second clipping stage,
 * lo/oct: tone filter from lo Hz over oct octaves, out: level, comp: part of the gain taken back */
static drive_t s_drive[3] DTCM_TAB = {
    { 0.0461f, 6.0f, 40.0f, 0.12f, 0.0f,  900.0f, 3.0f, 0.36f, 0.35f },             /* overdrive: 360 Hz low cut, soft */
    { 0.0117f, 14.0f, 52.0f, 0.05f, 1.6f, 1100.0f, 2.9f, 0.09f, 0.12f },            /* distortion: 90 Hz, two stages */
    { 0.0052f, 24.0f, 62.0f, 0.32f, 2.6f,  700.0f, 3.2f, 0.055f, 0.03f },            /* fuzz: 40 Hz, nearly square, uneven */
};

HOT static __attribute__((noinline)) void drive_run(float *x, run_t *r, float w, float w1)
{
    const drive_t *d = &s_drive[r->type];
    float y[N], a[2 * N], b[4 * N];
    const float db = d->g0 + (d->g1 - d->g0) * r->p[0], g1 = ex2(DB(db));
    const float o1 = d->out * ex2(-DB(d->comp * (db - d->g0))) * level_gain(r->p[2]);
    const float ct = onepole(d->lo * ex2(d->oct * r->p[1]), FS);
    if (r->fresh) { memset(&s_dr, 0, sizeof s_dr); s_dr.g = g1; s_dr.out = o1; }
    float hp = s_dr.hp, g = s_dr.g;
    const float dg = (g1 - g) * (1.0f / N), chp = d->hp, dry = r->type == 0 ? 1.0f : 0.0f;
    for (int i = 0; i < N; i++) { hp += chp * (x[i] - hp); g += dg; y[i] = (x[i] - hp) * g + dry * x[i]; }
    s_dr.hp = flush(hp); s_dr.g = g1;
    hb_up(s_h1, M1, s_dr.u1, y, a, N);
    hb_up(s_h2, M2, s_dr.u2, a, b, 2 * N);
    const float bias = d->bias, sec = d->second;
    if (sec == 0.0f) for (int i = 0; i < 4 * N; i++) b[i] = soft(b[i] + bias);
    else for (int i = 0; i < 4 * N; i++) b[i] = soft(soft(b[i] + bias) * sec);
    hb_down(s_h2, M2, s_dr.d2, b, a, 2 * N);
    hb_down(s_h1, M1, s_dr.d1, a, y, N);
    float t1 = s_dr.t1, t2 = s_dr.t2, x1 = s_dr.x1, dc = s_dr.dc, o = s_dr.out;
    const float dout = (o1 - o) * (1.0f / N), dw = (w1 - w) * (1.0f / N);
    if (r->fresh) x1 = t1 = t2 = sec == 0.0f ? soft(bias) : soft(soft(bias) * sec);  /* start on the resting level of the clipper */
    for (int i = 0; i < N; i++) {
        t1 += ct * (y[i] - t1); t2 += ct * (t1 - t2);                              /* tone, 12 dB per octave */
        dc = 0.998f * dc + t2 - x1; x1 = t2;                                       /* 15 Hz high pass: takes out the offset */
        o += dout; w += dw;
        x[i] += w * (dc * o - x[i]);
    }
    s_dr.t1 = flush(t1); s_dr.t2 = flush(t2); s_dr.x1 = x1; s_dr.dc = flush(dc); s_dr.out = o1;
}

/* ---------------------------------------------------------------- MOD */
#define ML 1024                                   /* 21 ms per channel */
static float s_ml[2][ML];
static struct { int wp; float ph, dl[2], ap[2][6], fb[2], a[2], g[2], wet, ph2, lp; } s_mod;

INL float herm(const float *b, float pos)         /* 4-point cubic (Hermite) read, pos >= 0 */
{
    const int i = (int)pos; const float f = pos - (float)i;
    const float a = b[(i - 1) & (ML - 1)], c = b[i & (ML - 1)], d = b[(i + 1) & (ML - 1)], e = b[(i + 2) & (ML - 1)];
    const float c1 = 0.5f * (d - a), c2 = a - 2.5f * c + 2.0f * d - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (c - d);
    return ((c3 * f + c2) * f + c1) * f + c;
}

/* Slicer: eight steps, on or off, left and right; bit 0 = first step */
static unsigned char s_slice[11][2] DTCM_TAB = {
    { 0x55, 0x55 }, { 0xAA, 0xAA }, { 0xDD, 0xDD }, { 0x49, 0x49 }, { 0x5B, 0x5B }, { 0x6D, 0x6D }, { 0x55, 0xAA }, { 0x33, 0xCC }, { 0x2D, 0xD2 }, { 0x17, 0xE8 }, { 0x9D, 0x6B } };
/* Rotary (4): the speaker's horn with Doppler and its bass drum. Ring mod (5): times a sine, 30 Hz .. 1.9 kHz. Slicer (6): cuts in time with the drums. */
HOT static __attribute__((noinline)) void modx_run(float *l, float *rr, run_t *r, float w, float w1)
{
    const float dw = (w1 - w) * (1.0f / N), depth = r->p[1], m0 = s_mod.wet, dm = (r->p[2] - m0) * (1.0f / N);
    const int type = r->type;
    s_mod.wet = r->p[2];
    if (type == 4) {
        const float hz = 0.7f * ex2(3.32f * r->p[0]);
        float a = s_mod.ph + hz * (N / FS), b = s_mod.ph2 + 0.83f * hz * (N / FS); if (a >= 1.0f) a -= 1.0f; if (b >= 1.0f) b -= 1.0f;
        s_mod.ph = a; s_mod.ph2 = b;
        float lo[N], *ml = s_ml[0], lp = s_mod.lp, v = w; const int wp0 = s_mod.wp;
        for (int i = 0; i < N; i++) { v += dw; const float y = 0.5f * (l[i] + rr[i]); lp += 0.0994f * (y - lp); lo[i] = lp; ml[(wp0 + i) & (ML - 1)] = (y - lp) * v + TINY; }
        s_mod.lp = flush(lp);
        for (int c = 0; c < 2; c++) {
            float *x = c ? rr : l, m = m0; v = w;
            const float o = 0.5f * (float)c, d1 = 70.0f + 26.0f * depth * sin1(a + o), h1 = 1.15f - 0.75f * depth * (0.5f + 0.5f * sin1(a + o * 0.9f + 0.25f)), b1 = 1.0f - 0.4f * depth * (0.5f + 0.5f * sin1(b + o * 0.7f));
            float d = r->fresh ? d1 : s_mod.dl[c], g = r->fresh ? h1 : s_mod.g[c], k = r->fresh ? b1 : s_mod.a[c];
            const float dd = (d1 - d) * (1.0f / N), dg = (h1 - g) * (1.0f / N), dk = (b1 - k) * (1.0f / N);
            for (int i = 0; i < N; i++) { d += dd; g += dg; k += dk; m += dm; v += dw; x[i] += v * m * (g * herm(ml, (float)(wp0 + i + ML) - d) + k * lo[i] - x[i]); }
            s_mod.dl[c] = d1; s_mod.g[c] = h1; s_mod.a[c] = b1;
        }
        s_mod.wp = (wp0 + N) & (ML - 1);
    } else if (type == 5) {
        const float inc = 30.0f / FS * ex2(6.0f * r->p[0]), de = r->fresh ? depth : s_mod.a[0], dd = (depth - de) * (1.0f / N); float ph = s_mod.ph, m = m0, e = de; s_mod.a[0] = depth;
        for (int i = 0; i < N; i++) {
            m += dm; w += dw; e += dd;
            l[i] += w * m * e * l[i] * (1.35f * sin1(ph) - 1.0f); rr[i] += w * m * e * rr[i] * (1.35f * sin1(ph + 0.25f) - 1.0f);
            ph += inc; if (ph >= 1.0f) ph -= 1.0f;
        }
        s_mod.ph = ph;
    } else {
        const float *s = s_set[EFF_MOD].p; const int i8 = clock_index(0u, s_div48[tenth(s[0])]) & 7, pt = tenth(s[1]);
        for (int c = 0; c < 2; c++) {
            float *x = c ? rr : l, m = m0, v = w; const float to = (float)(s_slice[pt][c] >> i8 & 1);
            float g = r->fresh ? to : s_mod.g[c]; const float g1 = clampf(to, g - 0.2f, g + 0.34f), dg = (g1 - g) * (1.0f / N);       /* 2 ms up, 3 ms down */
            for (int i = 0; i < N; i++) { g += dg; m += dm; v += dw; x[i] += v * m * (x[i] * g - x[i]); }
            s_mod.g[c] = g1;
        }
    }
}

HOT static __attribute__((noinline)) void mod_run(float *l, float *rr, run_t *r, float w, float w1)
{
    const float dw = (w1 - w) * (1.0f / N), depth = r->p[1], mix1 = r->p[2];
    const int type = r->type;
    if (r->fresh) { memset(&s_mod, 0, sizeof s_mod); memset(s_ml, 0, sizeof s_ml); s_mod.wet = mix1; }
    if (type >= 4) { modx_run(l, rr, r, w, w1); return; }
    const float hz = type == 3 ? ex2(3.6f * r->p[0]) : 0.1f * ex2(6.0f * r->p[0]);  /* tremolo 1..12 Hz, others 0.1..6.4 Hz */
    float ph = s_mod.ph + hz * (N / FS); if (ph >= 1.0f) ph -= 1.0f;
    s_mod.ph = ph;
    const float m0 = s_mod.wet, dm = (mix1 - m0) * (1.0f / N);
    s_mod.wet = mix1;
    for (int c = 0; c < 2; c++) {
        float *x = c ? rr : l, m = m0, v = w;
        const float lfo = sin1(type == 3 ? ph : ph + 0.25f * (float)c);           /* quarter of a turn between left and right */
        if (type == 3) {
            const float g1 = 1.0f - depth * (0.5f + 0.5f * lfo);
            float g = r->fresh ? g1 : s_mod.g[c]; const float dg = (g1 - g) * (1.0f / N);
            for (int i = 0; i < N; i++) { g += dg; m += dm; v += dw; x[i] += v * m * (x[i] * g - x[i]); }
            s_mod.g[c] = g1;
        } else if (type == 2) {                   /* phaser: six first-order all-passes, 180 Hz .. 2.6 kHz */
            const float u = 6.5449847e-5f * 180.0f * ex2(3.85f * depth * (0.5f + 0.5f * lfo) + 1.2f * (1.0f - depth));
            const float t = u * (1.0f + 0.333333f * u * u), a1 = (t - 1.0f) / (t + 1.0f);
            float a = r->fresh ? a1 : s_mod.a[c], fb = s_mod.fb[c]; const float da = (a1 - a) * (1.0f / N);
            float *z = s_mod.ap[c], z0 = z[0], z1 = z[1], z2 = z[2], z3 = z[3], z4 = z[4], z5 = z[5];
            for (int i = 0; i < N; i++) {
                a += da; m += dm; v += dw;
                float y, q = x[i] + 0.4f * fb + TINY;
                y = a * q + z0; z0 = q - a * y; q = y;
                y = a * q + z1; z1 = q - a * y; q = y;
                y = a * q + z2; z2 = q - a * y; q = y;
                y = a * q + z3; z3 = q - a * y; q = y;
                y = a * q + z4; z4 = q - a * y; q = y;
                y = a * q + z5; z5 = q - a * y;
                fb = y;
                x[i] += v * m * (y - x[i]);
            }
            z[0] = z0; z[1] = z1; z[2] = z2; z[3] = z3; z[4] = z4; z[5] = z5; s_mod.a[c] = a1; s_mod.fb[c] = fb;
        } else {                                  /* chorus: 8 ms +- 3.5 ms; flanger: 0.4 .. 5.4 ms with feedback */
            const float d1 = type == 0 ? 384.0f + 168.0f * depth * lfo : 20.0f + 240.0f * depth * (0.5f + 0.5f * lfo);
            const float fbg = type == 0 ? 0.0f : 0.6f;
            float d = r->fresh ? d1 : s_mod.dl[c]; const float dd = (d1 - d) * (1.0f / N);
            float *b = s_ml[c]; int wp = s_mod.wp;
            for (int i = 0; i < N; i++) {
                d += dd; m += dm; v += dw;
                const float y = herm(b, (float)(wp + ML) - d);
                b[wp] = x[i] * v + fbg * y + TINY;
                wp = (wp + 1) & (ML - 1);
                x[i] += v * m * (y - x[i]);
            }
            s_mod.dl[c] = d1;
        }
    }
    s_mod.wp = (s_mod.wp + N) & (ML - 1);
}

/* ---------------------------------------------------------------- DELAY at 24 kHz */
#define DL 24064                                  /* 1000 ms + one block */
#define DL_LAG 18                                 /* the 2:1 filters already delay by 0.77 ms */
static short s_dl_l[DL] __attribute__((section(".ocram")));
static short s_dl_r[DL];
static struct {
    int wp, fill, d0, d1, xf;                     /* fill: samples written since the start; older ones read as silence */
    float lp[2], hp[2], fb, wet, dry;
    float dn[2][3 * M3 - 2], up[2][2 * M3 - 1];
} s_dly;

INL void dl_read(const short *b, int wp, int d, int fill, float *o)
{
    int p = wp - d; if (p < 0) p += DL;
    for (int i = 0; i < H; i++) {
        o[i] = d <= fill + i ? (float)b[p] * (4.0f / 32767.0f) : 0.0f;
        if (++p == DL) p = 0;
    }
}
INL void dl_write(short *b, int wp, const float *x)
{
    for (int i = 0; i < H; i++) {                 /* soft limit at 4.0; rounding towards zero lets every echo end in silence */
        b[wp] = (short)(int)(soft(x[i] * 0.25f) * 32767.0f);
        if (++wp == DL) wp = 0;
    }
}
INL void wet_dry(float m, float *wet, float *dry) { *wet = m < 0.5f ? 2.0f * m : 1.0f; *dry = m < 0.5f ? 1.0f : 2.0f - 2.0f * m; }

/* Reverse (3): the last stretch of Time runs backwards, over and over, with 10 ms cross-fades. Mono in; both lines together are one of 2 s. */
#define RX 240
static struct { int u, len, old; } s_bk;          /* read positions: samples since the stretch began; old < 0: none */
INL float bk_at(int p) { return (float)(p < DL ? s_dl_l[p] : s_dl_r[p - DL]) * (4.0f / 32767.0f); }
INL float bk_read(int now, int d, int fill) { if (d > fill) return 0.0f; int p = now - d; if (p < 0) p += 2 * DL; return bk_at(p); }
HOT static __attribute__((noinline)) void reverse_run(float *l, float *rr, run_t *r, float w, float w1)
{
    float x[N], in[H], y[H], out[N], wet, dry; wet_dry(r->p[2], &wet, &dry);
    const float fb1 = 0.9f * r->p[1];
    int want = (int)(s_set[EFF_DELAY].p[0] * 24.0f); want = want < 2 * RX ? 2 * RX : want > DL - RX - 32 ? DL - RX - 32 : want;
    if (r->fresh) { memset(&s_dly, 0, sizeof s_dly); s_dly.fb = fb1; s_dly.wet = wet; s_dly.dry = dry; s_bk.u = 0; s_bk.len = want; s_bk.old = -1; }
    float v = 0.5f * w; const float dv = 0.5f * (w1 - w) * (1.0f / N);
    for (int i = 0; i < N; i++) { v += dv; x[i] = v * (l[i] + rr[i]); }
    hb_down(s_h3, M3, s_dly.dn[0], x, in, H);
    int now = s_dly.wp; const int fill = s_dly.fill;
    float fb = s_dly.fb, lp = s_dly.lp[0], hp = s_dly.hp[0]; const float df = (fb1 - fb) * (1.0f / H);
    for (int i = 0; i < H; i++) {
        float o = bk_read(now, 2 * s_bk.u + 1, fill + i);
        if (s_bk.old >= 0) { const float g = (float)s_bk.u * (1.0f / RX); o = g * o + (1.0f - g) * bk_read(now, 2 * s_bk.old + 1, fill + i); if (++s_bk.old, s_bk.u + 1 >= RX) s_bk.old = -1; }
        else if (s_bk.u < RX) o *= (float)s_bk.u * (1.0f / RX);
        if (++s_bk.u >= s_bk.len) { s_bk.old = s_bk.u; s_bk.u = 0; s_bk.len = want; }
        lp += 0.85f * (o - lp); hp += 0.0052f * (lp - hp); y[i] = lp - hp;
        fb += df;
        const short z = (short)(int)(soft((in[i] + fb * y[i]) * 0.25f) * 32767.0f);
        if (now < DL) s_dl_l[now] = z; else s_dl_r[now - DL] = z;
        if (++now == 2 * DL) now = 0;
    }
    s_dly.fb = fb1; s_dly.lp[0] = flush(lp); s_dly.hp[0] = flush(hp); s_dly.wp = now; s_dly.fill = fill + H > 2 * DL ? 2 * DL : fill + H;
    hb_up(s_h3, M3, s_dly.up[0], y, out, H);
    const float dw = (w1 - w) * (1.0f / N), da = (wet - s_dly.wet) * (1.0f / N), db = (dry - s_dly.dry) * (1.0f / N);
    float a = s_dly.wet, b = s_dly.dry;
    for (int i = 0; i < N; i++) { w += dw; a += da; b += db; l[i] += w * (b * l[i] + a * out[i] - l[i]); rr[i] += w * (b * rr[i] + a * out[i] - rr[i]); }
    s_dly.wet = wet; s_dly.dry = dry;
}

HOT static __attribute__((noinline)) void delay_run(float *l, float *rr, run_t *r, float w, float w1)
{
    if (r->type == 3) { reverse_run(l, rr, r, w, w1); return; }
    float in[2][H], y[2][H], t[H], out[2][N];
    float wet, dry; wet_dry(r->p[2], &wet, &dry);
    const float fb1 = 0.92f * r->p[1];
    const int type = r->type, want = (int)(s_set[EFF_DELAY].p[0] * 24.0f + 0.5f) - DL_LAG;
    if (r->fresh) { memset(&s_dly, 0, sizeof s_dly); s_dly.d0 = s_dly.d1 = want; s_dly.fb = fb1; s_dly.wet = wet; s_dly.dry = dry; }
    if (s_dly.xf == 0 && want != s_dly.d0 && s_set[EFF_DELAY].type == type) { s_dly.d1 = want; s_dly.xf = 1; }
    hb_down(s_h3, M3, s_dly.dn[0], l, in[0], H);
    hb_down(s_h3, M3, s_dly.dn[1], rr, in[1], H);
    if (w1 < 1.0f || w < 1.0f) for (int i = 0; i < H; i++) { const float v = w + (w1 - w) * (1.0f / H) * (float)(i + 1); in[0][i] *= v; in[1][i] *= v; }
    const int wp = s_dly.wp, fill = s_dly.fill;
    for (int c = 0; c < 2; c++) {
        const short *b = c ? s_dl_r : s_dl_l;
        dl_read(b, wp, s_dly.d0, fill, y[c]);
        if (s_dly.xf) {                           /* new time: cross-fade between two read positions, 21 ms */
            dl_read(b, wp, s_dly.d1, fill, t);
            float g = (float)(s_dly.xf - 1) * (1.0f / 32);
            for (int i = 0; i < H; i++) { g += 1.0f / (32 * H); y[c][i] += g * (t[i] - y[c][i]); }
        }
    }
    if (s_dly.xf && ++s_dly.xf > 32) { s_dly.d0 = s_dly.d1; s_dly.xf = 0; }
    /* tone of the repeats: digital 9 kHz, analog 100 Hz .. 2.4 kHz, ping pong 6 kHz */
    const float cl = type == 0 ? 0.905f : type == 1 ? 0.4665f : 0.792f, ch = type == 1 ? 0.0258f : 0.0013f;
    float fb = s_dly.fb; const float df = (fb1 - fb) * (1.0f / H);
    for (int c = 0; c < 2; c++) {
        float lp = s_dly.lp[c], hp = s_dly.hp[c];
        for (int i = 0; i < H; i++) {
            lp += cl * (y[c][i] - lp); hp += ch * (lp - hp);
            y[c][i] = type == 1 ? 0.7f * soft((lp - hp) * (1.0f / 0.7f)) : lp - hp;
        }
        s_dly.lp[c] = flush(lp); s_dly.hp[c] = flush(hp);
    }
    if (type == 2) for (int i = 0; i < H; i++) {  /* left, right, left ...: the right line repeats the left one */
        fb += df; in[0][i] = 0.5f * (in[0][i] + in[1][i]) + fb * y[1][i]; in[1][i] = fb * y[0][i];
    } else for (int i = 0; i < H; i++) { fb += df; in[0][i] += fb * y[0][i]; in[1][i] += fb * y[1][i]; }
    s_dly.fb = fb1;
    dl_write(s_dl_l, wp, in[0]); dl_write(s_dl_r, wp, in[1]);
    s_dly.wp = wp + H >= DL ? wp + H - DL : wp + H;
    s_dly.fill = fill + H > DL ? DL : fill + H;
    hb_up(s_h3, M3, s_dly.up[0], y[0], out[0], H);
    hb_up(s_h3, M3, s_dly.up[1], y[1], out[1], H);
    const float dw = (w1 - w) * (1.0f / N), da = (wet - s_dly.wet) * (1.0f / N), db = (dry - s_dly.dry) * (1.0f / N);
    float a = s_dly.wet, b = s_dly.dry;
    for (int i = 0; i < N; i++) {
        w += dw; a += da; b += db;
        l[i] += w * (b * l[i] + a * out[0][i] - l[i]);
        rr[i] += w * (b * rr[i] + a * out[1][i] - rr[i]);
    }
    s_dly.wet = wet; s_dly.dry = dry;
}

/* ---------------------------------------------------------------- REVERB at 24 kHz: eight delay lines with a Householder matrix */
#define RVN 8
#define RV_MAX 1352                               /* longest line + block + modulation */
#define RV_PRE 512
static float s_rv[RVN][RV_MAX], s_rv_pre[RV_PRE], s_rv_ap[4][256];
typedef struct { short len[RVN]; short pre; float t0, oct, lo, thi, out; } reverb_t;
/* len: lines in samples at 24 kHz (primes), pre: pre-delay, decay time = t0 * 2^(oct * Decay) s, damping from lo Hz over thi octaves */
static reverb_t s_reverb[4] DTCM_TAB = {
    { { 311, 353, 409, 463, 521, 577, 631, 691 },     40, 0.25f, 2.3f, 1800.0f, 2.2f, 0.46f },
    { { 601, 683, 787, 881, 991, 1091, 1201, 1319 }, 430, 1.00f, 2.8f, 1500.0f, 2.2f, 0.40f },
    { { 397, 443, 503, 569, 643, 719, 809, 907 },     12, 0.60f, 2.6f, 3000.0f, 1.8f, 0.42f },
    { { 601, 683, 787, 881, 991, 1091, 1201, 1319 }, 300, 1.20f, 2.7f, 4200.0f, 0.0f, 0.40f },
};
static short s_rv_aplen[4] DTCM_TAB = { 83, 113, 173, 229 };
static struct {
    int wp[RVN], pp, ap[4]; float lp[RVN], pos[RVN], g[RVN], hp, ph, wet, dry;
    float dn[3 * M3 - 2], up[2][2 * M3 - 1];
} s_rev;

/* Shimmer (type 3): what leaves the hall goes back in an octave higher. Two overlapping grains read a short memory at double speed.
 * Each trip doubles the frequency and the low pass takes away what gets too high, so it always dies away. */
#define SG 1024
static float s_sh[SG];
static struct { int wp; float ph, l1, l2, amt, out[H]; } s_shm;
INL void shimmer(const float *a, const float *b, float amt1)
{
    float l1 = s_shm.l1, l2 = s_shm.l2, ph = s_shm.ph, g = s_shm.amt; int wp = s_shm.wp; const float dg = (amt1 - g) * (1.0f / H);
    for (int i = 0; i < H; i++) {
        l1 += 0.6f * (0.5f * (a[i] + b[i]) - l1); l2 += 0.6f * (l1 - l2); s_sh[wp] = l2 + TINY;
        float o = 0.0f;
        for (int k = 0; k < 2; k++) {
            float q = ph + 0.5f * (float)k; if (q >= 1.0f) q -= 1.0f;
            const float d = (1.0f - q) * (float)(SG - 8) + 2.0f; const int di = (int)d; const float f = d - (float)di, c0 = s_sh[(wp - di) & (SG - 1)];
            const float e = q < 0.5f ? 2.0f * q : 2.0f - 2.0f * q;
            o += e * (c0 + f * (s_sh[(wp - di - 1) & (SG - 1)] - c0));
        }
        ph += 1.0f / (float)(SG - 8); if (ph >= 1.0f) ph -= 1.0f;
        g += dg; s_shm.out[i] = soft(o) * g;
        wp = (wp + 1) & (SG - 1);
    }
    s_shm.l1 = flush(l1); s_shm.l2 = flush(l2); s_shm.ph = ph; s_shm.amt = amt1; s_shm.wp = wp;
}

HOT static __attribute__((noinline)) void reverb_run(float *l, float *rr, run_t *r, float w, float w1)
{
    const reverb_t *v = &s_reverb[r->type];
    float x[N], in[H], y[RVN][H], o[2][H], out[2][N];
    float wet, dry; wet_dry(r->p[2], &wet, &dry); wet *= v->out;
    if (r->fresh) {
        memset(&s_rev, 0, sizeof s_rev); memset(s_rv, 0, sizeof s_rv); memset(s_rv_pre, 0, sizeof s_rv_pre); memset(s_rv_ap, 0, sizeof s_rv_ap);
        s_rev.wet = wet; s_rev.dry = dry;
        memset(&s_shm, 0, sizeof s_shm); memset(s_sh, 0, sizeof s_sh);
    }
    float v0 = 0.5f * w; const float dv = 0.5f * (w1 - w) * (1.0f / N);
    for (int i = 0; i < N; i++) { v0 += dv; x[i] = v0 * (l[i] + rr[i]); }
    hb_down(s_h3, M3, s_rev.dn, x, in, H);
    float hp = s_rev.hp;
    for (int i = 0; i < H; i++) {                 /* 80 Hz low cut, pre-delay */
        hp += 0.0207f * (in[i] - hp);
        s_rv_pre[s_rev.pp] = in[i] - hp + TINY;
        in[i] = s_rv_pre[(s_rev.pp - v->pre) & (RV_PRE - 1)];
        s_rev.pp = (s_rev.pp + 1) & (RV_PRE - 1);
    }
    s_rev.hp = flush(hp);
    if (r->type == 3) for (int i = 0; i < H; i++) in[i] += s_shm.out[i];
    for (int k = 0; k < 4; k++) {                 /* all-passes smear the attack */
        float *b = s_rv_ap[k]; int p = s_rev.ap[k]; const int d = s_rv_aplen[k];
        for (int i = 0; i < H; i++) {
            const float z = b[(p - d) & 255], u = in[i] - 0.62f * z;
            b[p] = u; in[i] = z + 0.62f * u; p = (p + 1) & 255;
        }
        s_rev.ap[k] = p;
    }
    const float irt = ex2(-v->oct * r->p[0]) / v->t0 * (-9.96578428f / 24000.0f);  /* 60 dB in the decay time */
    const float cl = onepole(v->lo * ex2(v->thi * r->p[1]), 24000.0f);
    float ph = s_rev.ph + 0.41f * (N / FS); if (ph >= 1.0f) ph -= 1.0f;
    s_rev.ph = ph;
    for (int k = 0; k < RVN; k++) {               /* read all lines; four of them move by +-5 samples, against metallic ringing */
        const float *b = s_rv[k];
        float d = (float)v->len[k];
        if (!(k & 1)) d += 5.0f * sin1(ph + 0.125f * (float)k);
        const float d0 = r->fresh ? d : s_rev.pos[k];
        s_rev.pos[k] = d;
        const float dd = (d - d0) * (1.0f / H), g1 = ex2(irt * (float)v->len[k]);
        float g = r->fresh ? g1 : s_rev.g[k]; const float dg = (g1 - g) * (1.0f / H);
        s_rev.g[k] = g1;
        float lp = s_rev.lp[k], pos = d0; const int wp = s_rev.wp[k];
        if (d == d0 && (k & 1)) {                 /* a line that stands still needs no interpolation */
            int p = wp - v->len[k]; if (p < 0) p += RV_MAX;
            for (int i = 0; i < H; i++) { g += dg; lp += cl * (b[p] - lp); y[k][i] = lp * g; if (++p == RV_MAX) p = 0; }
        } else for (int i = 0; i < H; i++) {
            pos += dd; g += dg;
            const int di = (int)pos; const float f = pos - (float)di;
            int p = wp + i - di; if (p < 0) p += RV_MAX;
            const float a = b[p], c = b[p ? p - 1 : RV_MAX - 1];
            lp += cl * (a + f * (c - a) - lp);
            y[k][i] = lp * g;
        }
        s_rev.lp[k] = lp;
    }
    for (int i = 0; i < H; i++) {                 /* outputs and feedback: x - (2/8) * sum(x) keeps the energy */
        const float a = y[0][i], b = y[1][i], c = y[2][i], d = y[3][i], e = y[4][i], f = y[5][i], g = y[6][i], h = y[7][i];
        o[0][i] = a - c + e - g + 0.4f * (b + d - f - h);
        o[1][i] = b - d + f - h + 0.4f * (a - c - e + g);
        in[i] -= 0.25f * (a + b + c + d + e + f + g + h);
    }
    if (r->type == 3) { const float g = s_rev.g[RVN - 1]; shimmer(o[0], o[1], 1.1f * r->p[1] * ex2(0.5f * lg2(1.001f - g * g))); }
    for (int k = 0; k < RVN; k++) {
        float *b = s_rv[k]; int p = s_rev.wp[k];
        for (int i = 0; i < H; i++) { b[p] = y[k][i] + in[i]; if (++p == RV_MAX) p = 0; }
        s_rev.wp[k] = p;
    }
    hb_up(s_h3, M3, s_rev.up[0], o[0], out[0], H);
    hb_up(s_h3, M3, s_rev.up[1], o[1], out[1], H);
    const float dw = (w1 - w) * (1.0f / N), da = (wet - s_rev.wet) * (1.0f / N), db = (dry - s_rev.dry) * (1.0f / N);
    float a = s_rev.wet, b = s_rev.dry;
    for (int i = 0; i < N; i++) {
        w += dw; a += da; b += db;
        l[i] += w * (b * l[i] + a * out[0][i] - l[i]);
        rr[i] += w * (b * rr[i] + a * out[1][i] - rr[i]);
    }
    s_rev.wet = wet; s_rev.dry = dry;
}

/* ---------------------------------------------------------------- entry points */
void effects_init(void)
{
    memset(s_run, 0, sizeof s_run); memset(s_set, 0, sizeof s_set); memset(s_stage, 0, sizeof s_stage);
    s_stage_seq = s_set_seq = 0; s_ck.pos = 0; s_ck.sync = -1.0f;
}

HOT void effects_pre(float *x, int n)
{
    float a, b;
    (void)n;
    if (s_set_seq != s_stage_seq) {
        for (int i = 0; i < EFFECTS_BLOCKS; i++) s_set[i] = s_stage[i];
        s_set_seq = s_stage_seq;
    }
    clock_step();
    if (step(&s_run[EFF_FX], &s_set[EFF_FX], &a, &b)) fx_run(x, &s_run[EFF_FX], a, b);
    if (step(&s_run[EFF_DRIVE], &s_set[EFF_DRIVE], &a, &b)) drive_run(x, &s_run[EFF_DRIVE], a, b);
    for (int i = 0; i < N; i++) if (!(x[i] < 64.0f && x[i] > -64.0f)) x[i] = 0.0f;       /* no block gets near +36 dB: whatever is wrong (also NaN), it must not reach the amp */
}

HOT int effects_post_active(void)
{
    for (int i = EFF_MOD; i <= EFF_REVERB; i++) if (s_set[i].on || s_run[i].w != 0.0f) return 1;
    return 0;
}

HOT void effects_post(float *l, float *r, int n)
{
    float a, b;
    (void)n;
    if (step(&s_run[EFF_MOD], &s_set[EFF_MOD], &a, &b)) mod_run(l, r, &s_run[EFF_MOD], a, b);
    if (step(&s_run[EFF_DELAY], &s_set[EFF_DELAY], &a, &b)) delay_run(l, r, &s_run[EFF_DELAY], a, b);
    if (step(&s_run[EFF_REVERB], &s_set[EFF_REVERB], &a, &b)) reverb_run(l, r, &s_run[EFF_REVERB], a, b);
}
