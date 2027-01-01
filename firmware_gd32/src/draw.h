/* Drawing on the 320x240 display. There is no frame buffer and the bus is slow, so nothing is cleared first and painted afterwards:
 * box() writes every pixel of its area exactly once, background included. That is what keeps the screens free of flicker. */
#pragma once
#include "bigfont.h"

#define RGB(c)  ((uint16_t)((((c) >> 8) & 0xF800u) | (((c) >> 5) & 0x07E0u) | (((c) >> 3) & 0x1Fu)))
#define BLACK   RGB(0x0C0E12u)       /* background */
#define C_PANEL RGB(0x1B1F27u)
#define C_OFF   RGB(0x333A46u)       /* empty part of a bar, borders */
#define GREY    RGB(0x9AA4B6u)
#define WHITE   RGB(0xF4F6FAu)
#define RED     RGB(0xFF4D4Du)
#define GREEN   RGB(0x5BD75Bu)       /* levels, pedal, "ok" */
#define AMBER   RGB(0xFFB020u)       /* preset edited, overdub */
/* one colour per block, the same on every screen */
#define C_AMP   RGB(0xFF7A30u)
#define C_GATE  RGB(0x2EC4B6u)
#define C_EQ    RGB(0x4DA3FFu)
#define C_CAB   RGB(0xB48CFFu)
#define C_FX    RGB(0xA8E05Fu)
#define C_DRIVE RGB(0xFF6B6Bu)
#define C_MOD   RGB(0xF27BD0u)
#define C_DELAY RGB(0x5CD6FFu)
#define C_REV   RGB(0x8FA2FFu)
#define C_DRUM  RGB(0xFFD23Fu)
#define C_GRP   C_DELAY

#define FSMALL ((const Font *)0)     /* 8x16 */
#define FAUTO  ((const Font *)1)     /* the largest of XL, L, M, 8x16 that fits */
enum { LEFT, MID, RIGHT };
#ifndef TEXT_CUT
#define TEXT_CUT(s, w)                /* the PC test counts texts that do not fit */
#endif

static void rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) {
    if (w && h) fill_rect(x, y, w, h, c);
}
static void frame(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) {
    rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c);
    rect(x, y + 1, 1, h - 2, c); rect(x + w - 1, y + 1, 1, h - 2, c);
}

static uint32_t glyph_of(const Font *f, char c) {
    if (!f->set) return (c < 32 || c > 126) ? '?' - 32u : (uint32_t)c - 32u;
    for (uint32_t k = 0; k < f->n; k++) if (f->set[k] == c) return k;
    return f->n - 1u;
}
static uint32_t char_w(const Font *f, char c) { return f ? f->adv[glyph_of(f, c)] : 8u; }
static uint32_t text_w(const Font *f, const char *s) { uint32_t w = 0; while (*s) w += char_w(f, *s++); return w; }

/* 0 = bg, 3 = fg, 1 and 2 in between (smooth edges) */
static uint16_t blend(uint16_t fg, uint16_t bg, uint32_t k) {
    const uint32_t r = ((uint32_t)(fg >> 11) * k + (uint32_t)(bg >> 11) * (3 - k)) / 3u;
    const uint32_t g = ((fg >> 5 & 63u) * k + (bg >> 5 & 63u) * (3 - k)) / 3u, b = ((fg & 31u) * k + (bg & 31u) * (3 - k)) / 3u;
    return (uint16_t)(r << 11 | g << 5 | b);
}
static void put_glyph(const Font *f, uint32_t x, uint32_t y, char ch, const uint16_t *pal) {
    const uint32_t g = glyph_of(f, ch), n = (uint32_t)f->adv[g] * f->h;
    const unsigned char *p = f->bits + f->off[g];
    set_window(x, y, f->adv[g], f->h);
    for (uint32_t i = 0; i < n; i++) {
        const uint16_t c = pal[(p[i >> 2] >> (6u - 2u * (i & 3u))) & 3u];
        data((uint8_t)(c >> 8)); data((uint8_t)c);
    }
}
static void put_small(uint32_t x, uint32_t y, uint32_t skip, uint32_t rows, char ch, uint16_t fg, uint16_t bg) {
    const unsigned char *g = font8x16[(ch < 32 || ch > 126) ? '?' - 32 : ch - 32];
    set_window(x, y, 8, rows);
    for (uint32_t r = 0; r < rows; r++) {
        for (uint32_t k = 0; k < 8; k++) {
            const uint16_t c = (g[skip + r] & (0x80u >> k)) ? fg : bg;
            data((uint8_t)(c >> 8)); data((uint8_t)c);
        }
    }
}
/* One line of text in a box of any size; text that is too long is cut off. In a box lower than 16 px the small font loses its empty rows. */
static void box(const Font *f, uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t al, const char *s, uint16_t fg, uint16_t bg) {
    if (f == FAUTO) {
        f = (h >= FXL.h && text_w(&FXL, s) <= w) ? &FXL : (h >= FL.h && text_w(&FL, s) <= w) ? &FL : (h >= FM.h && text_w(&FM, s) <= w) ? &FM : FSMALL;
    }
    uint32_t n = 0, tot = 0;
    while (s[n] && tot + char_w(f, s[n]) <= w) tot += char_w(f, s[n++]);
    if (s[n]) { TEXT_CUT(s, w); }
    const uint32_t fh = f ? f->h : (h < 16u ? h : 16u), top = (h - fh) / 2u, left = al == LEFT ? 0 : (al == MID ? (w - tot) / 2u : w - tot);
    rect(x, y, w, top, bg);
    rect(x, y + top + fh, w, h - top - fh, bg);
    y += top;
    rect(x, y, left, fh, bg);
    const uint16_t pal[4] = {bg, blend(fg, bg, 1), blend(fg, bg, 2), fg};
    uint32_t px = x + left;
    for (uint32_t i = 0; i < n; i++) {
        if (f) put_glyph(f, px, y, s[i], pal); else put_small(px, y, (16u - fh) / 2u, fh, s[i], fg, bg);
        px += char_w(f, s[i]);
    }
    rect(px, y, x + w - px, fh, bg);
}
/* n characters of the 8x16 font, magnified; used by the installer screen */
static void text_px(uint32_t x, uint32_t y, const char *s, uint16_t fg, uint16_t bg, uint32_t sc, uint32_t n) {
    for (uint32_t i = 0; i < n && x + 8 * sc <= 320; i++, x += 8 * sc) {
        char ch = *s ? *s++ : ' ';
        if (ch < 32 || ch > 126) ch = '?';
        const unsigned char *g = font8x16[ch - 32];
        set_window(x, y, 8 * sc, 16 * sc);
        for (uint32_t yy = 0; yy < 16 * sc; yy++) {
            for (uint32_t xx = 0; xx < 8 * sc; xx++) {
                const uint16_t c = (g[yy / sc] & (0x80u >> (xx / sc))) ? fg : bg;
                data((uint8_t)(c >> 8)); data((uint8_t)c);
            }
        }
    }
}
static void line(uint32_t row, const char *s, uint16_t fg) { text_px(4, 2 + row * 16, s, fg, BLACK, 1, 39); }

/* Horizontal bar, v of max */
static void bar(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t v, uint32_t max, uint16_t c) {
    const uint32_t f = max ? (v > max ? max : v) * w / max : 0;
    rect(x, y, f, h, c); rect(x + f, y, w - f, h, C_OFF);
}
/* Small sign: filled = active */
static void chip(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const char *s, uint32_t on, uint16_t c) {
    box(FSMALL, x, y, w, h, MID, s, on ? BLACK : GREY, on ? c : C_OFF);
}
