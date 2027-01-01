/* PC test of src/effects.c, alone and in src/chain.c. Built and run by run_host_tests.py. */
#include "testutil.h"
#include "effects_host.c"
#include "chain.h"

#define SEC 48000u
#define LEN (8u * SEC)
static float g_in[LEN], out[2 * LEN * 4];
static const char *bn[5] = { "fx", "drive", "mod", "delay", "reverb" };
static const char *tn[5][18] = { { "compressor", "boost", "autowah", "footwah", "whammy", "synthlead", "synthbass", "arpeggio", "pitcharp", "octaver", "swell", "bitcrush", "harmony", "pad", "synclead", "duo", "organ", "talkbox" }, { "overdrive", "distortion", "fuzz", "octafuzz", "metal" }, { "chorus", "flanger", "phaser", "tremolo", "rotary", "ringmod", "slicer", "vibrato", "autopan", "detune", "stepfilter" }, { "digital", "analog", "pingpong", "reverse", "tape", "dual" }, { "room", "hall", "plate", "shimmer", "abyss", "gated" } };
static const unsigned def[5][3] = { { 50, 50, 50 }, { 40, 50, 50 }, { 30, 50, 50 }, { 400, 30, 30 }, { 40, 50, 25 } };
static int part_b = -1, part_lo = 0, part_hi = 99;              /* the long tests: only this block and these types (several programs at once) */
static bool skip(int b, int t) { return (part_b >= 0 && b != part_b) || t < part_lo || t > part_hi; }
static int ntypes(int b) { static const int n[5] = { 18, 5, 11, 6, 6 }; return n[b]; }

static void block(const float *in, float *o)                    /* 32 mono in, 32 stereo out */
{
    float l[32], r[32];
    memcpy(l, in, sizeof l);
    effects_pre(l, 32); memcpy(r, l, sizeof l);
    if (effects_post_active()) effects_post(l, r, 32);
    for (int i = 0; i < 32; i++) { o[2 * i] = l[i]; o[2 * i + 1] = r[i]; }
}
static void run(const float *in, float *o, uint32_t n) { static const float z[32]; for (uint32_t i = 0; i < n; i += 32) block(in ? in + i : z, o + 2 * i); }
static void all_off(void) { for (int b = 0; b < 5; b++) effects_set(b, false, 0, def[b][0], def[b][1], def[b][2]); }
static void reset(void) { effects_init(); all_off(); }
static float pk(const float *x, uint32_t n) { float p = 0; for (uint32_t i = 0; i < n; i++) { const float a = fabsf(x[i]); if (!(a <= p)) p = a; } return p; }

static void renders(void)
{
    const double r0 = rms(g_in, LEN);
    static float st[2 * LEN]; for (uint32_t i = 0; i < LEN; i++) st[2 * i] = st[2 * i + 1] = g_in[i];
    wav2("effects_00_dry", st, LEN);
    for (int b = 0; b < 5; b++) for (int t = 0; t < ntypes(b); t++) {
        if (skip(b, t)) continue;
        reset(); effects_set(b, true, (unsigned)t, def[b][0], def[b][1], def[b][2]);
        run(g_in, out, LEN);
        const double d = 20 * log10(rms(out, 2 * LEN) / r0);
        ok(isfinite(d) && fabs(d) < (b == 0 && t == 1 ? 13 : b == 0 && t == 10 ? 8 : 4.5), "%-6s %-10s defaults: level %+.1f dB against dry, peak %.2f", bn[b], tn[b][t], d, pk(out, 2 * LEN));
        char f[80]; snprintf(f, sizeof f, "effects_%d%d_%s_%s", b + 1, t, bn[b], tn[b][t]); wav2(f, out, LEN);
        reset(); effects_set(b, true, (unsigned)t, b == 3 ? 550 : 80, b == 3 ? 65 : 80, b < 2 ? 50 : 60);
        run(g_in, out, LEN);
        const double e = 20 * log10(rms(out, 2 * LEN) / r0);
        ok(isfinite(e) && fabs(e) < (b == 0 && t == 1 ? 21 : b == 0 && t == 10 ? 22 : 9), "%-6s %-10s strong:   level %+.1f dB against dry, peak %.2f", bn[b], tn[b][t], e, pk(out, 2 * LEN));
        snprintf(f, sizeof f, "effects_%d%d_%s_%s_strong", b + 1, t, bn[b], tn[b][t]); wav2(f, out, LEN);
    }
}
/* every corner of every type: loud noise with DC, then silence. Must stay finite and bounded and die away. */
static void corners(void)
{
    static float loud[2 * SEC]; g_seed = 3; for (uint32_t i = 0; i < 2 * SEC; i++) loud[i] = rnd() * 4.0f + 0.5f * sinf(i * 0.02f);
    for (int b = 0; b < 5; b++) for (int t = 0; t < ntypes(b); t++) {
        if (skip(b, t)) continue;
        float worst = 0, tail = 0; int fin = 1, sub = 0;
        for (int c = 0; c < 8; c++) {
            reset();
            effects_set(b, true, (unsigned)t, c & 1 ? (b == 3 ? 1000 : 100) : (b == 3 ? 20 : 0), c & 2 ? 100 : 0, c & 4 ? 100 : 0);
            run(loud, out, 2 * SEC); const float p = pk(out, 4 * SEC); if (!(p < 1e6f)) fin = 0; if (p > worst) worst = p;
            /* 8 s of silence; the delay at 1000 ms and feedback 100 needs longer, it must at least fall by its 0.7 dB per repeat */
            run(0, out, 8 * SEC);
            const float a = pk(out + 2 * SEC, 2 * SEC), z = pk(out + 14 * SEC, 2 * SEC);
            if (!isfinite(z)) fin = 0;
            const float rel = a > 1e-5f ? z / a : 0; if (rel > tail) tail = rel;      /* below -100 dBFS: rounding of the filters */
            for (uint32_t i = 0; i < 16 * SEC; i++) if (out[i] != 0 && fabsf(out[i]) < 1.2e-38f) sub++;
        }
        ok(fin && worst < 40 && tail < 0.75f && !sub, "%-6s %-10s extremes: peak %.2f (input 4.5), 7 s of silence later x%.4f, denormal samples %d", bn[b], tn[b][t], worst, tail, sub);
    }
}
/* Largest second difference over a stretch: a jump stands out. Input: 220 Hz sine. */
static float kink(const float *x, uint32_t a, uint32_t b) { float m = 0; for (int c = 0; c < 2; c++) for (uint32_t i = a + 2; i < b; i++) { const float d = fabsf(x[2 * i + c] - 2 * x[2 * i - 2 + c] + x[2 * i - 4 + c]); if (d > m) m = d; } return m; }
static float sine[LEN];
static void change(const char *what, int b, bool on0, unsigned t0, const unsigned *p, bool on1, unsigned t1, const unsigned *q, float lim)
{
    reset(); effects_set(b, on0, t0, p[0], p[1], p[2]);
    run(sine, out, 2 * SEC);
    const float before = kink(out, SEC, 2 * SEC);
    effects_set(b, on1, t1, q[0], q[1], q[2]);
    run(sine + 2 * SEC, out + 4 * SEC, 4 * SEC);
    const float level = pk(out + 4 * SEC - 960, 4 * 4800), at = kink(out, 2 * SEC - 2, 2 * SEC + 9600), after = kink(out, 5 * SEC, 6 * SEC), ref0 = before > after ? before : after; float ref = ref0;
    if (b == 0 && ((t0 >= 5 && t0 <= 8) || (t1 >= 5 && t1 <= 8) || (t0 >= 12 && t0 <= 16) || (t1 >= 12 && t1 <= 16))) {                       /* a synth attack is brighter than the held note: compare with attacks without any change */
        for (int k = 0; k < 2; k++) { const unsigned *s = k ? q : p; reset(); effects_set(b, true, k ? t1 : t0, s[0], s[1], s[2]); run(sine, out, SEC); const float z = kink(out, 0, SEC); if (z > ref) ref = z; }
    }
    if (b == 1 && t0 == 3) for (unsigned g = 10; g < 100; g += 20) {                       /* folded halves have corners, sharpest at a middle gain */
        reset(); effects_set(b, true, 3, g, p[1], p[2]); run(sine, out, SEC); const float z = kink(out, SEC / 2, SEC); if (z > ref) ref = z;
    }
    if (at > ref * lim + 0.004f * level)        /* finds a jump of 0.4 % of the signal */
        ok(0, "%s %s: %s: kink %.5f, before %.5f, after %.5f", bn[b], tn[b][t0], what, at, before, after);
}
static void clicks(void)
{
    const int f0 = fails;
    for (int b = 0; b < 5; b++) for (unsigned t = 0; t < (unsigned)ntypes(b); t++) {
        if (skip(b, (int)t)) continue;
        const unsigned *d = def[b];
        change("on", b, false, t, d, true, t, d, 1.3f);
        change("off", b, true, t, d, false, t, d, 1.3f);
        change("next type", b, true, t, d, true, (t + 1) % (unsigned)ntypes(b), d, 1.3f);
        for (int k = 0; k < 3; k++) {
            unsigned lo[3] = { d[0], d[1], d[2] }, hi[3] = { d[0], d[1], d[2] };
            lo[k] = b == 3 && k == 0 ? 20 : 0; hi[k] = b == 3 && k == 0 ? 1000 : 100;
            char s[40]; snprintf(s, sizeof s, "p%d min -> max", k); change(s, b, true, t, lo, true, t, hi, 1.4f);
            snprintf(s, sizeof s, "p%d max -> min", k); change(s, b, true, t, hi, true, t, lo, 1.4f);
        }
    }
    ok(fails == f0, "no clicks: on, off, type change and every parameter from end to end, all types");
}
static void details(void)
{
    /* echo time */
    static float imp[2 * SEC]; memset(imp, 0, sizeof imp); imp[64] = 0.5f;
    static const unsigned ms[4] = { 20, 137, 400, 1000 };
    for (int t = 0; t < 3; t++) for (int m = 0; m < 4; m++) {
        reset(); effects_set(3, true, (unsigned)t, ms[m], 0, 100); run(0, out, 1600); run(imp, out, 2 * SEC);
        uint32_t at = 0; float p = 0; for (uint32_t i = 65; i < 2 * SEC; i++) if (fabsf(out[2 * i]) > p) { p = fabsf(out[2 * i]); at = i; }
        ok(fabs((at - 64) / 48.0 - ms[m]) < 0.3 && p > 0.02f, "delay %-8s %4u ms: echo after %.2f ms, peak %.2f", tn[3][t], ms[m], (at - 64) / 48.0, p);
    }
    /* repeats: ping pong alternates; feedback 100 falls */
    reset(); effects_set(3, true, 2, 250, 60, 100); run(0, out, 1600); run(imp, out, 2 * SEC);
    float lr[5][2]; for (int k = 0; k < 5; k++) for (int c = 0; c < 2; c++) { lr[k][c] = 0; for (uint32_t i = 64 + 12000 * (k + 1) - 400; i < 64 + 12000u * (k + 1) + 400; i++) if (fabsf(out[2 * i + c]) > lr[k][c]) lr[k][c] = fabsf(out[2 * i + c]); }
    ok(lr[0][0] > 10 * lr[0][1] && lr[1][1] > 10 * lr[1][0] && lr[2][0] > 10 * lr[2][1] && lr[1][1] < lr[0][0] && lr[2][0] < lr[1][1], "ping pong: L %.3f, R %.3f, L %.3f, R %.3f", lr[0][0], lr[1][1], lr[2][0], lr[3][1]);
    for (int t = 0; t < 3; t++) {                                /* 20 ms, feedback 100: complete silence in the end, no hum left over */
        reset(); effects_set(3, true, (unsigned)t, 20, 100, 100); run(g_in, out, 2 * SEC);
        for (int k = 0; k < 3; k++) run(0, out, 8 * SEC);
        ok(pk(out + 14 * SEC, 2 * SEC) < 1e-6f, "delay %-8s 20 ms, feedback 100: silent after 24 s (%.1e)", tn[3][t], pk(out + 14 * SEC, 2 * SEC));
    }
    /* mix 0 = dry only, bit for bit */
    for (int b = 2; b < 5; b++) for (int t = 0; t < ntypes(b); t++) {
        reset(); effects_set(b, true, (unsigned)t, def[b][0], 80, 0); run(g_in, out, LEN);
        uint32_t bad = 0; for (uint32_t i = 0; i < LEN; i++) if (out[2 * i] != g_in[i] || out[2 * i + 1] != g_in[i]) bad++;
        ok(!bad, "%-6s %-10s mix 0: output is the input (%u samples differ)", bn[b], tn[b][t], bad);
    }
    /* reverb decay: Schroeder integration, -5 .. -35 dB */
    for (int t = 0; t < 3; t++) {
        double rt[3];
        for (int k = 0; k < 3; k++) {
            reset(); effects_set(4, true, (unsigned)t, (unsigned)k * 50, 100, 100); run(0, out, 1600); run(imp, out, 2 * SEC); run(0, out + 4 * SEC, 6 * SEC);
            static double e[8 * SEC + 1]; e[8 * SEC] = 0; for (int i = 8 * SEC - 1; i >= 0; i--) e[i] = e[i + 1] + (double)out[2 * i] * out[2 * i];
            int a = 0, z = 0; while (e[a] > e[0] * 0.316) a++; while (e[z] > e[0] * 0.000316) z++;
            rt[k] = (z - a) / 48000.0 * 2.0;
        }
        ok(rt[0] < rt[1] && rt[1] < rt[2] && rt[0] > 0.1 && rt[2] < 9, "reverb %-6s decay 0 / 50 / 100: %.2f / %.2f / %.2f s to -60 dB", tn[4][t], rt[0], rt[1], rt[2]);
    }
    /* clean boost and compressor at their neutral settings keep a normal level */
    for (int t = 0; t < 2; t++) { reset(); effects_set(0, true, (unsigned)t, 0, 50, 50); run(sine, out, 2 * SEC); const double d = 20 * log10(rms(out + 2 * SEC, 2 * SEC) / rms(sine + SEC, SEC)); ok(fabs(d) < 0.3, "fx %s at 0/50/50: %+.2f dB", tn[0][t], d); }
    /* folding of the clipper: sine at full gain; strongest line that is no harmonic. The 4.1 kHz case is the limit of 4x oversampling
     * with a nearly square wave (its 43rd harmonic is only 33 dB down); a guitar has little there. */
    for (int hz = 1103; hz < 5000; hz += 3000) for (int t = 0; t < 3; t++) {
        static float s4[SEC]; for (uint32_t i = 0; i < SEC; i++) s4[i] = 0.25f * sinf((float)(2 * M_PI * ((i * (uint64_t)hz) % 48000) / 48000.0));
        reset(); effects_set(1, true, (unsigned)t, 100, 100, 50); run(s4, out, SEC);
        double h1 = 0, al = 0; const uint32_t n0 = 24000, L = 24000;
        for (int f = 101; f < 16000; f += 2) {
            const int m = f % hz; const int harm = m < 60 || m > hz - 60;
            if (!harm && ((48000 * 4 - f) % hz > 3 && (48000 * 4 + f) % hz > 3 && (48000 - f) % hz > 3 && (48000 + f) % hz > 3 && (96000 - f) % hz > 3 && (96000 + f) % hz > 3)) continue;
            double re = 0, im = 0; for (uint32_t i = 0; i < L; i++) { const double w = 0.5 - 0.5 * cos(2 * M_PI * i / L), a = 2 * M_PI * ((uint64_t)i * f % 48000) / 48000.0; re += w * out[2 * (n0 + i)] * cos(a); im += w * out[2 * (n0 + i)] * sin(a); }
            const double p = sqrt(re * re + im * im); if (harm) { if (p > h1) h1 = p; } else if (p > al) al = p;
        }
        ok(20 * log10(al / h1) < (hz < 2000 ? -38 : -28), "drive %-10s %d Hz at full gain: strongest folded line %.0f dB below the tone", tn[1][t], hz, -20 * log10(al / h1));
    }
}
/* foot wah and whammy: the expression pedal */
static void tone(float *x, uint32_t n, double hz, float a) { for (uint32_t i = 0; i < n; i++) { double v = 0; for (int h = 1; h <= 8 && h * hz < 9000; h++) v += sin(2 * M_PI * fmod(h * hz * i / 48000.0, 1.0)) / h; x[i] += a * (float)v; } }
static double line(const float *x, uint32_t n, double hz) { double re = 0, im = 0; for (uint32_t i = 0; i < n; i++) { const double w = 0.5 - 0.5 * cos(2 * M_PI * i / n), a = 2 * M_PI * hz * i / 48000.0; re += w * x[2 * i] * cos(a); im += w * x[2 * i] * sin(a); } return sqrt(re * re + im * im) * 4 / n; }
static void pedal_fx(void)
{
    static float x[2 * SEC]; static const double nt[6] = { 82.41, 110, 196, 329.63, 659.26, 1046.5 }; static const int iv[11] = { -24, -12, -5, 5, 7, 12, 14, 16, 17, 19, 24 };
    double wc = 0, wp = 1, sum = 0; int cnt = 0; char at[60] = "", pat[60] = "";
    for (int k = 0; k < 11; k++) for (int j = 0; j < 6; j++) {
        const double f = nt[j] * pow(2, iv[k] / 12.0); if (f > 3000) continue;
        memset(x, 0, sizeof x); tone(x, 2 * SEC, nt[j], 0.15f); reset(); effects_pedal(1); effects_set(0, true, 4, (unsigned)k * 10, 100, 50); run(x, out, 2 * SEC);
        const float *y = out + SEC; const uint32_t n = 65536;                              /* frequency: strongest line within 40 cents, in steps of 1 cent */
        double b = 0, bc = 0; for (int c = -40; c <= 40; c++) { const double m = line(y, n, f * pow(2, c / 1200.0)); if (m > b) { b = m; bc = c; } }
        double e = 0, h = 0; for (uint32_t i = 0; i < n; i++) { const double w = 0.5 - 0.5 * cos(2 * M_PI * i / n); e += pow(w * y[2 * i], 2); }
        for (int q = 1; q <= 8; q++) for (int d = -2; d <= 2; d++) h += pow(line(y, n, q * f * pow(2, bc / 1200.0) + d * 48000.0 / n), 2) / 2;
        const double pur = h * n / 4 / e; sum += pur; cnt++;                                /* the window spreads one line over about 3 bins: sum = 1.5 x, energy 0.375 */
        if (fabs(bc) > wc) { wc = fabs(bc); snprintf(at, sizeof at, "%+d at %.0f Hz", iv[k], nt[j]); }
        if (pur < wp) { wp = pur; snprintf(pat, sizeof pat, "%+d at %.0f Hz", iv[k], nt[j]); }
    }
    ok(wc <= 6, "whammy: single notes in tune, largest error %.0f cents (%s)", wc, at);
    ok(sum / cnt > 0.93 && wp > 0.75, "whammy: clean notes, %.1f %% of the energy in the right notes on average, worst %.1f %% (%s)", 100 * sum / cnt, 100 * wp, pat);
    /* chords, an octave up: share of the energy within 1 % (17 cents) of the right notes */
    static const double ch[4][5] = { { 82.41, 123.47, 164.81 }, { 110, 138.59, 164.81, 220 }, { 110, 130.81, 164.81, 220 }, { 98, 123.47, 146.83, 196, 246.94 } }; static const char *cn[4] = { "E power chord", "A major", "A minor", "G major" };
    for (int c = 0; c < 4; c++) {
        memset(x, 0, sizeof x); for (int j = 0; j < 5; j++) if (ch[c][j] > 0) for (uint32_t i = 0; i < 2 * SEC; i++) x[i] += 0.1f * (float)sin(2 * M_PI * fmod(ch[c][j] * i / 48000.0, 1.0));
        reset(); effects_pedal(1); effects_set(0, true, 4, 50, 100, 50); run(x, out, 2 * SEC); double e = 0, h = 0; const uint32_t n = 65536;
        for (uint32_t i = 0; i < n; i++) e += pow((0.5 - 0.5 * cos(2 * M_PI * i / n)) * out[SEC + 2 * i], 2);
        for (int j = 0; j < 5; j++) if (ch[c][j] > 0) { const int m = (int)ceil(2 * ch[c][j] * 0.01 / (48000.0 / n)); for (int d = -m; d <= m; d++) h += pow(line(out + SEC, n, 2 * ch[c][j] + d * 48000.0 / n), 2) / 2; }
        ok(h * n / 4 / e > (c ? 0.4 : 0.9), "whammy: %s an octave up, %.0f %% of the energy in the right notes", cn[c], 100 * h * n / 4 / e);
    }
    /* latency: a note starts after silence */
    for (int k = 0; k < 3; k++) {
        static const unsigned p[3] = { 50, 10, 100 }; memset(x, 0, sizeof x); tone(x + SEC, SEC, 196, 0.15f);
        reset(); effects_pedal(1); effects_set(0, true, 4, p[k], 100, 50); run(x, out, 2 * SEC);
        const float lim = 0.5f * pk(out + 3 * SEC, SEC); uint32_t i = 0; while (i < SEC && fabsf(out[2 * (SEC + i)]) < lim) i++;
        uint32_t i0 = 0; while (fabsf(x[SEC + i0]) < 0.5f * 0.24f) i0++;
        ok(i < 30 * 48, "whammy %+3d: a new note is heard after %.1f ms (dry: %.1f ms)", iv[p[k] / 10], i / 48.0, i0 / 48.0);
    }
    reset(); effects_pedal(0); effects_set(0, true, 4, 50, 50, 50); run(g_in, out, LEN); uint32_t bad = 0; for (uint32_t i = 0; i < LEN; i++) bad += fabsf(out[2 * i] - g_in[i]) > 1e-6f;
    ok(!bad, "whammy: pedal at the heel passes the input (%u samples differ)", bad);
    /* pedal moves in steps every 20 ms, as the GD32 sends it */
    for (unsigned t = 3; t < 5; t++) {
        reset(); effects_pedal(0); effects_set(0, true, t, 50, 50, 50); run(sine, out, SEC); float still = kink(out, SEC / 2, SEC);
        effects_pedal(1); run(sine, out, SEC); const float s1 = kink(out, SEC / 2, SEC); if (s1 > still) still = s1;
        reset(); effects_pedal(0.5f); effects_set(0, true, t, 50, 50, 50); run(sine, out, SEC); const float s2 = kink(out, SEC / 2, SEC); if (s2 > still) still = s2;
        reset(); effects_pedal(0); effects_set(0, true, t, 50, 50, 50); run(sine, out, SEC);
        for (int i = 0; i < 100; i++) { const float q = i < 50 ? i / 49.0f : (99 - i) / 49.0f; effects_pedal(q); run(sine + i * 960, out + 2 * i * 960, 960); }
        const float mv = kink(out, 2, 96000); ok(mv < 1.5f * still + 0.002f, "%s: moving the pedal makes no clicks (kink %.5f, standing still up to %.5f)", tn[0][t], mv, still);
    }
    /* wah: centre frequency */
    double c[3][3];
    for (int r = 0; r < 3; r++) for (int q = 0; q < 3; q++) {
        static float im[SEC]; memset(im, 0, sizeof im); im[0] = 1; reset(); effects_pedal(q * 0.5f); effects_set(0, true, 3, (unsigned)r * 50, 50, 50); run(0, out, 4800); run(im, out, SEC);
        double b = 0; for (double f = 200; f < 6000; f *= 1.01) { double re = 0, ii = 0; for (int i = 0; i < 4800; i++) { re += out[2 * i] * cos(2 * M_PI * f * i / 48000); ii += out[2 * i] * sin(2 * M_PI * f * i / 48000); } if (re * re + ii * ii > b) { b = re * re + ii * ii; c[r][q] = f; } }
    }
    ok(c[0][0] < 420 && c[1][0] < 420 && c[2][0] < 420 && c[0][2] < c[1][2] && c[1][2] < c[2][2] && c[2][2] > 3300, "foot wah: heel %.0f Hz, middle %.0f, toe %.0f Hz; toe %.0f .. %.0f Hz over Range", c[1][0], c[1][1], c[1][2], c[0][2], c[2][2]);
    for (unsigned t = 3; t < 5; t++) {                              /* to listen to: the pedal goes up and down every 2 s */
        reset(); effects_set(0, true, t, 50, 60, 50); for (uint32_t i = 0; i < LEN; i += 480) { effects_pedal(0.5f - 0.5f * cosf((float)(M_PI * i / SEC))); run(g_in + i, out + 2 * i, 480); }
        wav2(t == 3 ? "effects_13_fx_footwah_moving" : "effects_14_fx_whammy_moving", out, LEN);
    }
    effects_pedal(1);
}
static void random_control(void)
{
    reset(); g_seed = 99; float worst = 0;
    for (uint32_t b = 0; b < 60 * 1500; b++) {
        if (b % 5 == 0) { const int k = (int)((g_seed >> 8) % 5); rnd(); const unsigned a = g_seed >> 7; rnd(); const unsigned c = g_seed >> 7; rnd(); effects_set(k, (a & 7) != 0, a >> 3, k == 3 ? c % 1200 : c % 110, (c >> 8) % 110, (g_seed >> 9) % 110); }
        if (b % 7 == 0) effects_pedal((float)(g_seed >> 20 & 255) / 255.0f);
        float x[32], o[64]; for (int i = 0; i < 32; i++) x[i] = g_in[(b * 32 + i) % LEN] * 3;
        block(x, o); const float p = pk(o, 64); if (!(p <= worst)) worst = p;
    }
    ok(isfinite(worst) && worst < 200, "60 s of random control of all five blocks at 300 changes per second: finite, peak %.1f", worst);
}
/* The .ocram memory is not cleared at start: on the pedal it holds anything after power-on, which on the first pedal came out as a blast at full
 * level from the whammy (toe down when it started). So every type must sound bit-identical with junk in it, also when the pedal jumps. */
static void junk_memory(void)
{
    static const float junk[4] = { 1e6f, 1e25f, -3e38f, NAN }; static float x[SEC / 2 / 32 * 32], a[2 * (SEC / 2 / 32 * 32)], b[2 * (SEC / 2 / 32 * 32)];
    const uint32_t n = SEC / 2 / 32 * 32; unsigned bad = 0, cases = 0; float worst = 0;
    memcpy(x, g_in, sizeof x);
    for (int blk = 0; blk < 5; blk++) for (unsigned type = 0; type < (unsigned)ntypes(blk); type++) for (unsigned p0 = 0; p0 <= 100; p0 += type == 4 ? 10 : 50) for (int toe = 0; toe < 2; toe++) {
        if (skip(blk, (int)type)) continue;
        for (int j = -1; j < 4; j++) {
            for (int i = 0; i < WB; i++) s_wb[i] = j < 0 ? 0.0f : junk[j] * (j < 3 && (i & 1) ? -0.7f : 1.0f);
            for (int i = 0; i < DL; i++) s_dl_l[i] = j < 0 ? 0 : (short)(i & 1 ? 32767 : -32768);
            float *o = j < 0 ? a : b;
            reset(); effects_pedal((float)toe); effects_set(blk, true, type, blk == 3 ? 20 + 9 * p0 : p0, 60, 50);
            run(x, o, n / 2 / 32 * 32); effects_pedal((float)!toe); run(x + n / 2 / 32 * 32, o + 2 * (n / 2 / 32 * 32), n - n / 2 / 32 * 32);
            if (j < 0) continue;
            cases++; if (memcmp(a, b, sizeof a)) { bad++; const float p = pk(b, 2 * n); if (!(p <= worst)) worst = p; }
        }
    }
    effects_pedal(1);
    ok(!bad, "junk in the memory after power-on: %u of %u cases sound different, worst peak %.3g", bad, cases, worst);
    float y[32]; for (int i = 0; i < 32; i++) y[i] = i & 1 ? NAN : 1e30f;
    reset(); effects_pre(y, 32); unsigned z = 0; for (int i = 0; i < 32; i++) z += y[i] == 0.0f; ok(z == 32, "impossible values never reach the amp (%u of 32 silenced)", z);
}
/* in the chain: MOD, DELAY, REVERB used and switched off again: from then on bit-identical to the chain of e8e7166 */
void base_chain_init(void); void base_chain_set_params(const chain_params_t *p); void base_chain_process(const float *in, float *l, float *r, int n);
static void chain_identity(void)
{
    chain_init(); base_chain_init(); reset();
    chain_params_t p; chain_get_params(&p); p.bass_db = 3; p.out_db = -9; p.master_db = -3; p.gate_on = true; chain_set_params(&p);
    p.master_db = 0; base_chain_set_params(&p);
    uint32_t bad = 0, diff = 0;
    for (uint32_t b = 0; b < LEN / 32; b++) {
        float l[32], r[32], bl[32], br[32];
        if (b == 1000) { effects_set(2, true, 0, 30, 50, 50); effects_set(3, true, 2, 300, 50, 50); effects_set(4, true, 1, 50, 50, 50); }
        if (b == 4000) all_off();
        chain_process(g_in + b * 32, l, r, 32); base_chain_process(g_in + b * 32, bl, br, 32);
        const int same = !memcmp(l, bl, sizeof l) && !memcmp(r, br, sizeof r);
        if (b < 1000 || b >= 4016) bad += !same; else diff += !same;
    }
    ok(!bad && diff > 2900, "chain: identical to e8e7166 before and 16 blocks after MOD+DELAY+REVERB (%u blocks differ), effects audible in %u blocks", bad, diff);
}
int main(int argc, char **argv)
{
    g_dir = argc > 1 && argv[1][0] ? argv[1] : 0;
    guitar(g_in, LEN);
    for (uint32_t i = 0; i < LEN; i++) sine[i] = 0.2f * sinf((float)(2 * M_PI * 220.0 / 48000.0 * (i % 4800)));
    if (argc > 3) { part_b = atoi(argv[2]); part_lo = atoi(argv[3]); part_hi = atoi(argv[4]); }
    if (part_b < 0 || argc <= 3) { pedal_fx(); details(); random_control(); chain_identity(); }
    if (part_b >= 0 || argc <= 3) { junk_memory(); renders(); clicks(); corners(); }
    puts(fails ? "FAILED" : "effects: all ok"); return fails != 0;
}
