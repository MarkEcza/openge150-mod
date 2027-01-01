/* PC test of the note tracker, the beat clock and the effects built on them (src/effects.c): what they play, not only that they do not misbehave. Run by run_host_tests.py. */
#include "testutil.h"
#include "effects_host.c"
#define SEC 48000u
#define LEN (6u * SEC)
static float in[LEN], out[2 * LEN]; static double beat = -1, bpm = 100;
static void reset(void) { effects_init(); effects_tempo(100); bpm = 100; beat = -1; for (int b = 0; b < 5; b++) effects_set(b, false, 0, b == 3 ? 400 : 50, 50, 50); }
static void block(uint32_t i) { float l[32], r[32]; effects_clock((float)beat); if (beat >= 0) { beat += bpm * 32 / 2880000.0; if (beat >= 8) beat -= 8; } memcpy(l, in + i, sizeof l); effects_pre(l, 32); memcpy(r, l, sizeof l); if (effects_post_active()) effects_post(l, r, 32); for (int k = 0; k < 32; k++) { out[2 * (i + k)] = l[k]; out[2 * (i + k) + 1] = r[k]; } }
static void run(uint32_t n) { for (uint32_t i = 0; i < n; i += 32) block(i); }
/* a string: harmonics by picking place, slightly sharp, the high ones die first, and a pick noise; weak = little fundamental like a low string on a bridge pickup */
static void string_(uint32_t at, uint32_t n, double hz, float a, int weak)
{
    for (uint32_t i = 0; i < n && at + i < LEN; i++) {
        const double t = i / 48000.0; double v = 0;
        for (int h = 1; h <= 24 && h * hz < 12000; h++) v += sin(M_PI * h * 0.13) / h * (weak && h == 1 ? 0.35 : 1) * exp(-t * (0.7 + 0.35 * h + hz * 0.001)) * sin(2 * M_PI * h * hz * sqrt(1 + 5e-5 * h * h) * t + h);
        v *= t < 0.002 ? t / 0.002 : 1; if (t < 0.004) v += 0.3 * rnd() * (1 - t / 0.004);
        in[at + i] += a * (float)v;
    }
}
static void hiss(float a) { for (uint32_t i = 0; i < LEN; i++) in[i] = a * rnd(); }
static double line(uint32_t from, uint32_t n, double hz) { double re = 0, im = 0; for (uint32_t i = 0; i < n; i++) { const double w = 0.5 - 0.5 * cos(2 * M_PI * i / n), p = 2 * M_PI * hz * i / 48000.0; re += w * out[2 * (from + i)] * cos(p); im += w * out[2 * (from + i)] * sin(p); } return 4 * sqrt(re * re + im * im) / n; }

static void notes(void)
{
    static const int nn[] = { 35, 40, 42, 45, 47, 50, 52, 55, 57, 59, 62, 64, 67, 69, 72, 76, 79, 81, 84, 86, 88 }; double worst = 0, slow = 0, sum = 0; int wrong = 0, cnt = 0;
    for (int weak = 0; weak < 2; weak++) for (unsigned k = 0; k < sizeof nn / sizeof *nn; k++) for (int loud = 0; loud < 2; loud++) {
        const double hz = 440 * pow(2, (nn[k] - 69) / 12.0); const int w0 = wrong; double cw = 0, tw = 0; hiss(0.0012f); string_(9600, 2 * SEC, hz, loud ? 0.35f : 0.06f, weak);
        reset(); effects_set(0, true, 5, 60, 0, 50); double lat = -1;
        for (uint32_t i = 0; i < 2 * SEC; i += 32) {
            block(i); if (s_sy.a < 0.05f) continue;
            const double c = 1200 * (s_sy.f - log2(hz)); if (lat < 0) lat = (i - 9600.0) / 48; if (fabs(c) > 60) { wrong++; cw = c; tw = (i - 9600.0) / 48; } else if (i > 9600 + 4800 && fabs(c) > worst) worst = fabs(c);
        }
        if (wrong > w0) printf("     note %d %s %s: %d blocks wrong, last %+.0f cents at %.0f ms\n", nn[k], weak ? "weak" : "full", loud ? "loud" : "soft", wrong - w0, cw, tw);
        if (lat < 0) { wrong += 1000; printf("     note %d not found\n", nn[k]); } sum += lat; cnt++; if (lat > slow) slow = lat;
    }
    ok(!wrong && worst < 15, "%d single notes B1 .. E6, loud and soft: at most %.1f cents off, %d wrong blocks", cnt, worst, wrong);
    ok(slow < 50, "the synth answers %.0f ms after the pick on average, at most %.0f ms", sum / cnt, slow);
}
static void melody(void)                                        /* eight notes a second, each picked into the last one that still rings */
{
    static const int m[] = { 45, 48, 52, 57, 55, 52, 48, 45, 64, 62, 60, 57, 40, 43, 45, 47, 69, 72, 76, 81 }; int wrong = 0, n = 0; hiss(0.0012f);
    for (int k = 0; k < 20; k++) string_(4800 + k * 6000, 7200, 440 * pow(2, (m[k] - 69) / 12.0), 0.25f, k & 1);
    reset(); effects_set(0, true, 5, 60, 0, 50);
    for (uint32_t i = 0; i < 4800 + 20 * 6000; i += 32) { block(i); if (i < 4800) continue; const uint32_t k = (i - 4800) / 6000, r = (i - 4800) % 6000; if (r > 2400) { n++; wrong += s_sy.a < 0.05f || fabs(12 * s_sy.f - (12 * log2(440) + m[k] - 69)) > 0.5; } }
    ok(wrong * 50 < n, "fast melody, 8 notes a second: right note in %.1f %% of the time from 50 ms after each pick", 100.0 - 100.0 * wrong / n);
    hiss(0.002f); reset(); effects_set(0, true, 5, 100, 0, 100); run(2 * SEC); double e = 0; for (uint32_t i = SEC; i < 2 * SEC; i++) e = fmax(e, fabs(out[2 * i])); ok(e == 0 || e < 1e-4, "only hiss: the synth is silent (%.6f)", e);
}
static void arpeggio(void)
{
    static const double beats[11] = { 2, 1.5, 1, 0.75, 2 / 3., 0.5, 0.375, 1 / 3., 0.25, 1 / 6., 0.125 }; static const int minor[4] = { 0, 3, 7, 12 };
    for (int drums = 0; drums < 2; drums++) { double off = 0; int bad = 0, steps = 0;
        for (int d = 2; d < 11; d++) {
            hiss(0.0008f); string_(4800, 5 * SEC, 110, 0.4f, 0); reset(); effects_tempo(140); bpm = 140; if (drums) beat = 3.3;
            effects_set(0, true, 7, 30, (unsigned)d * 10, 50); int last = -1, idx = 0; double t0 = 0, pos = 0;
            for (uint32_t i = 0; i < 4 * SEC; i += 32) {
                const double b0 = drums ? beat : i * 140 / 2880000.0; block(i); if (s_sy.a < 0.03f && last < 0) continue;
                if (last < 0) { last = s_ar.i; t0 = b0; idx = 0; continue; }
                if (s_ar.i != last) { idx++; last = s_ar.i; { double e = fabs(fmod(s_ck.pos / 16777216.0 + 8, 8) - b0); if (e > 4) e = 8 - e; if (drums && e > off) off = e; } pos = drums ? fmod(s_ck.pos / 16777216.0, beats[d]) : fmod(b0 - t0, beats[d]); if (pos > beats[d] / 2) pos -= beats[d]; if (fabs(pos) > off) off = fabs(pos); steps++; }
                const double semi = 12 * (s_sy.f - log2(110)); if (s_ar.env < 0.9f && fabs(semi - minor[idx & 3]) > 0.3 && s_ar.env > 0.5f) bad++;
            }
        }
        ok(off * 60000 / 140 < 3 && steps > 80 && !bad, "arpeggio %s: %d steps, all on the beat within %.1f ms, right notes (%d wrong)", drums ? "with the drums" : "on its own", steps, off * 60000 / 140, bad); }
    /* whole octaves from the guitar itself */
    hiss(0); string_(4800, 5 * SEC, 220, 0.3f, 0); reset(); effects_set(0, true, 8, 0, 20, 50); run(3 * SEC); const double a = line(4800 + 2400, 24000, 220), b = line(4800 + 28800 + 2400, 24000, 440), b2 = line(4800 + 28800 + 2400, 24000, 220);
    ok(a > 0.01 && b > 5 * b2, "pitch arpeggio: the guitar at its pitch, then an octave up (%.1f dB over the original)", 20 * log10(b / b2));
}
static void others(void)
{
    for (uint32_t i = 0; i < LEN; i++) in[i] = 0.2f * sinf((float)(2 * M_PI * 220 * (i % 4800) / 48000.0));
    reset(); effects_set(0, true, 9, 60, 60, 50); run(2 * SEC); double d = line(SEC, 24000, 110), g = line(SEC, 24000, 220), u = line(SEC, 24000, 440); ok(d > 0.3 * g && u > 0.1 * g && g > 0.1, "octaver: octave down %+.1f dB, octave up %+.1f dB", 20 * log10(d / g), 20 * log10(u / g));
    reset(); effects_set(2, true, 5, 50, 100, 100); run(2 * SEC); const double c = 30 * pow(2, 3); ok(line(SEC, 24000, 220) < 0.01 && line(SEC, 24000, c + 220) > 0.08 && line(SEC, 24000, c - 220) > 0.08, "ring mod: sum and difference, the note itself is gone");
    reset(); effects_tempo(120); effects_set(2, true, 6, 50, 0, 100); run(3 * SEC); int bad = 0; for (uint32_t i = SEC; i < 3 * SEC; i += 480) { const uint32_t ph = i % 24000; if (ph % 12000 < 600 || ph % 12000 > 11300) continue; const float e = (float)rms(out + 2 * i, 480); bad += ph < 12000 ? e < 0.1f : e > 1e-4f; } ok(!bad, "slicer: on and off in eighths at 120 BPM (%d wrong)", bad);
    /* reverse: a rising sweep comes back falling */
    hiss(0); for (uint32_t i = 0; i < 24000; i++) { const double t = i / 48000.0; in[24000 + i] = 0.3f * (float)sin(2 * M_PI * (200 * t + 1600 * t * t / 2 / 0.5)); }
    reset(); effects_set(3, true, 3, 500, 0, 100); run(3 * SEC); double best = 0; uint32_t at = 0;
    for (uint32_t s = 24000; s < 100000; s += 4) { double x = 0, e = 1e-9; for (uint32_t i = 4000; i < 20000; i += 7) { x += in[48000 - i] * out[2 * (s + i)]; e += out[2 * (s + i)] * out[2 * (s + i)]; } x = fabs(x) / sqrt(e); if (x > best) { best = x; at = s; } } double e0 = 0; for (uint32_t i = 4000; i < 20000; i += 7) e0 += in[48000 - i] * in[48000 - i];
    ok(best / sqrt(e0) > 0.9, "reverse: what was played comes back backwards (match %.0f %%, %.0f ms later)", 100 * best / sqrt(e0), (at - 24000) / 48.0);
    hiss(0); for (uint32_t i = 0; i < SEC; i++) in[i] = 0.2f * sinf((float)(2 * M_PI * 440 * (i % 4800) / 48000.0)); double r[2]; for (int k = 0; k < 2; k++) { reset(); effects_set(4, true, 3, 60, k ? 70 : 0, 100); run(4 * SEC); double e = 0; for (int f = 780; f < 980; f += 2) { const double v = line(2 * SEC, 24000, f); e += v * v; } r[k] = sqrt(e / 1.5) / line(2 * SEC, 24000, 440); }
    ok(r[1] > 20 * r[0] && r[1] > 0.1, "shimmer: an octave above the note rings in the tail (%+.0f dB), without it %+.0f dB", 20 * log10(r[1]), 20 * log10(r[0]));
    hiss(0); string_(24000, SEC, 220, 0.4f, 0); reset(); effects_set(0, true, 10, 60, 50, 50); run(3 * SEC); const double e1 = rms(out + 2 * 24480, 960), e2 = rms(out + 2 * 42000, 960); ok(e2 > 5 * e1, "swell: %.0f dB louder after 0.4 s than at the pick", 20 * log10(e2 / e1));
}
int main(void) { g_seed = 7; notes(); melody(); arpeggio(); others(); puts(fails ? "FAILED" : "synth: all ok"); return fails != 0; }
