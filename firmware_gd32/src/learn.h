/* Learn guitar (SYSTEM, first line): chords, scales, the chords of a key, jam with the drums, and a game to learn the fretboard. The DSP listens like
 * the tuner but leaves the sound on (FB 88 = 2, DSP firmware v0.15), so what is played is shown on the fretboard and checked.
 * Strings are counted from the low E (0) to the high e (5). Notes are MIDI numbers, pitch classes 0 = C. Included by ui.h. */
#pragma once

static uint8_t drum_set(uint32_t id, uint32_t v);
static void drum_try(uint32_t id, uint32_t v);
static uint32_t tap_ms(void);
static void tap_drums(uint32_t ms);

enum { LN_MENU, LN_CHORD, LN_SCALE, LN_KEY, LN_JAM, LN_FIND, N_LN };
#define C_LEARN C_DELAY
static const uint8_t ln_open[6] = {40, 45, 50, 55, 59, 64};
static uint32_t ln_pg, ln_f, ln_sel;                                /* page, selected field, line of the menu */
static uint32_t ln_root = 0;                                        /* C; shared by all pages */

/* ---- notes ---- */
static const char *const ln_sh[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, *const ln_fl[12] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
static uint32_t ln_flat;                                            /* spell with flats: the key has some */
static void ln_spell(uint32_t root, uint32_t up) { const uint32_t k = (root + up) % 12u; ln_flat = (0x52Au >> (k == 6u ? root % 12u : k)) & 1u; }     /* major key up semitones above the root: Db Eb F Ab Bb; F# or Gb as the root */
static const char *ln_note(uint32_t pc) { return (ln_flat ? ln_fl : ln_sh)[pc % 12u]; }
static const char *const ln_dl[12] = {"root", "flat 2", "2nd", "minor 3", "major 3", "4th", "flat 5", "5th", "sharp 5", "6th", "flat 7", "major 7"};

/* ---- chords: notes as a mask above the root; par: semitones up to the major key they are spelled in ---- */
#define N_CH 17
static const struct { char n[6]; uint16_t m; uint8_t par; } ln_ch[N_CH] = {
    {"", 0x091, 0}, {"m", 0x089, 3}, {"7", 0x491, 5}, {"maj7", 0x891, 0}, {"m7", 0x489, 3}, {"5", 0x081, 0}, {"sus2", 0x085, 0}, {"sus4", 0x0A1, 0}, {"6", 0x291, 0},
    {"m6", 0x289, 10}, {"add9", 0x095, 0}, {"9", 0x495, 5}, {"dim", 0x049, 1}, {"m7b5", 0x449, 1}, {"dim7", 0x249, 1}, {"aug", 0x111, 0}, {"7#9", 0x499, 5}};
static const char *const ln_chl[N_CH] = {"Major", "Minor", "Dominant 7", "Major 7", "Minor 7", "Power chord", "Sus 2", "Sus 4", "Sixth", "Minor 6", "Add 9", "Ninth", "Diminished",
    "Half-dim. 7", "Dimin. 7", "Augmented", "7 sharp 9"};
/* Shapes: frets from the root on string r (+ 8: only with open strings), X = not played */
#define X 99
static const struct { uint8_t ch, r; int8_t o[6]; } ln_shape[] = {
    {0, 0, {0, 2, 2, 1, 0, 0}}, {0, 1, {X, 0, 2, 2, 2, 0}}, {0, 2, {X, X, 0, 2, 3, 2}}, {0, 1, {X, 0, -1, -3, -2, -3}}, {0, 0, {0, -1, -3, -3, -3, 0}},
    {1, 0, {0, 2, 2, 0, 0, 0}}, {1, 1, {X, 0, 2, 2, 1, 0}}, {1, 2, {X, X, 0, 2, 3, 1}},
    {2, 0, {0, 2, 0, 1, 0, 0}}, {2, 1, {X, 0, 2, 0, 2, 0}}, {2, 2, {X, X, 0, 2, 1, 2}}, {2, 9, {X, 0, -1, 0, -2, -3}}, {2, 1, {X, 0, -1, 0, -2, X}}, {2, 8, {0, -1, -3, -3, -3, -2}},
    {3, 8, {0, 2, 1, 1, 0, 0}}, {3, 0, {0, X, 1, 1, 0, X}}, {3, 1, {X, 0, 2, 1, 2, 0}}, {3, 2, {X, X, 0, 2, 2, 2}}, {3, 1, {X, 0, -1, -3, -3, -3}}, {3, 8, {0, -1, -3, -3, -3, -1}},
    {4, 0, {0, 2, 0, 0, 0, 0}}, {4, 1, {X, 0, 2, 0, 1, 0}}, {4, 2, {X, X, 0, 2, 1, 1}},
    {5, 0, {0, 2, 2, X, X, X}}, {5, 1, {X, 0, 2, 2, X, X}}, {5, 2, {X, X, 0, 2, 3, X}},
    {6, 1, {X, 0, 2, 2, 0, 0}}, {6, 2, {X, X, 0, 2, 3, 0}},
    {7, 0, {0, 2, 2, 2, 0, 0}}, {7, 1, {X, 0, 2, 2, 3, 0}}, {7, 2, {X, X, 0, 2, 3, 3}},
    {8, 8, {0, 2, 2, 1, 2, 0}}, {8, 0, {0, X, -1, 1, 0, X}}, {8, 1, {X, 0, 2, 2, 2, 2}}, {8, 2, {X, X, 0, 2, 0, 2}}, {8, 9, {X, 0, -1, -1, -2, -3}}, {8, 8, {0, -1, -3, -3, -3, -3}},
    {9, 0, {0, X, -1, 0, 0, X}}, {9, 9, {X, 0, 2, 2, 1, 2}}, {9, 1, {X, 0, X, -1, 1, 0}}, {9, 2, {X, X, 0, 2, 0, 1}},
    {10, 8, {0, 2, 2, 1, 0, 2}}, {10, 1, {X, 0, 2, 4, 2, 0}}, {10, 9, {X, 0, -1, -3, 0, -3}}, {10, 1, {X, 0, -1, -3, 0, X}}, {10, 8, {0, X, -3, -1, -3, 0}},
    {11, 0, {0, 2, 0, 1, 0, 2}}, {11, 1, {X, 0, -1, 0, 0, 0}},
    {12, 0, {0, 1, 2, 0, X, X}}, {12, 1, {X, 0, 1, 2, 1, X}}, {12, 2, {X, X, 0, 1, 3, 1}},
    {13, 0, {0, X, 0, 0, -1, X}}, {13, 1, {X, 0, 1, 0, 1, X}}, {13, 2, {X, X, 0, 1, 1, 1}},
    {14, 0, {0, X, -1, 0, -1, X}}, {14, 1, {X, 0, 1, -1, 1, X}}, {14, 2, {X, X, 0, 1, 0, 1}},
    {15, 8, {0, 3, 2, 1, 1, 0}}, {15, 0, {0, X, 2, 1, 1, X}}, {15, 9, {X, 0, 3, 2, 2, 1}}, {15, 1, {X, 0, -1, -2, -2, X}}, {15, 2, {X, X, 0, 3, 3, 2}},
    {16, 0, {0, 2, 0, 1, 0, 3}}, {16, 1, {X, 0, -1, 0, 1, X}}};
#undef X
#define N_SHAPE (sizeof ln_shape / sizeof *ln_shape)
typedef struct { int8_t f[6]; uint8_t fin[6]; uint8_t lo, b0, b1, bf; } Grip;       /* fret (-1 = not played), finger 1..4 (0 = open); first fret of the picture; barre: strings b0..b1 at fret bf (0 = none) */

/* Shape i for a root: 1 = there is one. Lowest place on the neck. */
static uint32_t ln_grip(uint32_t i, uint32_t root, Grip *g) {
    const int8_t *o = ln_shape[i].o; const uint32_t r = ln_shape[i].r & 7u, oo = ln_shape[i].r & 8u;
    int32_t base = (int32_t)((root + 120u - ln_open[r]) % 12u), lo = 99, hi = 0;
    for (uint32_t s = 0; s < 6; s++) if (o[s] != 99 && o[s] < lo) lo = o[s];
    if (base + lo < 0) base += 12;
    if (oo && base + lo) return 0;
    uint32_t cnt = 0, nlo = 0, open = 0; int32_t mn = 99;
    for (uint32_t s = 0; s < 6; s++) {
        g->f[s] = o[s] == 99 ? -1 : (int8_t)(base + o[s]); g->fin[s] = 0;
        if (g->f[s] > hi) hi = g->f[s];
        if (!g->f[s]) open = 1; else if (g->f[s] > 0) { cnt++; if (g->f[s] < mn) mn = g->f[s]; }
    }
    for (uint32_t s = 0; s < 6; s++) nlo += g->f[s] == mn;
    g->bf = g->b0 = g->b1 = 0;
    uint32_t n = 1;
    if (!open && nlo > 1u) {                                        /* the first finger lies across */
        uint32_t a = 0, b = 5; while (g->f[a] != mn) a++; while (g->f[b] != mn) b--;
        g->bf = (uint8_t)mn; g->b0 = (uint8_t)a; g->b1 = (uint8_t)b;
        for (uint32_t s = a; s <= b; s++) if (g->f[s] == mn) g->fin[s] = 1;
        cnt = cnt - nlo + 1u; n = 2;
    }
    for (int32_t f = mn; f <= hi; f++) for (uint32_t s = 0; s < 6; s++) if (g->f[s] == f && !g->fin[s]) {
        g->fin[s] = (uint8_t)n;
        if (cnt > 4u) while (s < 5u && g->f[s + 1] == f) { g->fin[++s] = (uint8_t)n; cnt--; }      /* too many for the hand: one finger for neighbours */
        n++;
    }
    g->lo = (uint8_t)(hi <= 5 ? 1 : mn);
    return 1;
}
/* The k-th of the shapes of chord ch on root, from the nut upwards; returns how many there are */
static uint32_t ln_shapes(uint32_t ch, uint32_t root, uint32_t k, Grip *out) {
    uint32_t n = 0; int32_t last = -1; Grip g;
    for (uint32_t i = 0; i < N_SHAPE; i++) n += ln_shape[i].ch == ch && ln_grip(i, root, &g);
    for (uint32_t j = 0; j <= k && j < n; j++) {                    /* next larger key: highest fret, then the line in the table */
        int32_t best = 1 << 20;
        for (uint32_t i = 0; i < N_SHAPE; i++) {
            if (ln_shape[i].ch != ch || !ln_grip(i, root, &g)) continue;
            int32_t sum = 0, c = 0; for (uint32_t s = 0; s < 6; s++) if (g.f[s] >= 0) { sum += g.f[s]; c++; }
            const int32_t key = sum * 16 / c * 128 + (int32_t)i;
            if (key > last && key < best) { best = key; *out = g; }
        }
        last = best;
    }
    return n;
}

/* ---- scales ---- */
#define N_SC 16
static const struct { const char *n; uint16_t m; uint8_t par; } ln_sc[N_SC] = {
    {"Minor Pentatonic", 0x4A9, 3}, {"Major Pentatonic", 0x295, 0}, {"Blues", 0x4E9, 3}, {"Major", 0xAB5, 0}, {"Natural Minor", 0x5AD, 3}, {"Dorian", 0x6AD, 10},
    {"Phrygian", 0x5AB, 8}, {"Lydian", 0xAD5, 7}, {"Mixolydian", 0x6B5, 5}, {"Locrian", 0x56B, 1}, {"Harmonic Minor", 0x9AD, 3}, {"Melodic Minor", 0xAAD, 3},
    {"Phrygian Dominant", 0x5B3, 8}, {"Hungarian Minor", 0x9CD, 3}, {"Whole Tone", 0x555, 0}, {"Diminished", 0xB6D, 3}};
static uint32_t ln_cnt(uint32_t m) { uint32_t n = 0; for (; m; m &= m - 1u) n++; return n; }
typedef struct { uint8_t n, s[24], f[24]; } Run;                    /* the notes of a box, upwards */
/* Box k (0 ..) of a scale: two notes on each string with five notes, three with seven, otherwise a window of five frets */
static void ln_box(uint32_t sc, uint32_t root, uint32_t k, Run *r) {
    const uint32_t m = ln_sc[sc].m, n = ln_cnt(m), per = n == 5u ? 2u : n == 7u ? 3u : 0;
    uint32_t st = 0, c = 0; for (uint32_t i = 0; i < 12; i++) if ((m >> i) & 1u) { if (c == k) { st = i; break; } c++; }
    uint32_t f0 = (root + st + 120u - ln_open[0]) % 12u, note = ln_open[0] + f0;
    r->n = 0;
    if (!per) { if (!f0) f0 = 12; f0--; }
    for (uint32_t s = 0; s < 6; s++) {
        if (per) for (uint32_t q = 0; q < per; note++) { if ((m >> ((note + 120u - root) % 12u)) & 1u) { r->s[r->n] = (uint8_t)s; r->f[r->n++] = (uint8_t)(note - ln_open[s]); q++; } }
        else for (uint32_t f = f0; f < f0 + 5u; f++) {
            const uint32_t p = ln_open[s] + f;
            if (!((m >> ((p + 120u - root) % 12u)) & 1u) || (r->n && p <= (uint32_t)ln_open[r->s[r->n - 1u]] + r->f[r->n - 1u]) || r->n >= 24u) continue;
            r->s[r->n] = (uint8_t)s; r->f[r->n++] = (uint8_t)f;
        }
    }
    int32_t lo = 99; for (uint32_t i = 0; i < r->n; i++) if ((int8_t)r->f[i] < lo) lo = (int8_t)r->f[i];
    const int32_t sh = lo < 0 ? 12 : lo > 11 ? -12 : 0;             /* it would begin below the nut: an octave higher, and the other way round */
    for (uint32_t i = 0; i < r->n; i++) r->f[i] = (uint8_t)(r->f[i] + sh);
}

/* ---- what is played ---- */
static int32_t ln_now = -1, ln_cand = -1; static uint32_t ln_now_ms, ln_seen;       /* note sounding now, seen once; time; answer of the DSP already used */
static void ln_listen(uint32_t on) { if (rt_ver_ok && dsp_new()) send_frame(0xFB, 0x88, on ? 2u : 0u); }

/* ---- drawing ---- */
static void ln_tile(uint32_t i, uint32_t x, uint32_t w, const char *s) {       /* a field that can be turned */
    frame(x, 28, w, 24, i == ln_f ? WHITE : C_OFF);
    box(FAUTO, x + 1, 29, w - 2, 22, MID, s, WHITE, C_PANEL);
}
/* One pixel of a round or square mark with up to two characters, d x h around the middle; returns 0 = outside */
static uint32_t ln_glyph(const char *t, int32_t px, int32_t py) {  /* px, py from the middle of the text */
    const int32_t n = t[0] ? (t[1] ? 2 : 1) : 0, x = px + 4 * n, y = py + 8;
    if (x < 0 || y < 0 || y > 15 || x >= 8 * n) return 0;
    return (font8x16[t[x >> 3] - 32][y] >> (7 - (x & 7))) & 1u;
}

/* chord picture: six strings, five frets */
#define GX 34u
#define GY 70u
#define GW 24u
#define GH 24u
static Grip ln_g; static uint32_t ln_ok;                            /* grip on display; strings that were picked right */
static void ln_gcell(uint32_t s, uint32_t r, uint32_t root) {
    const int32_t fr = ln_g.lo + (int32_t)r, hit = ln_g.f[s] == fr, bar_ = ln_g.bf == fr && s >= ln_g.b0 && s <= ln_g.b1;
    const uint16_t c = hit && (uint32_t)(ln_open[s] + fr) % 12u == root ? AMBER : WHITE; const char t[2] = {(char)('0' + ln_g.fin[s]), 0};
    set_window(GX + s * GW, GY + r * GH, GW, GH);
    for (int32_t y = 0; y < (int32_t)GH; y++) for (int32_t x = 0; x < (int32_t)GW; x++) {
        const int32_t dx = 2 * x - 23, dy = 2 * y - 23, d = dx * dx + dy * dy;
        uint16_t p = BLACK;
        if (hit && d <= 441) p = ln_glyph(t, x - 12, y - 12) ? BLACK : c;
        else if (bar_ && dy >= -11 && dy <= 11 && !(s == ln_g.b0 && x < 12) && !(s == ln_g.b1 && x > 11)) p = GREY;
        else if (hit && d <= 529) p = BLACK;
        else if (y == (int32_t)GH - 1 || (r == 0 && y < (ln_g.lo == 1 ? 3 : 1))) p = (s == 0 && x < 11) || (s == 5 && x > 12) ? BLACK : r == 0 && y < 3 ? WHITE : GREY;
        else if (x == 11 || (x == 12 && s < 3u)) p = GREY;
        px_out(p);
    }
}
static void ln_gfoot(uint32_t s) {                                  /* note under the string, green once it was heard */
    const int32_t f = ln_g.f[s]; const uint32_t ok = (ln_ok >> s) & 1u;
    box(FSMALL, GX + s * GW + 1, GY + 5 * GH + 1, GW - 2, 14, MID, f < 0 ? "" : ln_note((uint32_t)(ln_open[s] + f)), ok ? BLACK : WHITE, ok ? GREEN : BLACK);
}
static void ln_grip_draw(uint32_t root) {
    for (uint32_t s = 0; s < 6; s++) {
        box(FSMALL, GX + s * GW, GY - 16, GW, 16, MID, ln_g.f[s] < 0 ? "x" : ln_g.f[s] ? "" : "o", ln_g.f[s] < 0 ? GREY : WHITE, BLACK);
        for (uint32_t r = 0; r < 5; r++) ln_gcell(s, r, root);
        ln_gfoot(s);
    }
    char b[6], *o = b; if (ln_g.lo > 1) { o = apl(o, ln_g.lo); } *o = 0;
    box(FSMALL, 6, GY, GX - 6, GH, MID, b, AMBER, BLACK);
}
static char *ln_name(char *o, uint32_t root, uint32_t ch) { o = ap(o, ln_note(root)); return ap(o, ln_ch[ch].n); }

/* fretboard: open strings and twelve frets, high e on top */
#define BX 6u
#define BY 56u
enum { K_NONE, K_DIM, K_BOX, K_ROOT, K_NEXT, K_GOOD, K_BAD };
static uint8_t ln_b[6][13]; static uint32_t ln_v;                   /* what each place shows; fret of the first column */
static uint8_t ln_bold = 1;                                         /* 1 = draw all of them */
static void ln_bcell(uint32_t s, uint32_t k, uint32_t kind) {
    static const uint16_t fg[7] = {BLACK, GREY, BLACK, BLACK, BLACK, BLACK, WHITE}, bg[7] = {BLACK, C_OFF, C_LEARN, AMBER, WHITE, GREEN, RED};
    const uint32_t w = k ? 24u : 20u, nut = !k && !ln_v; const char *t = ln_note(ln_open[s] + ln_v + k);
    const int32_t cx = (int32_t)w / 2 - 1;
    set_window(k ? BX + 20u + (k - 1u) * 24u : BX, BY + (5u - s) * 20u, w, 20);
    for (int32_t y = 0; y < 20; y++) for (int32_t x = 0; x < (int32_t)w; x++) {
        const int32_t ax = x - cx, in = y >= 2 && y < 18 && ax >= -9 && ax < 9, cut = (y == 2 || y == 17) && (ax < -7 || ax > 6);
        uint16_t p;
        if (kind && in && !cut) p = ln_glyph(t, ax, y - 10) ? fg[kind] : bg[kind];
        else if (x >= (int32_t)w - (nut ? 3 : 1)) p = nut ? WHITE : C_OFF;
        else p = y >= 10 - (s < 3u) && y <= 10 ? GREY : BLACK;
        px_out(p);
    }
}
static void ln_bset(uint32_t s, uint32_t k, uint32_t kind) { if (ln_bold || ln_b[s][k] != kind) { ln_b[s][k] = (uint8_t)kind; ln_bcell(s, k, kind); } }
static void ln_bnum(void) {
    static uint32_t last = 99;
    if (!ln_bold && last == ln_v) return;
    last = ln_v;
    for (uint32_t k = 0; k < 13; k++) {
        const uint32_t f = ln_v + k, q = f % 12u, m = f && (q == 0 || q == 3u || q == 5u || q == 7u || q == 9u); char b[4], *o = b; if (m) o = apl(o, f); *o = 0;
        box(FSMALL, k ? BX + 20u + (k - 1u) * 24u : BX, BY + 120u, k ? 24 : 20, 14, MID, b, GREY, BLACK);
    }
}

/* ---- the pages ---- */
static uint32_t ln_type, ln_shp;                                    /* chord, shape */
static uint32_t ln_scale, ln_pos = 1; static Run ln_run;            /* scale; 0 = whole neck, otherwise box 1 .. */
static uint32_t ln_go, ln_i, ln_bad, ln_t0;                         /* scale practice: 1 running, 2 finished; place in the run, wrong notes, start, then the time it took */
static uint32_t ln_mode, ln_step;                                   /* chords of a key: kind, 0 .. 6 */
static uint32_t ln_prog, ln_bar, ln_ph, ln_mine, ln_sig;            /* jam: progression, bar, phase of the drums seen last; drums started here; settings on display */
static uint32_t ln_lvl, ln_strs, ln_ts, ln_tf, ln_hits, ln_miss, ln_next, ln_rnd = 2463534242u;      /* find the note: string and fret asked for, found, wrong tries, time for the next one */
static uint32_t ln_cr, ln_cc;                                       /* chord on display */
static uint8_t ln_fld[N_LN];                                        /* field selected on each page */
static const uint8_t ln_nf[N_LN] = {1, 3, 3, 3, 4, 2};

static const uint8_t ln_dia[4][7] = {{0, 1, 1, 0, 0, 1, 12}, {1, 12, 0, 1, 1, 0, 0}, {3, 4, 4, 3, 2, 4, 13}, {4, 13, 3, 4, 4, 3, 2}}, ln_ste[2][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}};
static const char *const ln_rom[2][7] = {{"I", "ii", "iii", "IV", "V", "vi", "vii"}, {"i", "ii", "III", "iv", "v", "VI", "VII"}};
/* Progressions: one byte per bar = semitones above the key * 16 + chord (only the first 16) */
#define P(st, ch) ((st) << 4 | (ch))
#define N_PROG 12
static const struct { char n[13]; uint8_t bars, par, sc, c[12]; } ln_pr[N_PROG] = {
    {"12-Bar Blues", 12, 5, 2, {P(0, 2), P(0, 2), P(0, 2), P(0, 2), P(5, 2), P(5, 2), P(0, 2), P(0, 2), P(7, 2), P(5, 2), P(0, 2), P(7, 2)}},
    {"Minor Blues", 12, 3, 2, {P(0, 4), P(0, 4), P(0, 4), P(0, 4), P(5, 4), P(5, 4), P(0, 4), P(0, 4), P(8, 2), P(7, 2), P(0, 4), P(7, 2)}},
    {"Pop Anthem", 4, 0, 1, {P(0, 0), P(7, 0), P(9, 1), P(5, 0)}},
    {"Minor Pop", 4, 3, 0, {P(0, 1), P(8, 0), P(3, 0), P(10, 0)}},
    {"Fifties", 4, 0, 3, {P(0, 0), P(9, 1), P(5, 0), P(7, 0)}},
    {"Classic Rock", 4, 5, 8, {P(0, 0), P(10, 0), P(5, 0), P(0, 0)}},
    {"Andalusian", 4, 3, 4, {P(0, 1), P(10, 0), P(8, 0), P(7, 0)}},
    {"Canon", 8, 0, 3, {P(0, 0), P(7, 0), P(9, 1), P(4, 1), P(5, 0), P(0, 0), P(5, 0), P(7, 0)}},
    {"Jazz ii V I", 4, 0, 3, {P(2, 4), P(7, 2), P(0, 3), P(0, 3)}},
    {"Minor ii V i", 4, 3, 10, {P(2, 13), P(7, 2), P(0, 4), P(0, 4)}},
    {"Funk Vamp", 4, 10, 5, {P(0, 4), P(0, 4), P(5, 11), P(5, 11)}},
    {"Power Metal", 8, 3, 4, {P(0, 5), P(0, 5), P(8, 5), P(10, 5), P(0, 5), P(3, 5), P(8, 5), P(7, 5)}}};
#undef P
static const char *const ln_lvs[4] = {"Naturals, frets 0-4", "All notes, frets 0-4", "Naturals, frets 0-12", "All notes, 0-12"};
static const char *const ln_sn[7] = {"All strings", "Low E string", "A string", "D string", "G string", "B string", "High e string"};

static uint32_t ln_sc_n(void) { return ln_cnt(ln_sc[ln_scale].m); }
static uint32_t ln_in(uint32_t note) { return (ln_sc[ln_scale].m >> ((note + 120u - ln_root) % 12u)) & 1u; }
static uint32_t ln_at(uint32_t i) { return i < ln_run.n ? i : 2u * ln_run.n - 2u - i; }        /* up and down the box */
static uint32_t ln_nshp(void) { Grip g; return ln_shapes(ln_cc, ln_cr, 0, &g); }

static void ln_calc(void) {                                         /* what follows from the fields */
    ln_ok = 0;
    if (ln_pg == LN_CHORD) { ln_cr = ln_root; ln_cc = ln_type; ln_spell(ln_root, ln_ch[ln_type].par); }
    else if (ln_pg == LN_SCALE) { ln_spell(ln_root, ln_sc[ln_scale].par); ln_box(ln_scale, ln_root, ln_pos ? ln_pos - 1u : 0, &ln_run); ln_v = 0; if (ln_pos) { uint32_t hi = 0; for (uint32_t i = 0; i < ln_run.n; i++) if (ln_run.f[i] > hi) hi = ln_run.f[i]; if (hi > 12u) ln_v = hi - 12u; } }
    else if (ln_pg == LN_KEY) { ln_spell(ln_root, ln_mode & 1u ? 3u : 0u); ln_cr = (ln_root + ln_ste[ln_mode & 1u][ln_step]) % 12u; ln_cc = ln_dia[ln_mode][ln_step]; }
    else if (ln_pg == LN_JAM) { const uint32_t c = ln_pr[ln_prog].c[ln_bar]; ln_spell(ln_root, ln_pr[ln_prog].par); ln_cr = (ln_root + (c >> 4)) % 12u; ln_cc = c & 15u; }
    if (ln_pg != LN_SCALE && ln_pg != LN_FIND) { if (ln_pg != LN_CHORD) ln_shp = 0; (void)ln_shapes(ln_cc, ln_cr, ln_shp, &ln_g); }
}

static void ln_field(uint32_t i) {
    char b[28], *o = b; *o = 0; uint32_t x = 6, w = 50;
    if (ln_pg == LN_FIND) { ln_tile(i, i ? 188 : 6, i ? 126 : 178, i ? ln_sn[ln_strs] : ln_lvs[ln_lvl]); return; }
    if (!i) o = ap(o, ln_note(ln_root));
    else if (ln_pg == LN_CHORD || ln_pg == LN_KEY) {
        x = i == 1 ? 58 : 190; w = i == 1 ? 130 : 124;
        if (ln_pg == LN_CHORD) { if (i == 1) o = ap(o, ln_chl[ln_type]); else { o = ap(o, "Shape "); o = apl(o, ln_shp + 1u); o = ap(o, " of "); o = apl(o, ln_nshp()); } }
        else if (i == 1) o = ap(o, ln_mode == 0 ? "Major key" : ln_mode == 1 ? "Minor key" : ln_mode == 2 ? "Major, 7ths" : "Minor, 7ths"); else { o = ap(o, "Chord "); o = apl(o, ln_step + 1u); }
    } else if (ln_pg == LN_SCALE) {
        x = i == 1 ? 58 : 230; w = i == 1 ? 170 : 84;
        if (i == 1) o = ap(o, ln_sc[ln_scale].n); else if (ln_pos) { o = ap(o, "Box "); o = apl(o, ln_pos); } else o = ap(o, "All");
    } else {
        x = i == 1 ? 52 : i == 2 ? 160 : 270; w = i == 0 ? 44 : i == 1 ? 106 : i == 2 ? 108 : 44;
        if (i == 1) o = ap(o, ln_pr[ln_prog].n); else if (i == 2) o = ap(o, dr_name[dr_pat]); else o = apl(o, dr_bpm);
    }
    *o = 0; ln_tile(i, x, w, b);
}

static uint32_t ln_kind(uint32_t s, uint32_t k) {                   /* what a place on the fretboard shows */
    const uint32_t f = ln_v + k, note = ln_open[s] + f;
    if (ln_pg == LN_FIND) {
        if (s != ln_ts) return K_NONE;
        if (f == ln_tf && (ln_next || ln_miss >= 3u)) return ln_next == 1u || !ln_next ? K_NEXT : K_GOOD;
        if (ln_now == (int32_t)note && !ln_next) return K_BAD;
        return !f ? K_BOX : K_NONE;
    }
    const uint32_t in = ln_in(note), t = ln_at(ln_i);
    if (ln_go == 1u && ln_run.s[t] == s && ln_run.f[t] == f) return K_NEXT;
    if (ln_now == (int32_t)note) return in ? K_GOOD : K_BAD;
    if (!in) return K_NONE;
    uint32_t box_ = !ln_pos; for (uint32_t i = 0; i < ln_run.n && !box_; i++) box_ = ln_run.s[i] == s && ln_run.f[i] == f;
    return !box_ ? K_DIM : (note + 120u - ln_root) % 12u ? K_BOX : K_ROOT;
}
static void ln_board(void) { ln_bnum(); for (uint32_t s = 0; s < 6; s++) for (uint32_t k = 0; k < 13; k++) ln_bset(s, k, ln_kind(s, k)); ln_bold = 0; }

static void ln_said(void) {                                         /* the line above the hint: what is played, and what it is here */
    char b[44], *o = b; uint16_t c = GREY;
    if (ln_pg == LN_MENU || ln_pg == LN_FIND) return;
    if (!rt_ver_ok || !dsp_new()) o = ap(o, "To hear you: DSP firmware v0.15");
    else if (ln_go == 2u && ln_now < 0) {
        const uint32_t n = 2u * ln_run.n - 1u, t = ln_t0 ? ln_t0 : 1u;
        o = apl(o, n); o = ap(o, " notes, "); o = apl(o, n * 600u / t); o = ap(o, " a minute, "); o = apl(o, ln_bad); o = ap(o, " wrong"); c = ln_bad ? AMBER : GREEN;
    } else if (ln_now < 0) o = ap(o, ln_pg == LN_SCALE ? (ln_go ? "Play the white note" : "Play, and see it on the neck") : ln_pg == LN_JAM ? "Play along" : "Pick the strings one by one");
    else {
        const uint32_t pc = (uint32_t)ln_now % 12u, root = ln_pg == LN_SCALE ? ln_root : ln_cr, d = (pc + 12u - root) % 12u;
        const uint32_t in = ln_pg == LN_SCALE ? ln_in(pc) : (ln_ch[ln_cc].m >> d) & 1u;
        o = ap(o, "You play "); o = ap(o, ln_note(pc)); o = apl(o, (uint32_t)ln_now / 12u - 1u); o = ap(o, in ? ": " : ": not in it ("); o = ap(o, ln_dl[d]); if (!in) *o++ = ')';
        c = in ? GREEN : ln_pg == LN_JAM ? AMBER : RED;
    }
    *o = 0; box(FSMALL, 6, 205, 308, 14, MID, b, c, BLACK);
}
static void ln_tones(void) {                                        /* right of the picture: name and notes of the chord */
    char b[16], *o = ln_name(b, ln_cr, ln_cc); *o = 0;
    box(FAUTO, 186, 54, 128, 42, MID, b, AMBER, BLACK);
    const uint32_t m = ln_ch[ln_cc].m; uint32_t y = 102;
    for (uint32_t d = 0; d < 12 && y < 192; d++) if ((m >> d) & 1u) {
        const char *l = d == 2 && (m & 16u) ? "9th" : d == 3 && (m & 16u) ? "sharp 9" : ln_dl[d];
        box(&FM, 194, y, 36, 18 + 2, LEFT, ln_note(ln_cr + d), d ? WHITE : AMBER, BLACK); box(FSMALL, 230, y, 84, 20, LEFT, l, GREY, BLACK); y += 20;
    }
    rect(186, y, 128, 204 - y, BLACK);
}
static void ln_steps(void) {                                        /* the seven chords of the key */
    for (uint32_t i = 0; i < 7; i++) {
        char b[16], *o = ln_name(b, ln_root + ln_ste[ln_mode & 1u][i], ln_dia[ln_mode][i]); *o = 0; const uint32_t on = i == ln_step; const uint16_t bg = on ? C_LEARN : i & 1u ? BLACK : C_PANEL;
        box(FSMALL, 190, 54 + i * 21, 44, 21, MID, ln_rom[ln_mode & 1u][i], on ? BLACK : GREY, bg); box(&FM, 234, 54 + i * 21, 80, 21, LEFT, b, on ? BLACK : WHITE, bg);
    }
}
static void ln_lamps(void) { for (uint32_t k = 0; k < 4; k++) rect(190 + k * 31, 120, 29, 8, k == dr_beat ? (k ? C_DRUM : WHITE) : C_OFF); }
static void ln_jam(void) {                                          /* chord now, the next one, bars, scale to play */
    char b[20], *o = ln_name(b, ln_cr, ln_cc); *o = 0;
    box(FAUTO, 186, 54, 128, 42, MID, b, AMBER, BLACK);
    const uint32_t n = ln_pr[ln_prog].bars, c = ln_pr[ln_prog].c[(ln_bar + 1u) % n];
    o = ap(b, "then "); o = ln_name(o, ln_root + (c >> 4), c & 15u); *o = 0; box(&FM, 186, 97, 128, 21, MID, b, WHITE, BLACK);
    ln_lamps();
    for (uint32_t i = 0; i < 12; i++) { o = b; if (i < n) o = apl(o, i + 1u); *o = 0; box(FSMALL, 190 + i % 6u * 20u + i % 6u / 2u, 132 + i / 6u * 17u, 19, 15, MID, b, i == ln_bar ? BLACK : GREY, i >= n ? BLACK : i == ln_bar ? C_LEARN : C_PANEL); }
    o = ap(b, "Solo in "); o = ap(o, ln_note(ln_root)); *o = 0; box(FSMALL, 186, 170, 128, 16, MID, b, GREY, BLACK);
    box(FSMALL, 186, 186, 128, 16, MID, ln_sc[ln_pr[ln_prog].sc].n, WHITE, BLACK);
}
static void ln_right(void) {                                        /* right end of the title */
    char b[16], *o = b; uint16_t f = GREY, c = C_PANEL;
    if (ln_pg == LN_JAM) { o = ap(o, dr_on ? "PLAYING" : "STOPPED"); if (dr_on) { f = BLACK; c = C_DRUM; } }
    else if (ln_pg == LN_SCALE && ln_go == 1u) { o = apl(o, ln_i + 1u); o = ap(o, " of "); o = apl(o, 2u * ln_run.n - 1u); f = BLACK; c = C_LEARN; }
    else if (ln_pg == LN_FIND) { o = apl(o, ln_hits); o = ap(o, " found"); f = ln_next == 2u ? BLACK : WHITE; if (ln_next > 1u) { f = BLACK; c = GREEN; } }
    *o = 0; title_right(b, f, c);
}
static void ln_ask(void) {
    char b[40], *o = b;
    if (!rt_ver_ok || !dsp_new()) o = ap(o, "Needs DSP firmware v0.15");
    else { o = ap(o, ln_next > 1u ? "Right: " : "Play "); o = ap(o, ln_note(ln_open[ln_ts] + ln_tf)); o = ap(o, " on the "); o = ap(o, ln_sn[ln_ts + 1u]); }
    *o = 0; box(FAUTO, 6, 191, 308, 28, MID, b, ln_next > 1u ? GREEN : WHITE, BLACK);
}
static const struct { const char *n, *d; } ln_mn[5] = {{"Chords", "17 kinds, and it hears each string"}, {"Scales", "16 scales, box by box, with practice"}, {"Chords of a key", "Which chords belong together"},
    {"Jam", "The drums play, it shows the chords"}, {"Find the note", "A game to learn the neck"}};
static void ln_row(uint32_t i) {
    const uint32_t on = i == ln_sel, y = 30 + i * 37; const uint16_t bg = on ? C_PANEL : BLACK;
    rect(6, y, 4, 35, on ? C_LEARN : BLACK); box(&FM, 10, y, 8, 35, LEFT, "", WHITE, bg);
    box(&FM, 18, y, 296, 20, LEFT, ln_mn[i].n, on ? WHITE : GREY, bg); box(FSMALL, 18, y + 20, 296, 15, LEFT, ln_mn[i].d, GREY, bg);
}
static void ln_draw(void) {                                         /* the whole page */
    static const char *const t[N_LN] = {"LEARN GUITAR", "CHORDS", "SCALES", "CHORDS OF A KEY", "JAM", "FIND THE NOTE"};
    ln_listen(ln_pg != LN_MENU);
    ln_bold = 1; ln_sig = dr_pat | dr_bpm << 8 | dr_on << 16;
    title(t[ln_pg], C_LEARN); ln_right();
    if (ln_pg == LN_MENU) { for (uint32_t i = 0; i < 5; i++) ln_row(i); return; }
    ln_f = ln_fld[ln_pg];
    for (uint32_t i = 0; i < ln_nf[ln_pg]; i++) ln_field(i);
    if (ln_pg == LN_SCALE || ln_pg == LN_FIND) ln_board(); else ln_grip_draw(ln_cr);
    if (ln_pg == LN_CHORD) ln_tones(); else if (ln_pg == LN_KEY) ln_steps(); else if (ln_pg == LN_JAM) ln_jam(); else if (ln_pg == LN_FIND) ln_ask();
    ln_said();
}
static const char *ln_hint(void) {
    switch (ln_pg) {
    case LN_CHORD: return "FEET, TOP: shape       PRESS LOW: back";
    case LN_SCALE: return ln_go == 1u ? "PRESS TOP: stop        PRESS LOW: back" : "TOP: practice   FEET: box   LOW: back";
    case LN_KEY: return "FEET, TOP: chord       PRESS LOW: back";
    case LN_JAM: return "TOP, RIGHT: play  LEFT: tap  LOW: back";
    case LN_FIND: return "RIGHT: skip   LEFT: show   LOW: back";
    default: return "TURN: choose   TOP: open   LOW: close";
    }
}

/* ---- controls ---- */
static uint32_t ln_wrap(uint32_t v, int32_t st, uint32_t n) { const int32_t t = ((int32_t)v + st) % (int32_t)n; return (uint32_t)(t < 0 ? t + (int32_t)n : t); }
static void ln_new(void) {                                          /* find the note: another question */
    const uint32_t last = ln_open[ln_ts] + ln_tf, nf = ln_lvl < 2u ? 5u : 13u;
    do {
        ln_rnd ^= g_ms; if (!ln_rnd) ln_rnd = 1; ln_rnd ^= ln_rnd << 13; ln_rnd ^= ln_rnd >> 17; ln_rnd ^= ln_rnd << 5;
        ln_ts = ln_strs ? ln_strs - 1u : (ln_rnd >> 8) % 6u; ln_tf = (ln_rnd >> 16) % nf; ln_flat = ln_rnd >> 31;
    } while (ln_open[ln_ts] + ln_tf == last || (!(ln_lvl & 1u) && !((0xAB5u >> ((ln_open[ln_ts] + ln_tf) % 12u)) & 1u)));
    ln_miss = ln_next = 0;
}
static void ln_redo(void) {                                         /* fields changed: everything below them */
    ln_calc(); for (uint32_t i = 0; i < ln_nf[ln_pg]; i++) ln_field(i);
    if (ln_pg == LN_SCALE || ln_pg == LN_FIND) { ln_bold = ln_pg == LN_SCALE; ln_board(); } else ln_grip_draw(ln_cr);
    if (ln_pg == LN_CHORD) ln_tones(); else if (ln_pg == LN_KEY) ln_steps(); else if (ln_pg == LN_JAM) ln_jam(); else if (ln_pg == LN_FIND) ln_ask();
    ln_right(); ln_said();
}
static void ln_stop(void) { if (ln_mine && dr_on) drum_set(12, 0); ln_mine = 0; ln_go = 0; ln_now = ln_cand = -1; }
static void ln_go_to(uint32_t pg) {
    ln_stop(); ln_pg = pg;
    if (pg == LN_JAM) ln_bar = 0;
    if (pg == LN_FIND) { ln_hits = 0; ln_v = 0; ln_new(); }
    ln_shp = 0; ln_calc(); draw_all();
}
static void ln_leave(void) { ln_listen(0); ln_stop(); ln_pg = LN_MENU; }
static void ln_turn(int32_t st) {                                   /* top knob: value of the field */
    if (ln_pg == LN_MENU) { const uint32_t was = ln_sel; ln_sel = ln_wrap(ln_sel, st, 5); ln_row(was); ln_row(ln_sel); return; }
    const uint32_t went = ln_go == 1u; ln_go = 0;
    if (ln_pg == LN_FIND) { if (ln_f) ln_strs = ln_wrap(ln_strs, st, 7); else ln_lvl = ln_wrap(ln_lvl, st, 4); ln_hits = 0; ln_new(); }
    else if (!ln_f) { ln_root = ln_wrap(ln_root, st, 12); ln_shp = 0; }
    else if (ln_pg == LN_CHORD) { if (ln_f == 1u) { ln_type = ln_wrap(ln_type, st, N_CH); ln_shp = 0; } else ln_shp = ln_wrap(ln_shp, st, ln_nshp()); }
    else if (ln_pg == LN_SCALE) { if (ln_f == 1u) { ln_scale = ln_wrap(ln_scale, st, N_SC); if (ln_pos > ln_sc_n()) ln_pos = 1; } else ln_pos = ln_wrap(ln_pos, st, ln_sc_n() + 1u); }
    else if (ln_pg == LN_KEY) { if (ln_f == 1u) ln_mode = ln_wrap(ln_mode, st, 4); else ln_step = ln_wrap(ln_step, st, 7); }
    else if (ln_f == 1u) { ln_prog = ln_wrap(ln_prog, st, N_PROG); ln_bar = 0; }
    else if (ln_f == 2u) { drum_try(13, ln_wrap(dr_pat, st, N_PATTERNS)); return; }      /* drawn by ln_service */
    else { const int32_t v = (int32_t)dr_bpm + st * (st > 3 || st < -3 ? 4 : st > 1 || st < -1 ? 2 : 1); drum_try(14, (uint32_t)(v < (int32_t)BPM_MIN ? (int32_t)BPM_MIN : v > (int32_t)BPM_MAX ? (int32_t)BPM_MAX : v)); return; }
    ln_redo(); if (went) draw_status();
}
static void ln_pick(int32_t st) {                                   /* bottom knob: field */
    if (ln_pg == LN_MENU) { ln_turn(st); return; }
    const uint32_t was = ln_f; ln_f = ln_wrap(ln_f, st, ln_nf[ln_pg]); ln_fld[ln_pg] = (uint8_t)ln_f; ln_field(was); ln_field(ln_f);
}
static void ln_next_shape(int32_t st) { ln_shp = ln_wrap(ln_shp, st, ln_nshp()); ln_redo(); }
static void ln_play(void) {                                         /* press the top knob, PLAY */
    if (ln_pg == LN_MENU) ln_go_to(ln_sel + 1u);
    else if (ln_pg == LN_CHORD) ln_next_shape(1);
    else if (ln_pg == LN_KEY) { ln_step = (ln_step + 1u) % 7u; ln_redo(); }
    else if (ln_pg == LN_JAM) { ln_bar = 0; ln_ph = 0; if (drum_set(12, !dr_on)) show_msg(MSG_DSP, AMBER); else ln_mine = dr_on; ln_redo(); }
    else if (ln_pg == LN_FIND) { ln_new(); ln_redo(); }
    else {
        if (!rt_ver_ok || !dsp_new()) { show_msg(MSG_DSP15, AMBER); return; }
        if (!ln_pos) ln_pos = 1;
        ln_go = ln_go == 1u ? 0 : 1u; ln_i = ln_bad = ln_t0 = 0; ln_now = ln_cand = -1; ln_redo(); draw_status();
    }
}
static void ln_foot(uint32_t right) {
    const int32_t st = right ? 1 : -1;
    if (ln_pg == LN_CHORD) ln_next_shape(st);
    else if (ln_pg == LN_SCALE) { const uint32_t n = ln_sc_n(); ln_go = 0; ln_pos = ln_wrap(ln_pos ? ln_pos - 1u : right ? n - 1u : 0u, st, n) + 1u; ln_redo(); draw_status(); }
    else if (ln_pg == LN_KEY) { ln_step = ln_wrap(ln_step, st, 7); ln_redo(); }
    else if (ln_pg == LN_JAM) { if (right) ln_play(); else { const uint32_t ms = tap_ms(); if (ms) tap_drums(ms); } }
    else if (ln_pg == LN_FIND) { if (right) ln_new(); else if (!ln_next) { ln_next = 1; ln_miss = 3; } ln_redo(); if (ln_next == 1u) ln_next = 0; }
    else ln_turn(st);
}
static void ln_back(void) { if (ln_pg == LN_MENU) scr_close(); else { ln_go_to(LN_MENU); } }

/* ---- listening: called all the time ---- */
static void ln_heard(void) {                                        /* ln_now is a new note */
    if (ln_pg == LN_SCALE && ln_go == 1u) {
        const uint32_t t = ln_at(ln_i), want = ln_open[ln_run.s[t]] + ln_run.f[t], p = ln_i ? ln_at(ln_i - 1u) : t, prev = ln_open[ln_run.s[p]] + ln_run.f[p];
        if ((uint32_t)ln_now == want) {
            if (!ln_i) ln_t0 = g_ms;
            if (++ln_i >= 2u * ln_run.n - 1u) { ln_go = 2; ln_i = 0; ln_t0 = (uint32_t)(g_ms - ln_t0) / 100u; draw_status(); }
            ln_right();
        } else if (((uint32_t)ln_now + 120u - want) % 12u && (uint32_t)ln_now % 12u != prev % 12u) ln_bad++;      /* an octave off is a mistake of the ear of the pedal, and the note before may still ring */
    } else if (ln_pg == LN_FIND && !ln_next) {
        if ((uint32_t)ln_now == ln_open[ln_ts] + ln_tf) { ln_next = (g_ms + 1200u) | 2u; ln_hits++; ln_right(); ln_ask(); }
        else if (((uint32_t)ln_now + 120u - ln_open[ln_ts] - ln_tf) % 12u) ln_miss++;
    } else if (ln_pg == LN_CHORD || ln_pg == LN_KEY || ln_pg == LN_JAM) {
        for (uint32_t s = 0; s < 6; s++) if (ln_g.f[s] >= 0 && ln_open[s] + ln_g.f[s] == ln_now && !(ln_ok >> s & 1u)) { ln_ok |= 1u << s; ln_gfoot(s); break; }
    }
}
static void ln_service(void) {
    if (ln_pg == LN_MENU) return;
    const int32_t was = ln_now;
    if (tun_ms != ln_seen) {                                        /* answers come ten times a second; two equal ones count */
        ln_seen = tun_ms; int32_t c = 0;
        const int n = tun_conf >= 20u && tun_hz10 >= 700u && tun_hz10 < 14000u ? tun_calc(tun_hz10, &c) : -1;
        if (n >= 0 && c > -450 && c < 450) { if (n + 12 == ln_cand) ln_now = ln_cand; ln_cand = n + 12; if (ln_now == ln_cand) ln_now_ms = g_ms; } else ln_cand = -1;
    }
    if (ln_now >= 0 && (uint32_t)(g_ms - ln_now_ms) > 600u) ln_now = -1;
    if (ln_now != was) { if (ln_now >= 0) ln_heard(); ln_said(); if (ln_pg == LN_SCALE || ln_pg == LN_FIND) ln_board(); }
    if (ln_pg == LN_FIND && ln_next > 1u && (int32_t)(g_ms - ln_next) > 0) { ln_new(); ln_redo(); }
    if (ln_pg != LN_JAM) return;
    const uint32_t sig = dr_pat | dr_bpm << 8 | dr_on << 16; static uint32_t beat = 9;
    if (sig != ln_sig) { ln_sig = sig; ln_field(2); ln_field(3); ln_right(); }
    if (dr_on && dr_phase < ln_ph && ln_ph >= 180000u) { ln_bar = (ln_bar + 1u) % ln_pr[ln_prog].bars; ln_calc(); ln_grip_draw(ln_cr); ln_jam(); }
    ln_ph = dr_phase;
    if (beat != dr_beat) { beat = dr_beat; ln_lamps(); }
}
