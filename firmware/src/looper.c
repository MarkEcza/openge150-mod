/* Looper. States and actions: docs/EFFECTS_LOOPER.md.
 *
 * Memory: the loop exists twice, as version 0 and version 1, both 80 s long. They are divided into chunks of 64 frames, and one bit per
 * chunk says which version is the current one. An overdub never changes what is there: on its first visit to a chunk it copies the chunk
 * into the other version, turns the bit over and then adds to the copy. So the state before the overdub stays complete, no matter where
 * the overdub started or how many rounds it took, and undo/redo is one switch instead of a copy of up to 15 MB.
 *
 * The SDRAM is slow and not cached. Per audio block there are at most 32 + 64 + 32 reads and 64 + 32 + 32 writes of one frame each.
 * Clicks: playback, overdub and undo use 5.3 ms fades. The sound that is still ringing when a recording is closed is recorded for
 * 256 more frames and faded over into the start of the loop, so the seam is continuous; the length does not change.
 * Actions take effect at block borders (0.67 ms); after that the length is exact to the sample for as long as the loop exists. */
#include <string.h>
#include "looper.h"

#define HOT __attribute__((section(".ramfunc")))
#define CHUNK 64u
#define NCHUNK (LOOPER_MAX_FRAMES / CHUNK)
#define FADE 256u                                 /* frames: 5.3 ms */
#define MIN_LEN 4800u                             /* 0.1 s: shorter recordings go on until they reach it */

static volatile uint32_t *volatile s_mem;
static uint32_t s_cur[(NCHUNK + 31u) / 32u], s_new[(NCHUNK + 31u) / 32u];   /* current version; changed by the last overdub */
static uint32_t s_st, s_pos, s_len, s_tail;       /* s_tail: frames of the seam still to be recorded */
static uint32_t s_close;                          /* close the recording as soon as it is long enough: 1 play, 2 stop */
static uint32_t s_have, s_undone, s_pend;         /* an overdub exists; it is switched off; action waiting for silence */
static float s_play, s_dub, s_lev;                /* fades 0..1; smoothed level * gain */
static volatile uint32_t s_q[8], s_qw, s_qr;      /* actions main -> audio */
static volatile float s_level = 1.0f;            /* = 80 */
static volatile uint32_t s_o_st, s_o_pos, s_o_len, s_o_fl;                  /* for looper_get */

static inline int absent(void) { return s_mem == 0; }

void looper_init(volatile uint32_t *mem)
{
    __asm__ volatile("cpsid i");
    s_st = LOOPER_EMPTY; s_pos = s_len = s_tail = s_close = s_have = s_undone = s_pend = 0;
    s_play = s_dub = s_lev = 0.0f; s_qr = s_qw;
    s_o_st = mem ? LOOPER_EMPTY : LOOPER_NONE; s_o_pos = s_o_len = s_o_fl = 0;
    s_mem = mem;
    __asm__ volatile("cpsie i");
}
void looper_action(unsigned a)
{
    if (absent() || a < LOOPER_MAIN || a > LOOPER_CLEAR || s_qw - s_qr >= 8u) return;
    s_q[s_qw & 7u] = a; s_qw++;
}
/* Level: 0 = silent, 80 = as recorded, 100 = +3.9 dB */
void looper_set_level(unsigned pct) { const float p = (float)(pct > 100u ? 100u : pct) * 0.0125f; s_level = p * p; }
void looper_get(looper_status_t *s)
{
    __asm__ volatile("cpsid i");
    s->state = (uint8_t)s_o_st; s->flags = (uint8_t)s_o_fl; s->pos = s_o_pos; s->len = s_o_len;
    __asm__ volatile("cpsie i");
}

HOT static uint32_t pack(float l, float r)
{
    l *= 32768.0f; r *= 32768.0f;
    l = l > 32767.0f ? 32767.0f : l < -32768.0f ? -32768.0f : l; r = r > 32767.0f ? 32767.0f : r < -32768.0f ? -32768.0f : r;
    const int a = (int)(l + (l < 0.0f ? -0.5f : 0.5f)), b = (int)(r + (r < 0.0f ? -0.5f : 0.5f));
    return ((uint32_t)a & 0xFFFFu) | ((uint32_t)b << 16);
}
static inline __attribute__((always_inline)) float left(uint32_t v)  { return (float)(int16_t)(v & 0xFFFFu) * (1.0f / 32768.0f); }
static inline __attribute__((always_inline)) float right(uint32_t v) { return (float)(int16_t)(v >> 16) * (1.0f / 32768.0f); }

static inline __attribute__((always_inline)) float curve(float x) { return x * x * (3.0f - 2.0f * x); }   /* fade without corners */
static inline __attribute__((always_inline)) uint32_t version(uint32_t chunk)   /* 0/1: which version is heard */
{
    const uint32_t w = chunk >> 5, b = chunk & 31u;
    return ((s_cur[w] ^ (s_undone ? s_new[w] : 0u)) >> b) & 1u;
}
static inline __attribute__((always_inline)) volatile uint32_t *frame(uint32_t ver, uint32_t pos) { return s_mem + ver * LOOPER_MAX_FRAMES + pos; }

HOT static void dub_begin(void)                   /* the state that is heard now becomes the base; the last overdub is final */
{
    for (uint32_t i = 0; i < sizeof s_cur / sizeof s_cur[0]; i++) { if (s_undone) s_cur[i] ^= s_new[i]; s_new[i] = 0; }
    s_undone = 0; s_have = 1;
}
HOT static void dub_touch(uint32_t pos)           /* first visit of this overdub: copy the chunk into the other version */
{
    const uint32_t c = pos / CHUNK, w = c >> 5, m = 1u << (c & 31u);
    if (s_new[w] & m) return;
    const uint32_t v = (s_cur[w] & m) != 0u;
    volatile uint32_t *a = frame(v, c * CHUNK), *b = frame(v ^ 1u, c * CHUNK);
    for (uint32_t i = 0; i < CHUNK; i++) b[i] = a[i];
    s_cur[w] ^= m; s_new[w] |= m;
}
HOT static void close_rec(uint32_t st) { s_len = s_pos; s_pos = 0; s_tail = FADE; s_close = 0; s_st = st; s_play = 0.0f; }

HOT static void act(uint32_t a)
{
    if (a == LOOPER_MAIN) {
        if (s_st == LOOPER_EMPTY) {
            for (uint32_t i = 0; i < sizeof s_cur / sizeof s_cur[0]; i++) s_cur[i] = s_new[i] = 0;
            s_pos = s_len = s_tail = s_close = s_have = s_undone = 0; s_play = s_dub = 0.0f; s_st = LOOPER_REC;
        } else if (s_st == LOOPER_REC) s_close = 1;
        else if (s_st == LOOPER_PLAY) { if (s_dub == 0.0f) dub_begin(); s_st = LOOPER_DUB; }
        else if (s_st == LOOPER_DUB) s_st = LOOPER_PLAY;
        else if (s_st == LOOPER_STOP) s_pend = LOOPER_MAIN;
    } else if (a == LOOPER_HALT) {
        if (s_st == LOOPER_REC) s_close = 2;
        else if (s_st == LOOPER_PLAY || s_st == LOOPER_DUB) s_st = LOOPER_STOP;
    } else if (a == LOOPER_UNDO) {
        if (s_st == LOOPER_DUB) s_st = LOOPER_PLAY;
        if (s_have) s_pend = LOOPER_UNDO;
    } else s_pend = LOOPER_CLEAR;
}

HOT int looper_mix(float *l, float *r, const float *in_l, const float *in_r, int n, float rec, float gain)
{
    if (absent()) return 0;
    while (s_qr != s_qw && !s_pend && !s_tail) { act(s_q[s_qr & 7u]); s_qr++; }
    if (s_st == LOOPER_REC && s_close && s_pos >= MIN_LEN) close_rec(s_close == 1u ? LOOPER_PLAY : LOOPER_STOP);
    if (s_pend && s_play == 0.0f && s_dub == 0.0f) {                            /* silent now: carry it out */
        if (s_pend == LOOPER_UNDO) { s_undone ^= 1u; s_pend = 0; }
        else if (s_pend == LOOPER_MAIN) { s_pos = 0; s_st = LOOPER_PLAY; s_pend = 0; }
        else { s_st = LOOPER_EMPTY; s_pos = s_len = s_tail = s_close = s_have = s_undone = s_pend = 0; }
    }
    int touched = 0;
    if (s_st == LOOPER_REC) {
        volatile uint32_t *d = frame(0, s_pos);
        for (int i = 0; i < n; i++) d[i] = pack(in_l[i] * rec, in_r[i] * rec);
        s_pos += (uint32_t)n;
        if (s_pos >= LOOPER_MAX_FRAMES) close_rec(LOOPER_PLAY);
    } else if (s_len) {
        const float up = 1.0f / (float)FADE;
        const float pt = (s_st == LOOPER_PLAY || s_st == LOOPER_DUB) && !s_pend ? 1.0f : 0.0f, dt = s_st == LOOPER_DUB && !s_pend ? 1.0f : 0.0f;
        const int run = pt != 0.0f || s_play != 0.0f || s_dub != 0.0f;
        const float lt = s_level * gain, dl = (lt - s_lev) * (1.0f / 32.0f);
        float play = s_play, dub = s_dub, lev = s_lev;
        uint32_t tpos = FADE - s_tail, pos = s_pos;
        if (run) {
            touched = 1;
            int i = 0;
            while (i < n) {                       /* piece by piece up to the end of a chunk or of the loop */
                uint32_t m = CHUNK - (pos & (CHUNK - 1u));
                if (m > s_len - pos) m = s_len - pos;
                if (m > (uint32_t)(n - i)) m = (uint32_t)(n - i);
                const int wr = dt != 0.0f || dub != 0.0f;
                if (wr) dub_touch(pos);
                volatile uint32_t *p = frame(version(pos / CHUNK), pos);
                for (uint32_t j = 0; j < m; j++, i++) {
                    const uint32_t v = p[j];
                    const float a = left(v), b = right(v);
                    play = play < pt ? play + up : play > pt ? play - up : play;
                    lev += dl;
                    const float g = curve(play) * lev;
                    l[i] += a * g; r[i] += b * g;
                    if (wr) {
                        dub = dub < dt ? dub + up : dub > dt ? dub - up : dub;
                        const float k = curve(dub) * rec;
                        p[j] = pack(a + in_l[i] * k, b + in_r[i] * k);
                    }
                }
                pos += m; if (pos >= s_len) pos = 0;
            }
        } else lev = lt;
        if (s_tail) {                             /* seam: what rings on after the end fades out over the start of the loop */
            for (int i = 0; i < n && s_tail; i++, s_tail--, tpos++) {
                const float g = curve((float)tpos * up), k = (1.0f - g) * rec;
                volatile uint32_t *p = frame(version(tpos / CHUNK), tpos);
                const uint32_t o = *p;
                *p = pack(left(o) * g + in_l[i] * k, right(o) * g + in_r[i] * k);
            }
        }
        s_play = play; s_dub = dub; s_lev = lev; s_pos = pos;
        if (!run) s_pos = 0;
    }
    s_o_st = s_st; s_o_pos = s_pos; s_o_len = s_st == LOOPER_REC ? s_pos : s_len;
    s_o_fl = s_have ? (s_undone ? 2u : 1u) : 0u;
    return touched;
}
