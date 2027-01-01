/* The guitarist on the tuner screen: asleep without a note, worried and leaning towards flat or sharp, jumping up with a wink when it is in tune.
 * Head, hair and height are springs, so everything arrives a little late and swings out. Whole numbers only. Every pixel of her area is written once
 * per picture, in slices of TG_SLICE rows so that switches and the DSP link never wait for a whole picture, and only while something moves.
 * Art: based on "Kuudere Visual Novel Sprite" by LisadiKaprio, CC BY 4.0; see tools/make_tuner_girl.py. Included by ui.h. */
#pragma once
#include "tun_girl_art.h"
#define TG_X 2
#define TG_Y 26
#define TG_W 150
#define TG_H 192
#define TG_MS 50u                                                   /* at most 20 pictures a second */
#define TG_SLICE 16
#define TG_RING 255u                                                /* row buffer: colours that are not in her palette */
#define TG_STAR 254u
typedef struct { int32_t x, v; } Spring;                            /* 1/256 pixel, 1/256 pixel per picture */
static Spring tg_up, tg_lean, tg_bob, tg_hx, tg_hy;                 /* height, lean, head, hair sideways and up */
static uint32_t tg_mood, tg_t;                                      /* 0 asleep, 1 not in tune, 2 in tune; pictures since that changed */
static int32_t tg_f;                                                /* first row that has something of her on it */
static int32_t tg_y = TG_H;                                         /* next row of the picture being drawn; TG_H = finished */

static void tg_spring(Spring *s, int32_t to, int32_t k, int32_t d) { s->v += ((to - s->x) * k - s->v * d) / 256; s->x += s->v; }
/* Row r of her frame, taken from one layer that is moved dx to the right */
static void tg_row(uint8_t *b, const TgLayer *l, int32_t r, int32_t dx) {
    r -= l->y;
    if (r < 0 || r >= l->h) return;
    int32_t x = l->x + dx, i0 = x < 0 ? -x : 0, i1 = x + l->w > TG_W ? TG_W - x : l->w;
    const uint8_t *p = l->p + r * l->w + i0, *const e = l->p + r * l->w + i1;
    for (b += x + i0; p < e; p++, b++) if (*p) *b = *p;
}
static void tg_slice(void) {
    static const uint8_t star[5][2] = {{8, 22}, {128, 40}, {116, 14}, {142, 78}, {136, 108}};
    static const TgLayer *const arm[4] = {&tg_arm1, &tg_arm2, &tg_arm1, &tg_arm0};
    const TgLayer *const face = tg_mood == 2u ? &tg_happy : tg_mood ? &tg_worry : &tg_sleep;
    const int32_t top = TG_H - tg_up.x / 256, lean = tg_lean.x / 256, hy = top + tg_bob.x / 256, bx = lean / 3;                      /* where row 0 of body and head is */
    const int32_t hs = tg_hx.x / 256, hv = tg_hy.x / 256, end = tg_y + TG_SLICE < TG_H ? tg_y + TG_SLICE : TG_H;
    const int32_t br = 3 + (isin(tg_t * 12u) + 256) * 4 / 512;      /* the bubble at her nose breathes */
    set_window(TG_X, TG_Y + (uint32_t)tg_y, TG_W, (uint32_t)(end - tg_y));
    for (int32_t y = tg_y; y < end; y++) {
        uint8_t b[TG_W];
        for (uint32_t i = 0; i < TG_W; i++) b[i] = 0;
        const int32_t t = y - hy, k = t > 40 ? t - 40 : 0, sw = hs * k / 56, sp = hv * k / 80;                                       /* side hair: the ends swing the most, and fly apart when she drops */
        tg_row(b, &tg_back, t, lean + sw / 2);
        tg_row(b, &tg_body, y - top, bx);
        tg_row(b, arm[tg_mood == 2u ? tg_t / 2u % 4u : 0], y - top, bx);                                                             /* she plays while it is in tune */
        tg_row(b, &tg_head, t, lean); tg_row(b, face, t, lean);
        tg_row(b, &tg_left, t, lean + sw - sp); tg_row(b, &tg_right, t, lean + sw + sp);
        if (tg_mood == 2u) {
            for (uint32_t s = 0; s < 5; s++) {                      /* sparkles, one after the other */
                const int32_t n = (int32_t)((tg_t + s * 4u) % 20u), r = n < 6 ? n : n < 12 ? 12 - n : 0, dy = y - star[s][1], ay = dy < 0 ? -dy : dy;
                for (int32_t dx = -r; r && ay <= r && dx <= r; dx++) { const int32_t ax = dx < 0 ? -dx : dx; if (ax * ay * 2 < r) b[star[s][0] + dx] = TG_STAR; }
            }
        } else if (!tg_mood) {
            const int32_t cx = 57 + lean + br, dy = y - (hy + 79 - br), o = br * br + br, q = (br - 1) * (br - 1) + br - 1;
            for (int32_t dx = -br; dx <= br; dx++) { const int32_t d = dx * dx + dy * dy; if (d <= o && d > q) b[cx + dx] = TG_RING; else if (br > 5 && dx == -br / 2 && dy <= -br / 3 && dy >= -br / 2 - 1) b[cx + dx] = TG_STAR; }
        }
        for (uint32_t i = 0; i < TG_W; i++) px_out(!b[i] ? BLACK : b[i] == TG_RING ? C_DELAY : b[i] == TG_STAR ? RGB(0xFFF0A0u) : tg_pal[b[i]]);
    }
    tg_y = end;
}
static void tg_open(void) { tg_up.x = 0; tg_up.v = tg_lean.x = tg_lean.v = tg_bob.x = tg_bob.v = tg_hx.x = tg_hx.v = tg_hy.x = tg_hy.v = 0; tg_mood = 0; tg_t = 0; tg_y = tg_f = TG_H; }
/* The next picture. n < 0: no note; c = deviation in 0.1 cent */
static void tg_step(int n, int32_t c, uint32_t good) {
    const uint32_t mood = n < 0 ? 0 : good ? 2u : 1u;
    if (mood != tg_mood) { tg_mood = mood; tg_t = 0; }
    tg_t++;
    const int32_t a = c < 0 ? -c : c, near = 146 - lim(a, 0, 500) * 20 / 500;                         /* the closer, the further up she comes */
    const int32_t v0 = tg_up.v, l0 = tg_lean.v;
    if (mood == 2u && tg_t > 12u && tg_t % 14u == 0) tg_up.v += 4 * 256;                              /* hops while it stays in tune */
    tg_spring(&tg_up, (mood == 2u ? 176 : mood ? near : 96) * 256, 56, mood == 2u ? 80 : 110);
    if (tg_up.x > 187 * 256) { tg_up.x = 187 * 256; if (tg_up.v > 0) tg_up.v = 0; }                   /* her picture ends there */
    tg_spring(&tg_lean, mood == 1u ? lim(c, -300, 300) * 7 * 256 / 300 : 0, 50, 80);
    tg_spring(&tg_bob, mood ? 0 : isin(tg_t * 12u) * 3 / 2, 70, 100); tg_bob.v += (tg_up.v - v0) / 6;  /* the head is late, the hair even later */
    tg_spring(&tg_hy, 0, 44, 36); tg_hy.v += (tg_up.v - v0) / 2;
    tg_spring(&tg_hx, 0, 38, 32); tg_hx.v -= (tg_lean.v - l0) * 2;
    if (tg_up.x < 0) tg_up.x = 0;
    tg_hy.x = lim(tg_hy.x, -8 * 256, 8 * 256); tg_hx.x = lim(tg_hx.x, -10 * 256, 10 * 256); tg_bob.x = lim(tg_bob.x, -5 * 256, 5 * 256); tg_lean.x = lim(tg_lean.x, -9 * 256, 9 * 256);
    static uint32_t last; uint32_t now = mood == 2u ? tg_t : mood ? 0 : (uint32_t)((isin(tg_t * 12u) + 256) * 6 / 512);     /* nothing moved: nothing to draw */
    now = now * 31u + (uint32_t)(tg_up.x / 256); now = now * 31u + (uint32_t)(tg_lean.x / 256); now = now * 31u + (uint32_t)(tg_bob.x / 256);
    now = now * 31u + (uint32_t)(tg_hx.x / 256); now = now * 31u + (uint32_t)(tg_hy.x / 256); now = now * 4u + mood;
    if (now != last || tg_t < 2u) { last = now; int32_t f = TG_H - tg_up.x / 256 - 8; if (f < 0 || mood == 2u) f = 0;                    /* rows that are black before and after are left out */
        tg_y = f < tg_f ? f : tg_f; if (tg_y > TG_H - 1) tg_y = TG_H - 1; tg_f = f; }
}
