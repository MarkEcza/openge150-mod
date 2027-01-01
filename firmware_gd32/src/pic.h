/* Dials, and pictures of what an effect does to the sound, for the 320x240 display. Like box(), each of them writes every pixel of its
 * area exactly once: no flicker. Whole numbers only (no FPU); the editor draws the same pictures (editor/js/scope.js). Included by ui.h. */
#pragma once

static void px_out(uint16_t c) { data((uint8_t)(c >> 8)); data((uint8_t)c); }
/* one turn = 1024, result -256..256 (parabola) */
static int32_t isin(uint32_t a) { const uint32_t x = a & 511u; const int32_t y = (int32_t)((x * (512u - x)) >> 8); return (a & 512u) ? -y : y; }
static uint32_t isqrt(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; for (; b; b >>= 2) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; } return r; }
static int32_t lim(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : (v > hi ? hi : v); }
/* angle of (x, y), clockwise from straight down, one turn = 1024 */
static uint32_t iang(int32_t x, int32_t y) {
    const uint32_t ax = (uint32_t)(x < 0 ? -x : x), ay = (uint32_t)(y < 0 ? -y : y), hi = ax > ay ? ax : ay, lo = ax > ay ? ay : ax;
    if (!hi) return 0;
    const uint32_t z = lo * 128u / hi, a = z + (z * (128u - z) * 45u >> 14), q = ax > ay ? 256u - a : a;       /* 0..256 from the vertical */
    return x <= 0 ? (y >= 0 ? q : 512u - q) : (y < 0 ? 512u + q : (1024u - q) & 1023u);
}

/* Round knob, d x d pixels: ring up to v of max, pointer; smooth edges */
static void dial(uint32_t x, uint32_t y, uint32_t d, uint32_t v, uint32_t max, uint16_t c, uint16_t bg) {
    const uint32_t a0 = 128u + (max ? (v > max ? max : v) * 768u / max : 0u);
    const int32_t sx = -isin(a0), sy = isin(a0 + 256u), R = (int32_t)d * 8, rt = d < 33u ? 40 : (int32_t)d * 16 / 10, rd = R - rt - (d < 33u ? 16 : 30);   /* 1/16 pixel */
    set_window(x, y, d, d);
    for (uint32_t r = 0; r < d; r++) for (uint32_t k = 0; k < d; k++) {
        const int32_t px = 2 * (int32_t)k - (int32_t)(d - 1u), py = 2 * (int32_t)r - (int32_t)(d - 1u), rr = (int32_t)isqrt((uint32_t)(px * px + py * py) * 64u);
        if (rr > rd + 8) {
            const int32_t e1 = lim((R - rr) * 3 / 16, 0, 3), e2 = lim((rr - (R - rt) + 8) * 3 / 16, 0, 3), e = e1 < e2 ? e1 : e2;
            const uint32_t a = e ? iang(px, py) : 0;
            px_out(e && a >= 128u && a <= 896u ? blend(a <= a0 && v ? c : C_OFF, bg, (uint32_t)e) : bg);
        } else {
            const int32_t dot = (px * sx + py * sy) >> 8, cr = (px * sy - py * sx) >> 4;           /* half pixels; 1/32 pixel */
            const uint32_t on = dot > (d < 33u ? 1 : rd / 28) && dot < rd / 8 - 1 ? (uint32_t)lim(((d < 33u ? 30 : 46) - (cr < 0 ? -cr : cr) + 16) * 3 / 32, 0, 3) : 0u;
            px_out(on ? blend(WHITE, BLACK, on) : blend(BLACK, bg, (uint32_t)lim((rd - rr + 8) * 3 / 16, 0, 3)));
        }
    }
}

/* ---- pictures ---- */
/* Notes and steps as in the DSP (firmware/src/effects.c: s_arp, s_slice); editor/test/sound_test.mjs compares them */
static const int8_t pic_arp[11][9] = {
    {2, 0, 12}, {4, 0, 7, 12, 7}, {4, 0, 4, 7, 12}, {4, 0, 3, 7, 12}, {6, 0, 3, 7, 12, 7, 3}, {4, 0, 5, 7, 12},
    {8, 0, 4, 7, 11, 12, 11, 7, 4}, {8, 0, 3, 7, 10, 12, 10, 7, 3}, {8, 0, 3, 6, 9, 12, 9, 6, 3}, {8, 0, 3, 5, 7, 10, 12, 15, 12}, {8, 0, 12, 24, 12, 7, 19, 0, 24}};
static const uint8_t pic_slice[11][2] = {{0x55, 0x55}, {0xAA, 0xAA}, {0xDD, 0xDD}, {0x49, 0x49}, {0x5B, 0x5B}, {0x6D, 0x6D}, {0x55, 0xAA}, {0x33, 0xCC}, {0x2D, 0xD2}, {0x17, 0xE8}, {0x9D, 0x6B}};
static const uint8_t pic_stf[16] = {20, 75, 45, 95, 10, 60, 85, 35, 100, 25, 70, 50, 5, 90, 40, 65};       /* step filter: s_stf */
enum { P_CURVE, P_AREA, P_BAND };                                    /* line; line with the area below; band around the middle */
static uint32_t pic_kind(uint32_t e, uint32_t t) { return (e == 0 && (t == 0 || t == 2 || t == 3 || t == 13 || t == 17)) ? P_AREA : ((e == 0 && t == 10) || (e == 2 && t == 3)) ? P_BAND : P_CURVE; }
/* x = 0..1023 from left to right; curve -256..256, area and band 0..256 */
static int32_t pic_fn(uint32_t e, uint32_t t, int32_t p0, int32_t p1, uint32_t x) {
    static const int8_t iv[11] = {-24, -12, -5, 5, 7, 12, 14, 16, 17, 19, 24};
    const int32_t X = (int32_t)x;
    if (e == 1 && t == 3) { const int32_t s = isin(x * 2u), a = (s < 0 ? -s : s) * 2 - 230; return lim(a * (256 + p0 * 30) / 256, -215, 225); }
    if (e == 1) {
        const int32_t s = isin(x * 3u) * (256 + p0 * (t == 0 ? 16 : t == 1 ? 34 : t == 4 ? 90 : 50)) / 256, a = s < 0 ? -s : s;
        return t == 0 ? s * 300 / (a + 110) * 4 / 5 : t == 1 ? lim(s, -215, 215) : t == 4 ? lim(s, -225, 225) + isin(x * 24u) / 14 : lim(s, -120, 225);
    }
    if (e == 2) {
        const uint32_t ph = x * (uint32_t)(100 + p0 * 7) / 100u; const int32_t s = isin(ph);
        if (t == 1) { const int32_t q = (int32_t)(ph & 1023u); return ((q < 512 ? q : 1023 - q) - 256) * p1 / 105; }
        if (t == 3) return 236 - p1 * (256 - s) * 23 / 5400;
        if (t == 5) return isin(x * 6u) * ((100 - p1) * 256 + p1 * isin(ph * 2u)) / 27500;
        if (t == 7) return isin(x * 7u + (uint32_t)(isin(ph) * p1 / 110 + 1024)) * 210 / 256;
        if (t == 8) return lim(s * 3 / 2, -256, 256) * p1 / 112;
        if (t == 9) return (isin(x * 9u) + isin(x * 9u + x * (uint32_t)(p0 + 20) / 60u)) * 110 / 256;
        return s * p1 / 108;
    }
    switch (t) {
        case 0: { const int32_t d = (1024 - X) >> 2, in = (d * d) >> 8, o = in + (176 - in) * p0 / 125; return (X < 24 + p1 * 2 && o < 240) ? 240 : o; }
        case 1: return lim(isin(x * 3u) * (100 + p0 * 2) / 120, -225, 225);
        case 2: case 3: { const int32_t w = 210 - p1 * 17 / 10, d = X - (150 + p0 * 6); return 24 + (110 + p1) * (w * w) / (w * w + d * d); }
        case 4: { const int32_t u = lim((X - 300) * 256 / 424, 0, 256); return iv[(p0 + 5) / 10] * 10 * ((u * u >> 8) * (768 - 2 * u) >> 8) / 256; }
        case 5: { const uint32_t ph = (x * 3u) & 1023u; return ((225 - (int32_t)ph * 450 / 1024) * p0 + isin(ph) * (100 - p0) * 4 / 5) / 100; }
        case 6: { const uint32_t ph = (x * 2u) & 1023u, u = ph & 511u; const int32_t g = ph < 512u ? 1 : -1, r = (int32_t)(512u - u) * isin(u * 6u) / 512 * p1 / 250; return ((150 * g + g * r) * (p0 + 20) + isin(ph) * (100 - p0) * 3 / 5) / 120; }
        case 9: return (isin(x * 4u) * 100 + isin(x * 2u) * p0 + isin(x * 8u) * p1 * 7 / 10) / (108 + p0 + p1 * 7 / 10);
        case 10: { const int32_t u = lim(X * 256 / (50 + p0 * 9), 0, 256); return u * (512 - u) * 15 / 4096; }
        case 13: { const int32_t u = lim(X * 256 / (40 + p1 * 7), 0, 256); return u * (512 - u) / 256 * (110 + p0 * 13 / 10) / 256; }
        case 14: { const uint32_t ph = ((x * 3u) & 1023u) * (uint32_t)(128 + p0 * 3) >> 7; return (512 - (int32_t)(ph & 1023u)) * 220 / 512; }
        case 16: return (isin(x * 2u) * 100 + isin(x * 4u) * p0 * 8 / 10 + isin(x * 6u) * p0 * 6 / 10 + isin(x * 12u) * p1 * (1024 - X) / 1400) / (104 + p0 * 11 / 10 + p1 / 2);
        case 17: {                                                   /* the two strongest tones of the vowel at the end */
            static const uint16_t vw[5][2] = {{448, 625}, {290, 805}, {145, 874}, {290, 496}, {168, 448}}; static const uint8_t to[11] = {0, 0, 1, 2, 2, 1, 2, 0, 3, 4, 4};
            const int32_t d1 = X - vw[to[(p0 + 5) / 10]][0], d2 = X - vw[to[(p0 + 5) / 10]][1], a1 = 225 * 1800 / (1800 + d1 * d1 / 2), a2 = 185 * 1800 / (1800 + d2 * d2 / 2); return 14 + (a1 > a2 ? a1 : a2);
        }
        default: { const uint32_t st = 8u + (uint32_t)p0; const int32_t q = 6 + p1, s = isin(x / st * st * 2u) * 230 / 256; return (s + (s < 0 ? -q : q) / 2) / q * q; }
    }
}
/* Picture of effect block e with type t and the values p, w (at most 312) x h pixels */
static void pic(uint32_t e, uint32_t t, const uint16_t *p, uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c, uint16_t bg) {
    static uint8_t a[312], b[312];                                   /* lit rows of each column: from a up to b */
    const int32_t H = (int32_t)h, mid = H / 2, th = h > 30u ? 3 : 2, p0 = p[0], p1 = p[1];
    uint32_t dimmed = 0;
    if (w > 312u) w = 312u;
    if (e == 2 && t == 6) {                                          /* slicer: eight steps, left above right */
        const uint8_t *s = pic_slice[(p1 + 5) / 10]; const uint32_t hh = h / 2u;
        set_window(x, y, w, h);
        for (uint32_t r = 0; r < h; r++) for (uint32_t k = 0; k < w; k++) {
            const uint32_t i = k * 8u / w, lo = r >= hh, q = lo ? r - hh : r, gap = k + 1u == w || (k + 1u) * 8u / w != i || (k + 2u) * 8u / w != i;
            px_out(gap || q + 1u >= hh ? bg : ((s[lo] >> i) & 1u) ? c : q + 3u >= hh ? C_OFF : bg);
        }
        return;
    }
    if (e == 0 && (t == 7 || t == 8)) {                              /* arpeggio: the notes as stairs */
        const int8_t *s = pic_arp[(p0 + 5) / 10]; const uint32_t n = (uint32_t)s[0]; int32_t top = 12;
        for (uint32_t i = 1; i <= n; i++) if (s[i] > top) top = s[i];
        for (uint32_t k = 0; k < w; k++) { const uint32_t i = k * n / w, gap = k + 1u == w || (k + 1u) * n / w != i || (k + 2u) * n / w != i; b[k] = (uint8_t)h; a[k] = (uint8_t)(gap ? H : H - H / 8 - 1 - (H - H / 8 - 2) * s[i + 1u] / top); }
    } else if (e == 0 && (t == 12 || t == 15)) {                     /* harmony: note and voice side by side, four times */
        static const int8_t iv[11] = {-12, -8, -7, -5, -3, 4, 5, 7, 9, 12, 4}, me[4] = {0, 4, 7, 5};
        for (uint32_t k = 0; k < w; k++) {
            const uint32_t i = k * 8u / w, gap = k + 1u == w || (k + 1u) * 8u / w != i || ((i & 1u) && (k + 3u) * 8u / w != i), q = (uint32_t)(p0 + 5) / 10u;
            const int32_t n = me[i / 2u] + (i & 1u ? (q == 10u && (i & 2u) ? 7 : iv[q]) : 0); b[k] = (uint8_t)h; a[k] = (uint8_t)(gap ? H : H - lim((n + 15) * (H - 1) / 34, 1, H - 1));
            if (!(i & 1u) && !gap) b[k] = (uint8_t)lim(a[k] + th, 0, H);                            /* what is played: only its top */
        }
    } else if (e == 2 && t == 10) {                                  /* step filter: sixteen steps */
        for (uint32_t k = 0; k < w; k++) { const uint32_t i = k * 16u / w, gap = k + 1u == w || (k + 1u) * 16u / w != i; b[k] = (uint8_t)h; a[k] = (uint8_t)(gap ? H : H - 2 - (H - 3) * pic_stf[i] / 100); }
    } else if (e == 3 && t == 5) {                                   /* dual: left above, right below at 3/4 of the time */
        for (uint32_t k = 0; k < w; k++) {
            const uint32_t wd = w > 100u ? 5u : 2u; int32_t v[2];
            for (uint32_t s = 0; s < 2; s++) { const uint32_t dt = (uint32_t)lim((int32_t)w * p0 / (s ? 1333 : 1000), 3, 312), n = k / dt; int32_t hh = mid - 1; for (uint32_t i = 0; i < n && hh; i++) hh = hh * lim(p1, 6, 93) / 100; v[s] = k % dt < wd ? hh : 0; }
            a[k] = (uint8_t)(mid - v[0]); b[k] = (uint8_t)(mid + v[1]);
        }
    } else if (e == 3) {                                             /* delay: the note, then its echoes; one second wide */
        const uint32_t dt = lim((int32_t)w * p0 / 1000, 3, 312), wd = dt > 6u ? (w > 100u ? 5u : 3u) : 2u; uint32_t k0 = 0, n = 0; int32_t hh = H;
        for (uint32_t k = 0; k < w; k++) {
            if (k - k0 >= dt) { k0 += dt; n++; hh = n == 1u ? H * lim(p1, 6, 100) / 100 : hh * lim(p1, 6, 93) / 100; }
            const uint32_t q = k - k0;
            a[k] = b[k] = (uint8_t)h;
            if (t == 3 && n) a[k] = (uint8_t)(H - hh * (int32_t)q / (int32_t)dt);                   /* rising: played backwards */
            else if (q < wd + (t == 4 ? lim((int32_t)n, 0, 4) : 0) && hh) { if (t == 2 && n) { a[k] = (uint8_t)(n & 1u ? mid - hh / 2 : mid + 1); b[k] = (uint8_t)(n & 1u ? mid : mid + 1 + (hh - 1) / 2); } else a[k] = (uint8_t)(H - hh); }
        }
    } else if (e == 4) {                                             /* reverb: the tail; one bar every third column */
        for (uint32_t k = 0; k < w; k++) {
            const int32_t X = (int32_t)(k / 3u * 3u * 1024u / w), T = (t == 0 ? 50 : t == 2 ? 80 : t == 4 ? 180 : 110) + p0 * (t == 0 ? 3 : 8), q = T * 256 / (T + X); const uint32_t z = k / 3u;
            int32_t v = q * q / 256 * q / 256 * (int32_t)(180u + ((z * 73u ^ z * 29u) & 63u)) / 256;
            if (t == 5) v = X > 102 + p0 * 9 ? 0 : 150 + (int32_t)((z * 73u ^ z * 29u) & 63u);
            if ((t == 1 || t == 3 || t == 4) && X < 70) v = v * (X + 20) / 90;
            if (t == 4 && z % 3u == 1u) v = v * (100 - p1 * 7 / 10) / 100;
            if (t == 3 && z % 4u == 2u) v += (int32_t)(40u + (z * 37u & 63u)) * p1 / 100;
            a[k] = (uint8_t)(k % 3u == 2u ? H : H - lim(v * H / 256, 1, H)); b[k] = (uint8_t)h;
        }
    } else {
        const uint32_t kind = pic_kind(e, t); int32_t last = 0;
        for (uint32_t k = 0; k <= w; k++) {
            const int32_t v = pic_fn(e, t, p0, p1, (k < w ? k : w - 1u) * 1024u / w);
            if (kind == P_BAND) { if (k < w) { const int32_t q = lim(v * (mid - 1) / 256, 0, mid - 1); a[k] = (uint8_t)(mid - q); b[k] = (uint8_t)(mid + q + 1); } continue; }
            const int32_t yy = kind == P_AREA ? lim(H - th - v * (H - th) / 256, 0, H - th) : lim(mid - th / 2 - v * (mid - 2) / 256, 0, H - th);
            if (k) { a[k - 1u] = (uint8_t)(yy < last ? yy : last); b[k - 1u] = (uint8_t)((yy > last ? yy : last) + th); }
            last = yy;
        }
        dimmed = kind == P_AREA;
    }
    const uint16_t dim = blend(c, bg, 1);
    set_window(x, y, w, h);
    for (uint32_t r = 0; r < h; r++) for (uint32_t k = 0; k < w; k++) px_out(r >= a[k] && r < b[k] ? c : (dimmed && r >= b[k] ? dim : bg));
}

/* First bar of the drum patterns as in the DSP (firmware/src/drums.c, s_src): steps per beat; cymbals (or click), snare, kick with two bits
 * per step: 1 soft, 2 normal, 3 accent. editor/test/drums_test.mjs compares them. */
static const struct { uint32_t n, row[3]; } pic_drum[8] = {
    {4, {0x02020203u, 0x00000000u, 0x00000000u}},
    {4, {0x12121212u, 0x03000300u, 0x00230003u}},
    {4, {0x02020202u, 0x03000300u, 0x00232003u}},
    {3, {0x00492492u, 0x000C00C0u, 0x00403003u}},
    {4, {0x12121212u, 0x03000300u, 0xA3A3A3A3u}},
    {4, {0x16565656u, 0x43044300u, 0x08200083u}},
    {4, {0x11111111u, 0x00020000u, 0x00100003u}},
    {4, {0x22222222u, 0x03000300u, 0x20032003u}}};
/* One beat (0..3) of the pattern, 78 x 45 pixels; lit = this beat is sounding */
static void pic_beat(uint32_t p, uint32_t q, uint32_t lit, uint32_t x, uint32_t y, uint16_t c) {
    const uint32_t n = pic_drum[p].n; const uint16_t bg = lit ? C_OFF : C_PANEL, col[4] = {lit ? C_PANEL : C_OFF, blend(c, bg, 1), c, c};
    set_window(x, y, 78, 45);
    for (uint32_t r = 0; r < 45u; r++) {
        const uint32_t row = pic_drum[p].row[r / 15u] >> (2u * n * q), v = r % 15u;
        for (uint32_t k = 0; k < 78u; k++) {
            const uint32_t i = k * n / 78u, u = k - (i * 78u + n - 1u) / n, w = 78u / n, a = (row >> (2u * i)) & 3u, m = a == 3u ? 1u : 3u;
            px_out(u < 2u || u + 2u > w ? bg : a ? (v < m || v > 14u - m ? bg : col[a]) : (v < 6u || v > 8u ? bg : col[0]));
        }
    }
}
