/* PC test of the UART side of the DSP firmware (src/bridge.c): drums, effects and looper frames in both directions. */
#include "testutil.h"
#include <stdbool.h>
static uint32_t cyc; static uint8_t txb[65536]; static uint32_t ntx;
#include "bridge_host.c"
static uint32_t r_stat = (1u << 23) | (1u << 22), r_data, r_other, last;
void *mock_reg(uint32_t a)
{
    if (last == U5 + 0x1C) txb[ntx++ & 65535] = (uint8_t)r_data;
    last = a;
    if (a == U5 + 0x14) { r_stat = (1u << 23) | (1u << 22); return &r_stat; }
    if (a == U5 + 0x1C) return &r_data;
    if (a == DWT_CYCCNT) { r_other = cyc; return &r_other; }
    return &r_other;
}
/* stubs that write down what was called */
static struct { bool on; unsigned t, p[3]; } eff[5]; static int neff;
void effects_set(int b, bool on, unsigned t, unsigned p0, unsigned p1, unsigned p2) { eff[b].on = on; eff[b].t = t; eff[b].p[0] = p0; eff[b].p[1] = p1; eff[b].p[2] = p2; neff++; }
static unsigned hs_s; static int hs_t; void hiss_config(unsigned s, int t) { hs_s = s; hs_t = t; }
static unsigned tempo; void effects_tempo(unsigned b) { tempo = b; }
static float ped; void effects_pedal(float p) { ped = p; }
static unsigned la[16], nla, ll; static looper_status_t ls;
void looper_action(unsigned a) { la[nla++ & 15] = a; } void looper_set_level(unsigned v) { ll = v; } void looper_get(looper_status_t *s) { *s = ls; }
static unsigned dr[4]; void drums_set_on(unsigned v) { dr[0] = v; } void drums_set_pattern(unsigned v) { dr[1] = v; } void drums_set_tempo(unsigned v) { dr[2] = v; } void drums_set_level(unsigned v) { dr[3] = v; }
static chain_params_t cp; void chain_get_params(chain_params_t *p) { *p = cp; } void chain_set_params(const chain_params_t *p) { cp = *p; }
void chain_load_ir(int s, const float *h, int n) {} void chain_load_ir48(int s, const float *h, int n) {} void chain_clear_model(void) {} int chain_has_model(void) { return 0; } void chain_set_model(const float *w, float t) {}
void chain_get_meters(chain_meters_t *m) { memset(m, 0, sizeof *m); }
int profiles_init(void) { return -1; } int profiles_model_count(void) { return 0; } int profiles_ir_count(void) { return 0; } const float *profiles_model_weights(int i) { return 0; } float profiles_model_trim_db(int i) { return 0; } const float *profiles_ir_taps(int i, int *n) { return 0; }
void tuner_set(int on) {} int tuner_active(void) { return 0; } void tuner_pitch(unsigned *h, unsigned *c) { *h = *c = 0; }
int ota_frame_total(const uint8_t *f) { return 6; } int ota_handle(const uint8_t *f, int n, uint8_t *r) { return 0; } uint32_t ota_take_install(void) { return 0; } void qspi_install(uint32_t a, uint32_t b) {} void guard_long(void) {}
void rtt_printf(const char *f, ...) {} void rt_load(uint8_t *a, uint8_t *b, uint16_t *c, uint16_t *d) { *a = *b = 0; *c = *d = 0; }

static void fr(uint8_t b, uint8_t p, unsigned v) { const uint8_t f[5] = { b, p, (uint8_t)(v >> 14), (uint8_t)((v >> 7) & 127), (uint8_t)(v & 127) }; bridge_inject(f, 5); bridge_poll(); }
static void poll_ms(uint32_t ms) { for (uint32_t i = 0; i < ms; i++) { cyc += 600000; bridge_poll(); } (void)mock_reg(0); }
/* count 4-byte frames with first byte a; last one in out */
static int count(uint8_t a, uint8_t *out) { int n = 0; for (uint32_t i = 0; i + 3 < ntx; i += 4) if (txb[i] == a) { n++; if (out) memcpy(out, txb + i, 4); } return n; }

int main(void)
{
    uint8_t f[4]; int good;
    cyc = 300000000; bridge_init(); (void)mock_reg(0); ntx = 0;
    /* a GD32 with UI v0.24 replays F0 81 = 7, F9 81 = 1: nothing may switch on */
    fr(0xFB, 0x86, 0); fr(0xF0, 0x81, 7); fr(0xF9, 0x81, 1);
    ok(!eff[0].on && !eff[4].on, "old UI firmware: its start sequence switches no effect on");
    fr(0xFB, 0x90, 80); ok(hs_s == 80 && hs_t == 0, "hiss filter strength"); fr(0xFB, 0x91, 0); ok(hs_s == 80 && hs_t == -9, "its threshold"); fr(0xFB, 0x91, 18); fr(0xFB, 0x90, 0); ok(hs_s == 0 && hs_t == 9, "both from end to end");
    fr(0xFB, 0x8F, 65); ok(eff[0].on && eff[0].t == 6 && ll == 65, "looper level (only sent by v0.25+) opens the effects and takes over what was sent before");
    good = 1; static const uint8_t bl[5] = { 0xF0, 0xF1, 0xF7, 0xF8, 0xF9 };
    for (int b = 0; b < 5; b++) { fr(bl[b], 0x82, b == 3 ? 1000 : 11); fr(bl[b], 0x83, 22); fr(bl[b], 0x84, 33); fr(bl[b], 0x81, 2); good &= eff[b].on && eff[b].t == 1 && eff[b].p[0] == (b == 3 ? 1000u : 11u) && eff[b].p[1] == 22 && eff[b].p[2] == 33; fr(bl[b], 0x81, 0); good &= !eff[b].on && eff[b].t == 1; }
    ok(good, "F0 F1 F7 F8 F9: on, type, p0..p2 (1000 ms), off keeps the type");
    /* expression pedal: volume or gain, except while the foot wah or whammy is on */
    { fr(0xFB, 0x82, 100); fr(0xFB, 0x87, 0); fr(0xFB, 0x80, 4095); const float o = cp.out_db, g = cp.in_gain_db; fr(0xFB, 0x80, 0); good = cp.out_db < o - 39 && cp.in_gain_db == g; fr(0xFB, 0x87, 1); good &= cp.out_db == o && cp.in_gain_db < g - 39;
      for (int in = 0; in < 2; in++) { fr(0xFB, 0x87, (unsigned)in); fr(0xF0, 0x81, 3); good &= cp.out_db + cp.in_gain_db < o + g - 39; for (unsigned t = 4; t < 6; t++) { fr(0xF0, 0x81, t); good &= cp.out_db == o && cp.in_gain_db == g; fr(0xFB, 0x80, 1024); good &= fabsf(ped - 0.25f) < 0.001f && cp.out_db == o && cp.in_gain_db == g; fr(0xFB, 0x80, 0); } fr(0xF0, 0x81, 0); good &= cp.out_db + cp.in_gain_db < o + g - 39; }
      fr(0xFB, 0x87, 0); fr(0xFB, 0x80, 4095); ok(good && cp.out_db == o, "FB 80: volume or gain; with foot wah or whammy only the effect moves; off: volume again"); }
    fr(0xFB, 0x8B, 5); fr(0xFB, 0x8C, 137); fr(0xFB, 0x8D, 42); fr(0xFB, 0x8A, 1); ok(dr[0] == 1 && dr[1] == 5 && dr[2] == 137 && dr[3] == 42, "FB 8A..8D: drums");
    nla = 0; for (unsigned a = 1; a <= 4; a++) fr(0xFB, 0x8E, a); ok(nla == 4 && la[0] == 1 && la[1] == 2 && la[2] == 3 && la[3] == 4, "FB 8E: looper actions 1..4");
    /* reports */
    poll_ms(400); ntx = 0; poll_ms(1000); ok(count(0xE9, f) == 1 && f[1] == 0 && count(0xEA, 0) == 1, "looper not available: state repeated once a second (the GD32 can miss a frame while it asks for names)");
    ntx = 0; ls.state = 1; poll_ms(500); ok(count(0xE9, f) == 1 && f[1] == 1 && count(0xEA, 0) == 1, "empty: reported once");
    ntx = 0; ls.state = 2; for (int i = 0; i < 300; i++) { ls.pos = ls.len = (uint32_t)i * 480; poll_ms(10); } { const int a = count(0xE9, f), b = count(0xEA, 0); ok(a >= 29 && a <= 32 && f[1] == 2 && b >= 3 && b <= 5, "recording for 3 s: %d x E9, %d x EA", a, b); }
    ls.state = 3; ls.len = 3840000; ls.pos = 1920000; poll_ms(5); ntx = 0; poll_ms(1000); { const int a = count(0xE9, f); ok(a >= 9 && a <= 11 && f[2] == 64 && f[3] == 0, "playing: %d x E9 per second, half way = %u", a, f[2]); }
    ls.pos = 3839999; poll_ms(200); count(0xE9, f); ok(f[2] == 127, "end of the loop: pos %u", f[2]);
    ls.flags = 1; ntx = 0; poll_ms(3); ok(count(0xE9, f) == 1 && f[3] == 1 && count(0xEA, f) == 1 && ((f[1] << 7) | f[2]) == 800, "flags change: reported at once; length 80.0 s");
    /* upload frames: silence for 300 ms */
    { const uint8_t o[6] = { OTA_START, 0, 0, 0, 0, 0 }; bridge_inject(o, 6); bridge_poll(); (void)mock_reg(0); ntx = 0; ls.state = 5; poll_ms(290); const int a = count(0xE9, 0) + count(0xEA, 0) + count(0xE5, 0); poll_ms(30); ok(a == 0 && count(0xE9, f) >= 1 && f[1] == 5, "after an upload frame: nothing for 300 ms, then the change"); }
    /* GD32 restarted */
    poll_ms(50); nla = 0; dr[0] = 1; fr(0xF7, 0x81, 1); ntx = 0; fr(0xFB, 0x86, 0); poll_ms(3); ok(nla == 1 && la[0] == LOOPER_HALT && dr[0] == 0 && !eff[2].on && count(0xE9, f) == 1 && count(0xEA, 0) == 1, "FB 86: looper and drums stop, effects off, state reported");
    puts(fails ? "FAILED" : "bridge: all ok"); return fails != 0;
}
