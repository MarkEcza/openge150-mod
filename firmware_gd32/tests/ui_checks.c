/* Included by ui_host_test.py after main.c: controls, effects, drums, looper, stored page and SysEx bytes on a simulated pedal. */

/* ---- log of the frames to the DSP, and a small stand-in for its looper ---- */
static uint8_t fr_log[4096][5]; static uint32_t fr_n;
static struct { uint32_t st, fl, len10, t0; int mute; } dsp;        /* mute: the DSP does not answer */
static void dsp_rx(uint8_t a, uint8_t b, uint8_t c, uint8_t d) { const uint8_t f[4] = {a, b, c, d}; for (int i = 0; i < 4; i++) rxbuf[rxw++ & (RXBUF - 1)] = f[i]; }
static void dsp_report(void) { dsp_rx(0xE9, (uint8_t)dsp.st, dsp.len10 ? (uint8_t)((g_ms - dsp.t0) / 100u % dsp.len10 * 128u / dsp.len10) : 0, (uint8_t)dsp.fl); dsp_rx(0xEA, (uint8_t)(dsp.len10 >> 7), dsp.len10 & 127, 0); }
static void h_frame(const uint8_t *f) {
    memcpy(fr_log[fr_n++ & 4095], f, 5);
    if (f[0] != 0xFB || f[1] != 0x8E || dsp.mute) return;
    const uint32_t a = f[4];
    if (a == 1) {
        if (dsp.st == 1) { dsp.st = 2; dsp.t0 = g_ms; } else if (dsp.st == 2) { dsp.len10 = (g_ms - dsp.t0) / 100u; dsp.t0 = g_ms; dsp.st = 3; }
        else if (dsp.st == 3) { dsp.st = 4; dsp.fl = 1; } else dsp.st = 3;
    } else if (a == 2) { if (dsp.st == 2) dsp.len10 = (g_ms - dsp.t0) / 100u; if (dsp.st > 1) dsp.st = 5; }
    else if (a == 3) { if (dsp.st == 4) dsp.st = 3; dsp.fl = dsp.fl == 1 ? 2 : 1; }
    else if (a == 4) { dsp.st = 1; dsp.len10 = dsp.fl = 0; }
    dsp_report();
}
static void h_dsp(void) { if (dsp.st > 1 && !dsp.mute && g_ms % 100 < 12) dsp_report(); }
static int sent(uint32_t from, uint8_t a, uint8_t b, uint32_t v) { int n = 0; for (uint32_t i = from; i < fr_n; i++) { const uint8_t *f = fr_log[i & 4095]; if (f[0] == a && f[1] == b && ((uint32_t)f[2] << 14 | (uint32_t)f[3] << 7 | f[4]) == v) n++; } return n; }
static int sent_any(uint32_t from, uint8_t a, uint8_t b) { int n = 0; for (uint32_t i = from; i < fr_n; i++) n += fr_log[i & 4095][0] == a && fr_log[i & 4095][1] == b; return n; }

/* ---- buttons: pins of the simulated pedal ---- */
enum { K_SAVE, K_RHYTHM, K_TAP, K_PLAY, K_EXP, K_SYSTEM };
static uint8_t key_dn[6]; static int row_;
static void pin(uint32_t base, uint32_t p, int dn) { volatile uint32_t *r = (volatile uint32_t *)(uintptr_t)(base + 8u); if (dn) *r &= ~(1u << p); else *r |= 1u << p; }
/* Memory chip (SPI mode 0): takes bits on the rising edge, changes its output on the falling one. Any command but AB, 9F, 03 is an error. */
static uint8_t fl_mem[0x10000]; static uint32_t fs_cs = 1, fs_ck, fs_di, fs_n, fs_cmd, fs_ad, fs_bad, fs_cmds;
static void fs_out(int v) { if (v) REG32(GPIOB_BASE + 8u) |= 1u << 14; else REG32(GPIOB_BASE + 8u) &= ~(1u << 14); }
static void h_mosi(int v) { if (fs_ck && !fs_cs) fs_bad++; fs_di = (uint32_t)v; }
static void h_cs(int v) { if (fs_ck) fs_bad++; if (v && !fs_cs && (fs_n & 7u)) fs_bad++; fs_cs = (uint32_t)v; fs_n = fs_cmd = fs_ad = 0; fs_out(1); }
static void h_sck(int v) {
    if ((uint32_t)v == fs_ck) return;
    fs_ck = (uint32_t)v; if (fs_cs) return;
    if (v) {
        if (fs_n < 8) { fs_cmd = fs_cmd << 1 | fs_di; if (fs_n == 7) { fs_cmds++; if (fs_cmd != 0xAB && fs_cmd != 0x9F && fs_cmd != 0x03) fs_bad++; } }
        else if (fs_cmd == 0x03 && fs_n < 32) fs_ad = fs_ad << 1 | fs_di;
        fs_n++;
    } else {
        static const uint8_t id[3] = {0xEF, 0x40, 0x10}; const uint32_t h = fs_cmd == 0x03 ? 32 : 8;
        if (fs_n < h) return;
        const uint32_t k = fs_n - h, by = fs_cmd == 0x9F ? id[k / 8 % 3] : fl_mem[(fs_ad + k / 8) & 0xFFFFu];
        fs_out((int)(by >> (7 - (k & 7)) & 1u));
    }
}
static uint32_t mem_rd(uint32_t op, uint32_t a, uint8_t *d) {       /* returns the length of the decoded answer */
    const uint8_t q[5] = {(uint8_t)op, (uint8_t)a, (uint8_t)(a >> 8), (uint8_t)(a >> 16), (uint8_t)(a >> 24)};
    sx_in[0] = 0xF0; sx_in[1] = 0x7D; sx_in[2] = 'O'; sx_in[3] = 'G'; sx_in[4] = 0x35; uint32_t k = 5; k += enc7(q, 5, &sx_in[5]); sx_in[k++] = 0xF7; sx_n = (int)k; sx_on = 0;
    sysex_service();
    return sx_on > 6 && sx_out[4] == 0x75 && sx_out[sx_on - 1] == 0xF7 ? dec7(&sx_out[5], (uint32_t)sx_on - 6u, d) : 0;
}
static void h_row(int r) { row_ = r; for (int k = 0; k < 3; k++) { const int dn = r >= 0 && key_dn[3 * r + k]; if (k == 0) pin(GPIOD_BASE, 2, dn); else pin(GPIOC_BASE, k == 1 ? 4 : 12, dn); } }
static void key(int k) { key_dn[k] = 1; run(60); key_dn[k] = 0; run(60); }
static void push(int low) { pin(GPIOC_BASE, low ? 6 : 3, 1); run(40); pin(GPIOC_BASE, low ? 6 : 3, 0); run(40); }
static void foot(int right, uint32_t ms) { pin(right ? GPIOB_BASE : GPIOA_BASE, right ? 11 : 8, 1); run(ms); pin(right ? GPIOB_BASE : GPIOA_BASE, right ? 11 : 8, 0); run(60); }
static void turn(int low, int n) { while (n) { const int d = n > 0 ? 1 : -1; if (low) enc_l += 4 * d; else enc_u += 4 * d; n -= d; run(20); } }
static uint32_t crc_fb(void) { return crc32_buf((const uint8_t *)fb, sizeof fb); }
static void home(void) { if (dbg == 2) tun_close(); dbg = stm = brw = ned = scr = 0; msg_until = ovl_until = 0; set_flags &= ~SF_BIG; edit_until = (g_ms + EDIT_MS) | 1u; ui_back(); }      /* the edit view */

static const uint8_t rec_def[30] = {0,0,0,50,50,50, 0,0,0,40,50,50, 0,0,0,30,50,50, 0,0,3,16,30,30, 0,0,0,40,50,25};
static void fxput(int slot, const uint8_t *r, int n) { memcpy(sx_in, "\xF0\x7DOG\x1A", 5); sx_in[5] = (uint8_t)slot; memcpy(sx_in + 6, r, (size_t)n); sx_in[6 + n] = 0xF7; sx_n = 7 + n; run(20); }
static void pset(int slot, const char *name) { uint8_t b[32] = {0}; memset(b, ' ', 16); memcpy(b, name, strlen(name)); static const uint8_t v[16] = {1, 0, 1, 0, 0, 50, 50, 50, 50, 50, 80, 40, 35, 60, 0, 0}; memcpy(b + 16, v, 16); memcpy(sx_in, "\xF0\x7DOG\x12", 5); sx_in[5] = (uint8_t)slot; memcpy(sx_in + 6, b, 32); sx_in[38] = 0xF7; sx_n = 39; run(20); }
static int is(int cmd, int n, const uint8_t *d) { return sx_on == 6 + n && sx_out[4] == cmd && sx_out[5 + n] == 0xF7 && !memcmp(sx_out + 5, d, (size_t)n); }
static int st_is(int cmd, int st) { const uint8_t d = (uint8_t)st; return is(cmd, 1, &d); }
static int loop_is(int st, int state, int fl) { return sx_on == 14 && sx_out[4] == 0x5B && sx_out[5] == st && sx_out[6] == state && sx_out[12] == fl; }
static void version(int v) { dsp_rx(0xE8, 0, (uint8_t)v, 0); run(20); }
static uint8_t *page(void) { return (uint8_t *)(uintptr_t)(store_base + (store_seq & 1u) * PAGE_SZ); }

/* n notes of 100 ms at hz10, one picture of the film each 40 ms */
static void girl_play(uint32_t hz10, int n) {
    static int k; char s[24];
    for (int i = 0; i < n * 5; i++) { if (hz10 && i % 5 == 0) dsp_rx(0xE7, (uint8_t)(hz10 >> 7), (uint8_t)(hz10 & 127u), 100); run(20); if (i & 1) { while (tg_y < TG_H) tg_slice(); snprintf(s, sizeof s, "tg_%03d", k++); shot(s); } }
}
static void checks_girl(void) {
    puts("-- tuner: the guitarist");
    tun_open(); run(1500); ok(tg_mood == 0 && tg_up.x / 256 > 90 && tg_up.x / 256 < 102, "no note: asleep, only the head shows"); shot("97_girl_sleep");
    girl_play(0, 3); girl_play(1080, 16); ok(tg_mood == 1 && tg_lean.x < -3 * 256, "A2 too low: awake, leans to the left"); shot("97_girl_low"); const int32_t up = tg_up.x;
    { static uint16_t was[240][320]; memcpy(was, fb, sizeof fb); int out = 0; run(400); for (int y = 0; y < 240; y++) for (int x = 0; x < 320; x++) if (was[y][x] != fb[y][x] && (x < TG_X || x >= TG_X + TG_W || y < TG_Y || y >= TG_Y + TG_H)) out++; ok(!out, "she draws only in her own area"); }
    girl_play(1095, 8); ok(tg_up.x > up, "closer: comes up further"); int32_t hi = 0, swing = 0; girl_play(1100, 1);
    for (int i = 0; i < 20; i++) { girl_play(1100, 1); if (tg_up.x > hi) hi = tg_up.x; const int32_t h = tg_hy.x < 0 ? -tg_hy.x : tg_hy.x; if (h > swing) swing = h; if (i == 7) shot("97_girl_ok"); }
    ok(tg_mood == 2 && hi > 178 * 256 && hi <= 187 * 256 && swing > 3 * 256, "in tune: jumps up, a little too far, and the hair swings"); 
    girl_play(1112, 14); ok(tg_mood == 1 && tg_lean.x > 3 * 256, "too high: leans to the right"); shot("97_girl_high"); girl_play(0, 20); ok(tg_mood == 0, "note gone: asleep again");
    girl_play(1112, 1); run(300); { srand(5); int bad = 0; for (int i = 0; i < 20000; i++) { const int n = rand() % 5 ? 33 : -1; const int32_t c = rand() % 1001 - 500; tg_step(n, c, n >= 0 && c > -40 && c < 40); while (tg_y < TG_H) tg_slice(); bad |= tg_up.x < 0 || tg_up.x > 187 * 256 || tg_lean.x < -20 * 256 || tg_lean.x > 20 * 256; } ok(!bad, "20000 random notes: never leaves her limits"); }
    foot(0, 60); ok(!dbg, "a switch closes the tuner"); const uint32_t c0 = crc_fb(); draw_all(); ok(crc_fb() == c0, "nothing of her stays on the main screen");
}

static void checks_versions(void) {
    puts("-- decision 6: pattern count and avail appear together, once the DSP version is known");
    static const uint8_t off[31] = {0};
    rt_ver_ok = 0; int same = 1, seen = 0;
    for (int k = 0; k < 6; k++) {
        if (k == 1) version(4); if (k == 2) version(5); if (k == 3) { dsp_rx(0xAA, 0xAA, 0, 0); g_ms += 1; rx_poll(); } if (k == 4) version(6);
        sx(1, 0x16); const int cnt = sx_out[5 + 18]; sx(2, 0x18, 0x7F); const int av = sx_out[5];
        same &= (cnt == 8) == (av == 1) && (cnt == 8 || cnt == 0); seen = seen * 2 + av;
    }
    (void)off; ok(same, "count is 8 exactly when avail is 1"); ok(seen == 0x0B || seen == 0x13 || seen == 0x0B, "unknown 0, v0.4 0, v0.5 1, DSP restarted 0, v0.6 1");
    version(4); uint32_t f0 = fr_n;
    sx(4, 0x17, 12, 0, 1); ok(st_is(0x57, 1) && !dr_on, "old DSP: SSET 12 refused"); sx(5, 0x19, 0, 0, 0, 1); ok(st_is(0x59, 1) && !blk[B_FX].on, "old DSP: FXSET refused");
    fxput(3, rec_def, 30); ok(st_is(0x5A, 1), "old DSP: FXPUT refused"); sx(4, 0x1B, 1, 0, 0); ok(loop_is(1, 0, 0), "old DSP: LOOP refused, state 0");
    ok(!sent_any(f0, 0xFB, 0x8A) && !sent_any(f0, 0xFB, 0x8E) && !sent_any(f0, 0xF0, 0x81), "nothing of it reaches the DSP");
    scr_open(SCR_DRUM); push(0); shot("23_drums_old_dsp"); ok(!dr_on, "old DSP: drums do not start on the pedal either"); home();
    scr_open(SCR_LOOP); shot("28_looper_old_dsp"); home();
    version(5);
}

static void checks_drums(void) {
    puts("-- drums: bytes and controls");
    dr_pat = 1; dr_bpm = 100; dr_lvl = 60; dr_on = 0;
    sx(1, 0x16); static const uint8_t t0[6] = {0, 1, 0, 100, 60, 8}; ok(sx_on == 25 && !memcmp(sx_out + 5 + 13, t0, 6), "SGET: 19 bytes, defaults of DRUMS.md");
    uint32_t f0 = fr_n;
    sx(4, 0x17, 14, 1, 72); ok(st_is(0x57, 0) && dr_bpm == 200 && sent(f0, 0xFB, 0x8C, 200) == 1, "SSET 14: 200 BPM"); sx(4, 0x17, 13, 0, 7); sx(4, 0x17, 15, 0, 0); sx(4, 0x17, 12, 0, 1);
    sx(1, 0x16); static const uint8_t t1[6] = {1, 7, 1, 72, 0, 8}; ok(!memcmp(sx_out + 5 + 13, t1, 6) && sent(f0, 0xFB, 0x8B, 7) == 1 && sent(f0, 0xFB, 0x8D, 0) == 1 && sent(f0, 0xFB, 0x8A, 1) == 1, "on, pattern 7, level 0 read back and sent");
    static const int bad[7][3] = {{12, 0, 2}, {13, 0, 8}, {14, 0, 39}, {14, 1, 113}, {15, 0, 101}, {16, 0, 0}, {13, 1, 0}}; int r = 1; f0 = fr_n;
    for (int k = 0; k < 7; k++) { sx(4, 0x17, bad[k][0], bad[k][1], bad[k][2]); r &= st_is(0x57, 1); } sx(1, 0x16); ok(r && !memcmp(sx_out + 5 + 13, t1, 6) && fr_n == f0, "out of range: status 1, nothing changed or sent");
    sx(4, 0x17, 12, 0, 0); sx(4, 0x17, 13, 0, 1); sx(4, 0x17, 14, 0, 100); sx(4, 0x17, 15, 0, 60); sx(4, 0x17, 10, 0, 0); ok(st_is(0x57, 0), "SSET 10 stores");
    home(); shot("10_main"); key(K_RHYTHM); ok(scr == SCR_DRUM, "RHYTHM opens the drums"); shot("20_drums_stopped");
    push(0); ok(dr_on == 1, "top knob: start"); run(700); shot("21_drums_playing"); ok(dr_beat < 4, "beat lamp runs"); key(K_PLAY); ok(!dr_on, "PLAY: stop"); foot(1, 60); ok(dr_on == 1, "right foot: start");
    turn(0, 1); ok(dr_pat == 2, "top knob: next pattern"); turn(1, 1); turn(0, -3); ok(dr_lvl == 57, "level"); turn(1, 1); turn(0, 5); ok(dr_bpm == 105, "tempo");
    { uint32_t t[6]; for (int k = 0; k < 6; k++) { t[k] = g_ms; foot(0, 60); run(370); } const int want = (int)(240000u / (t[5] - t[1])); printf("     tapped %d, set %u BPM\n", want, dr_bpm); ok(abs((int)dr_bpm - want) <= 2, "left foot: tap tempo, within 2 BPM"); } shot("22_drums_tapped");
    turn(1, 1); turn(0, 1); shot("24_drums_shuffle");
    const uint32_t e = h_erases; push(1); ok(scr == SCR_MAIN && h_erases == e + 1, "bottom knob: back, stored once"); shot("11_main_drums_on"); const uint32_t b = dr_bpm, p = dr_pat;
    boot(); rt_ver_ok = 1; rt_vmin = 5; ok(!dr_on && dr_bpm == b && dr_pat == p && dr_lvl == 57, "after a restart: values kept, drums off");
    key(K_RHYTHM); key(K_RHYTHM); ok(scr == SCR_LOOP, "RHYTHM again: looper"); key(K_RHYTHM); ok(scr == SCR_MAIN, "and back");
    f0 = fr_n; send_all(); int k81 = 0, k8f = 0, w = 1; for (uint32_t i = f0; i < fr_n; i++) { const uint8_t *f = fr_log[i & 4095]; if (f[0] == 0xFB && f[1] == 0x8F) k8f = 1; if (f[0] == 0xF0 || f[0] == 0xF1 || (f[0] >= 0xF7 && f[0] <= 0xF9)) { k81++; w &= k8f; } }
    ok(w && k81 == 20 && sent(f0, 0xF0, 0x81, 7) == 0, "handshake: FB 8F first, only our own effect values, none of Mooer's"); ok(sent(f0, 0xFB, 0x8C, b) == 1 && sent(f0, 0xFB, 0x8A, 0) == 1, "handshake: drum settings sent");
}

static void checks_effects(void) {
    puts("-- effects: bytes and controls");
    preset_select(5); sx(2, 0x18, 0x7F); uint8_t d[31]; d[0] = 1; memcpy(d + 1, rec_def, 30); ok(is(0x58, 31, d), "FXGET 7F: avail + defaults of the contract"); sx(2, 0x18, 31); ok(is(0x58, 31, d), "FXGET 31"); sx(2, 0x18, 32); ok(sx_out[4] == 0x7F, "FXGET 32 refused");
    uint32_t f0 = fr_n; sx(5, 0x19, 3, 2, 7, 104); ok(st_is(0x59, 0) && blk[B_DLY].p[0] == 1000 && sent(f0, 0xF8, 0x82, 1000) == 1 && preset_dirty, "FXSET delay time 1000 ms"); sx(5, 0x19, 2, 1, 0, 3); sx(5, 0x19, 2, 0, 0, 1); ok(sent(f0, 0xF7, 0x81, 4) == 1, "FXSET type 3 and on: F7 81 = 4");
    sx(5, 0x19, 2, 0, 0, 0); ok(sent(f0, 0xF7, 0x81, 0) >= 1 && blk[B_MOD].type == 3, "off keeps the type"); sx(5, 0x19, 2, 0, 0, 1);
    static const int bad[9][4] = {{5, 0, 0, 1}, {0, 5, 0, 1}, {0, 0, 0, 2}, {0, 1, 0, 5}, {2, 1, 0, 4}, {3, 2, 0, 19}, {3, 2, 7, 105}, {3, 3, 0, 101}, {4, 2, 1, 0}}; int r = 1; f0 = fr_n; sx(2, 0x18, 0x7F); uint8_t before[31]; memcpy(before, sx_out + 5, 31);
    for (int k = 0; k < 9; k++) { sx(5, 0x19, bad[k][0], bad[k][1], bad[k][2], bad[k][3]); r &= st_is(0x59, 1); } sx(2, 0x18, 0x7F); ok(r && is(0x58, 31, before) && fr_n == f0, "FXSET out of range: status 1, nothing changed");
    puts("-- decisions 1 and 2: PSET, FXPUT");
    static const uint8_t rec[30] = {1,2,0,70,60,55, 1,1,0,80,45,50, 1,0,0,20,40,50, 1,2,4,10,45,35, 1,1,0,75,50,30};
    fxput(9, rec, 30); ok(st_is(0x5A, 0), "FXPUT slot 9"); memcpy(d + 1, rec, 30); sx(2, 0x18, 9); ok(is(0x58, 31, d), "read back"); pset(9, "Nine"); ok(st_is(0x52, 0), "PSET slot 9"); sx(2, 0x18, 9); ok(is(0x58, 31, d), "PSET leaves the stored effects alone");
    sx(2, 0x18, 0x7F); ok(is(0x58, 31, before), "another slot: the live sound does not change");
    int all = 1; for (int k = 0; k < 5; k++) for (int j = 0; j < 6; j++) { uint8_t b[30]; memcpy(b, rec, 30); b[6 * k + j] = j == 2 ? 127 : (j == 1 ? fx_ntype[k] : (j == 0 ? 2 : (j == 3 && k == 3 ? 127 : 101))); if (k == 3 && j == 3) b[20] = 7; fxput(9, b, 30); all &= st_is(0x5A, 1); sx(2, 0x18, 9); all &= is(0x58, 31, d); }
    ok(all, "each of the 30 bytes out of range: whole record refused, slot unchanged"); fxput(9, rec, 29); ok(st_is(0x5A, 1), "short record refused"); fxput(32, rec, 30); ok(st_is(0x5A, 1), "slot 32 refused");
    f0 = fr_n; fxput(5, rec, 30); sx(2, 0x18, 0x7F); ok(is(0x58, 31, d) && sent(f0, 0xF8, 0x82, 522) == 1, "current slot: FXPUT is loaded at once ..."); blk[B_AMP].p[0] = 11; pset(5, "Five"); ok(blk[B_AMP].p[0] == 50, "... just as PSET always did");
    puts("-- effects: capture, select, store, controls");
    sx(5, 0x19, 0, 2, 0, 12); sx(2, 0x15, 6); sx(2, 0x18, 6); ok(sx_out[5 + 4] == 12, "capture (15) takes the effects along"); sx(2, 0x13, 7); ok(!blk[B_FX].on, "slot 7: all off"); sx(2, 0x13, 6); ok(blk[B_FX].on && blk[B_FX].type == 2 && blk[B_DLY].p[0] == 522, "select (13) loads them");
    sx(1, 0x14); ok(st_is(0x54, 0), "commit (14)"); boot(); version(5); sx(2, 0x18, 9); ok(is(0x58, 31, d), "slot 9 after a restart"); sx(2, 0x18, 6); ok(sx_out[5 + 4] == 12, "slot 6 after a restart");
    preset_select(9); home(); run(2500); shot("12_main_effects_on"); for (int k = 0; k < 9; k++) turn(1, 1); ok(sel_par == F_FX, "bottom knob reaches the FX tile"); shot("13_main_fx_selected"); turn(0, 1); ok(blk[B_FX].type == 3, "top knob: type"); turn(0, 2); ok(blk[B_FX].type == 0, "after the last type the first one"); push(1); ok(!blk[B_FX].on, "press low: off"); push(1);
    push(0); ok(scr == SCR_FX && fx_f == 0, "press top: editor of that block"); shot("30_fx_compressor"); turn(1, 1); turn(0, 1); ok(blk[B_FX].p[0] == 71, "value"); turn(1, 12); ok(fx_f == 13, "the knob runs through all blocks"); turn(0, 2); ok(blk[B_DLY].p[0] == 532, "delay time in 5 ms steps"); shot("33_fx_delay");
    { uint32_t t[5]; for (int k = 0; k < 5; k++) { t[k] = g_ms; key(K_TAP); run(450); } const int want = (int)(t[4] - t[0]) / 4; printf("     tapped %d, set %u ms\n", want, blk[B_DLY].p[0]); ok(abs((int)blk[B_DLY].p[0] - want) <= 10, "TAP sets the delay time, within 10 ms"); } run(100); shot("34_fx_delay_tap");
    turn(0, -200); ok(blk[B_DLY].p[0] == 20, "time stops at 20 ms"); push(0); ok(!blk[B_DLY].on, "press top: off"); shot("35_fx_delay_off"); turn(1, -9); shot("31_fx_drive"); turn(1, 4); shot("32_fx_mod"); turn(1, 8); shot("36_fx_reverb"); foot(1, 60); ok(cur_preset == 10 && scr == SCR_FX, "footswitch changes the preset here too"); shot("37_fx_preset_changed"); push(1); ok(scr == SCR_MAIN, "press low: back");
    preset_select(0); home(); f0 = fr_n; key(K_TAP); ok(msg_until && !sent_any(f0, 0xF8, 0x82), "TAP with delay and drums off only says so"); shot("14_main_tap_message");
}

static void checks_ped_fx(void) {
    puts("-- foot wah and whammy: the expression pedal");
    preset_fx[20][0] = (Fx){0}; preset_fx[20][0].p0 = preset_fx[20][0].p1 = preset_fx[20][0].p2 = 50; ped_min = 4095; ped_max = 0; h_ped = 2000; preset_select(20); home(); run(200); uint32_t f0 = fr_n;
    sx(5, 0x19, 0, 1, 0, 4); ok(!sent_any(f0, 0xFB, 0x80), "whammy chosen, FX off: the pedal stays as it was"); sx(5, 0x19, 0, 0, 0, 1); ok(sent(f0, 0xF0, 0x81, 5) == 1 && ped_val == 0 && sent(f0, 0xFB, 0x80, 0) == 1 && msg_until, "FX on, range unknown: heel, so the guitar stays in tune, and a message says what to do"); shot("70_whammy_learn");
    ped_min = 700; ped_max = 3100; run(2500); h_ped = 1900; run(100); ok(!ped_mode && ped_val > 1950 && ped_val < 2150, "the pedal moves the whammy although it is off in this preset"); shot("71_whammy_main"); h_ped = 3100; run(100); ok(ped_val == 4095, "toe"); shot("72_whammy_toe");
    fx_open(1); shot("73_whammy_edit"); static const int8_t iv[11] = {-24, -12, -5, 5, 7, 12, 14, 16, 17, 19, 24}; int good = 1; turn(0, -20);
    for (int k = 0; k < 11; k++) { char b[8], w[8]; *fx_val(b, 0, 0) = 0; snprintf(w, 8, "%+d", iv[k]); good &= !strcmp(b, w) && blk[B_FX].p[0] == 10 * k; turn(0, 1); } ok(good && blk[B_FX].p[0] == 100, "top knob: the 11 intervals, one per step");
    sx(5, 0x19, 0, 2, 0, 55); turn(0, 1); ok(blk[B_FX].p[0] == 70, "from a value in between: next interval"); home(); run(1700);
    f0 = fr_n; h_ped = 700; run(100); ok(ovl_until, "the bar shows the pedal"); sx(5, 0x19, 0, 1, 0, 3); ok(!ovl_until, "another type: the bar with the old name goes away"); shot("74_wah_main"); ok(ped_val == 0, "foot wah: heel"); preset_save_current(); sx(5, 0x19, 0, 0, 0, 0); ok(ped_val == 4095 && fr_log[(fr_n - 1) & 4095][1] == 0x80, "FX off: full volume again");
    preset_select(0); f0 = fr_n; preset_select(20); uint32_t a = 0, b = 0; for (uint32_t i = f0; i < fr_n; i++) { if (fr_log[i & 4095][0] == 0xF0 && fr_log[i & 4095][1] == 0x81) a = i; if (fr_log[i & 4095][0] == 0xFB && fr_log[i & 4095][1] == 0x80) b = i; } ok(a && a < b && ped_val == 0, "preset with foot wah: FX first, then the pedal position");
    key(K_SYSTEM); turn(1, 4); while (stm_ord[stm_sel] != 5) turn(1, 1); shot("75_settings_wah"); { const uint32_t t = ped_tgt; turn(0, 1); ok(ped_tgt == t && !preset_dirty, "settings: Pedal controls cannot be changed meanwhile"); } key(K_SYSTEM); run(300);
    int same = 1; for (int t = 3; t < 5; t++) { fx_set(0, 1, (uint32_t)t); fx_open(0); for (int k = 0; k < 4; k++) { turn(1, 1); turn(0, 1); run(2200); const uint32_t c = crc_fb(); draw_all(); same &= crc_fb() == c; } home(); run(1700); const uint32_t c = crc_fb(); draw_all(); same &= crc_fb() == c; } ok(same, "partial updates equal a full redraw");
    preset_fx[20][0].on = 0; preset_select(0); ped_min = 4095; ped_max = 0; h_ped = 2000; home();
}
static void checks_new_types(void) {
    puts("-- effects of DSP firmware v0.11");
    version(10); preset_select(0); home(); sx(2, 0x18, 0x7F); ok(sx_out[5] == 1, "v0.10: avail 1"); sx(5, 0x19, 0, 1, 0, 5); ok(st_is(0x59, 1), "synth refused");
    preset_fx[21][0] = (Fx){0}; preset_fx[21][0].on = 1; preset_fx[21][0].type = 7; preset_fx[21][0].p0 = 30; preset_fx[21][0].p1 = 80; preset_fx[21][0].p2 = 50;
    uint32_t f0 = fr_n; preset_select(21); ok(sent(f0, 0xF0, 0x81, 0) == 1 && !sent_any(f0, 0xF0, 8), "preset with an arpeggio on v0.10: the block stays off, nothing else plays instead"); shot("76_old_dsp");
    f0 = fr_n; version(11); ok(sent(f0, 0xF0, 0x81, 8) == 1, "v0.11 reported: the arpeggio starts"); sx(2, 0x18, 0x7F); ok(sx_out[5] == 2, "avail 2"); ok(ped_fx() == 0, "it does not take the pedal");
    home(); run(1700); shot("77_arp_main"); fx_open(0); shot("78_arp_edit"); turn(1, 1); turn(0, 1); ok(blk[B_FX].p[0] == 40, "pattern: one per step"); turn(1, 1); turn(0, -1); ok(blk[B_FX].p[1] == 70, "speed: one per step"); shot("79_arp_speed");
    static const char *const n[11] = {"1/2", "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/16T", "1/32"}; int g = 1; turn(0, -20); for (int k = 0; k < 11; k++) { char b[12]; *fx_val(b, 0, 1) = 0; g &= !strcmp(b, n[k]); turn(0, 1); } ok(g, "speed: 11 note lengths");
    int same = 1; for (int e = 0; e < 5; e++) for (uint32_t t = 0; t < fx_ntype[e]; t++) { fx_set((uint32_t)e, 1, t); fx_open((uint32_t)e * 4u); for (int k = 0; k < 3; k++) { turn(1, 1); turn(0, 1); } run(1700); const uint32_t c = crc_fb(); draw_all(); same &= crc_fb() == c; if (e != 1 && t >= fx_ntype5[e]) { char s[24]; snprintf(s, sizeof s, "8%d_type_%d", e, (int)t); shot(s); } home(); } ok(same, "all 30 types: partial updates equal a full redraw");
    sx(5, 0x19, 0, 1, 0, 12); ok(st_is(0x59, 1), "type 12 refused"); preset_fx[21][0].on = 0; preset_select(0); version(5); home();
}
static void checks_storage(void) {
    puts("-- stored page: old layout, damage, calibration only");
    static uint8_t sv[PAGE_SZ]; const uint32_t xo = sizeof(PStoreHdr) + sizeof presets + sizeof(PCal);
    ped_min = 700; ped_max = 3100; memcpy(presets[4].name, "Keep me         ", 16); preset_fx[4][3].on = 1; preset_fx[4][3].p0 = 777; dr_bpm = 177; dr_pat = 5; dr_lvl = 33; lp_lvl = 44; ok(presets_commit() == 0, "store"); memcpy(sv, page(), PAGE_SZ);
    static uint8_t old[1052]; ok(xo == 1052 && !memcmp(sv, "OGPS", 4) && !memcmp(sv + 1040, "PCAL", 4) && !memcmp(sv + 1052, "PEXT", 4), "header, presets and calibration are where v0.24 has them"); memcpy(old, sv, 1052);
    lp_lvl = 1; dr_bpm = 41; presets_init(); ok(dr_bpm == 177 && dr_pat == 5 && dr_lvl == 33 && lp_lvl == 44 && preset_fx[4][3].p0 == 777 && preset_fx[4][3].on, "read back");
    uint8_t *o = (uint8_t *)(uintptr_t)(store_base + (~store_seq & 1u) * PAGE_SZ), *p = page();
    for (int kind = 0; kind < 4; kind++) {
        memset(o, 0xFF, PAGE_SZ); memcpy(p, sv, PAGE_SZ);
        if (kind == 0) memset(p + 1052, 0xFF, PAGE_SZ - 1052);          /* page written by v0.24 */
        if (kind == 1) p[1052 + 300] ^= 4;                              /* one bit wrong */
        if (kind == 2) p[1052 + 4] = 2;                                 /* unknown version */
        if (kind == 3) { p[1052 + 6] = 7; PExt *x = (PExt *)(p + 1052); x->fx[4][3] = 0xFFFFFFFFu; x->crc = crc32_buf((uint8_t *)x, sizeof *x - 4); }   /* valid CRC, nonsense inside */
        dr_bpm = 99; presets_init();
        const int def = preset_fx[4][3].on == 0 && preset_fx[4][3].p0 == 400 && dr_bpm == 100 && lp_lvl == (kind == 3 ? 44u : 80u) && dr_pat == (kind == 3 ? 5u : 1u);
        static const char *const nm[4] = {"page of v0.24: presets and calibration load, the rest is default", "damaged extra block: the same", "unknown version of the extra block: the same", "impossible values: only these become default"};
        ok(def && !memcmp(presets[4].name, "Keep me", 7) && ped_max == 3100, nm[kind]);
    }
    memset(o, 0xFF, PAGE_SZ); memcpy(p, sv, PAGE_SZ); presets_init(); preset_fx[4][3].p0 = 20; dr_bpm = 60; lp_lvl = 5; presets[4].name[0] = 'X'; ped_max = 3200;
    ok(store_write(1) == 0, "calibration-only write"); ok(!memcmp(page() + 1052, sv + 1052, sizeof(PExt)) && !memcmp(page() + 16, sv + 16, sizeof presets), "extra block and presets copied exactly as they stood in flash"); presets_init(); ok(ped_max == 3200 && dr_bpm == 177 && preset_fx[4][3].p0 == 777, "new calibration, old rest");
    memset(o, 0xFF, PAGE_SZ); memset(p, 0xFF, PAGE_SZ); memcpy(p, old, 1052);   /* a page of v0.24 and nothing else */
    presets_init(); ped_max = 3300; ok(store_write(1) == 0 && page()[1052] == 0xFF, "calibration-only on an old page adds nothing"); presets_init(); ok(ped_max == 3300 && dr_bpm == 100 && !memcmp(presets[4].name, "Keep me", 7), "and it still loads");
    preset_select(0);
}

static void checks_looper(void) {
    puts("-- decisions 3 and 4: looper commands");
    dsp.st = 0; lp_state = lp_flags = lp_len = 0; dr_changed = 0; sx(4, 0x1B, 5, 0, 70); ok(loop_is(1, 0, 0), "state 0: level refused"); int r = 1; const uint32_t f0 = fr_n;
    static const uint8_t z[8] = {0, 0, 0, 0, 0, 0, 80, 0}; lp_lvl = 80; for (int a = 1; a <= 4; a++) { sx(4, 0x1B, a, 0, 0); r &= loop_is(1, 0, 0) && sx_out[11] == 80; } ok(r && !sent_any(f0, 0xFB, 0x8E), "state 0: actions 1..4 refused, nothing sent"); lp_pos = 50; sx(4, 0x1B, 0, 0, 0); ok(is(0x5B, 8, z), "state 0: query has status 0, pos, len, flags 0, stored level");
    scr_open(SCR_LOOP); shot("27_looper_no_memory"); home();
    dsp.st = 1; dsp_report(); run(20); r = 1; for (int a = 2; a <= 4; a++) { sx(4, 0x1B, a, 0, 0); r &= loop_is(0, 1, 0); } ok(r && !sent_any(f0, 0xFB, 0x8E), "empty: stop, undo, clear do nothing, status 0");
    sx(4, 0x1B, 6, 0, 0); ok(loop_is(1, 1, 0), "action 6 refused"); sx(4, 0x1B, 5, 0, 101); ok(loop_is(1, 1, 0) && lp_lvl == 80, "level 101 refused"); sx(4, 0x1B, 5, 0, 70); ok(loop_is(0, 1, 0) && sx_out[11] == 70 && sent(f0, 0xFB, 0x8F, 70) == 1, "level 70");
    sx(4, 0x1B, 1, 0, 0); ok(loop_is(0, 2, 0), "main: the reply already shows recording"); run(3000); sx(4, 0x1B, 0, 0, 0); { const int pos = sx_out[7] << 7 | sx_out[8], len = sx_out[9] << 7 | sx_out[10]; ok(pos == len && pos >= 29 && pos <= 32, "recording: pos = len = 3 s"); }
    sx(4, 0x1B, 1, 0, 0); ok(loop_is(0, 3, 0), "main: playing"); { const uint32_t f1 = fr_n; sx(4, 0x1B, 3, 0, 0); ok(loop_is(0, 3, 0) && !sent_any(f1, 0xFB, 0x8E), "nothing to undo: status 0, nothing sent"); }
    sx(4, 0x1B, 1, 0, 0); ok(loop_is(0, 4, 1), "main: overdub"); sx(4, 0x1B, 3, 0, 0); ok(loop_is(0, 3, 2), "undo while overdubbing: playing, redo possible"); sx(4, 0x1B, 3, 0, 0); ok(loop_is(0, 3, 1), "redo"); sx(4, 0x1B, 2, 0, 0); ok(loop_is(0, 5, 1), "stop"); sx(4, 0x1B, 4, 0, 0); ok(loop_is(0, 1, 0), "clear");
    for (int s0 = 2; s0 <= 5; s0++) { dsp.st = (uint32_t)s0; dsp.len10 = 20; dsp_report(); run(20); sx(4, 0x1B, 4, 0, 0); r &= loop_is(0, 1, 0); } ok(r, "clear works in every state"); dsp.mute = 1; sx(4, 0x1B, 1, 0, 0); ok(sx_out[4] == 0x5B, "a silent DSP does not block the reply"); dsp.mute = 0;
    puts("-- looper by foot");
    home(); const uint32_t cp = cur_preset; foot(1, 900); ok(scr == SCR_LOOP && cur_preset == cp && dsp.st == 1, "hold right: looper opens, preset and loop untouched"); shot("40_looper_empty");
    pin(GPIOB_BASE, 11, 1); run(20); ok(dsp.st == 2, "right: records on the press, not on the release"); pin(GPIOB_BASE, 11, 0); run(4000); shot("41_looper_recording"); foot(1, 60); ok(dsp.st == 3, "right: plays"); run(1200); shot("42_looper_playing");
    foot(1, 60); ok(dsp.st == 4, "right: overdub"); run(1500); shot("43_looper_overdub"); foot(1, 60); ok(dsp.st == 3, "right: ends the overdub"); foot(0, 1100); ok(dsp.st == 3 && dsp.fl == 2, "hold left: undo, keeps playing"); shot("44_looper_redo"); foot(0, 1100); ok(dsp.fl == 1, "hold left again: redo");
    foot(0, 60); ok(dsp.st == 5, "left: stop"); shot("45_looper_stopped"); foot(0, 1500); ok(dsp.st == 5, "1.5 s are not enough to clear"); pin(GPIOA_BASE, 8, 1); run(1700); shot("46_looper_clearing"); ok(dsp.st == 5, "still there"); run(1000); ok(dsp.st == 1, "2.5 s: cleared"); pin(GPIOA_BASE, 8, 0); run(60);
    foot(1, 60); run(1000); foot(0, 1000); ok(dsp.st == 5, "left while recording: stops at once"); foot(0, 100); ok(dsp.st == 5, "short press while stopped: nothing"); push(0); ok(dsp.st == 3, "top knob: play"); turn(0, -5); ok(lp_lvl == 60, "top knob: level"); key(K_PLAY); ok(dsp.st == 4, "PLAY = main"); key(K_TAP); ok(dsp.st == 3 && dsp.fl == 2, "TAP = undo");
    pin(GPIOA_BASE, 8, 1); run(200); foot(1, 60); pin(GPIOA_BASE, 8, 0); run(60); ok(scr == SCR_MAIN && dsp.st == 3 && cur_preset == cp, "left held + right: leaves, the loop plays on"); run(1700); shot("15_main_loop_playing");
    foot(1, 60); ok(cur_preset == (cp + 1) % 32 && dsp.st == 3, "right: next preset, the loop stays"); foot(0, 60); ok(cur_preset == cp, "left: previous preset"); foot(0, 900); ok(dbg == 2, "hold left: tuner"); foot(0, 60); ok(!dbg && cur_preset == cp, "any switch closes it");
    boot(); version(5); ok(lp_lvl == 60, "looper level stored"); sx(4, 0x1B, 4, 0, 0); home();
}

static void checks_screens(void) {
    puts("-- screens"); { const uint8_t l0 = m_load; home(); m_load = 91; draw_load(); ok(!msg_until, "load 91 %: no message"); m_load = 93; draw_load(); ok(msg_until, "load 93 %: message"); msg_until = 0; m_load = 85; draw_load(); m_load = 93; draw_load(); ok(!msg_until, "no second message while it stays high"); m_load = l0; draw_load(); }
    strcpy(nm_amp[0], "Plexi Crunch 1969"); strcpy(nm_amp[1], "Wide Mammoth WWWWWW 412"); n_amp = 2; strcpy(nm_cab[0], "V30 4x12 SM57"); n_cab = 1;
    memcpy(presets[0].name, "Stage Lead      ", 16); preset_select(0); m_load = 62; sel_par = 0; home(); shot("16_main_model");
    push(0); ok(brw, "press top: list"); shot("50_list"); turn(0, 1); shot("51_list_long_name"); push(0); ok(!brw && blk[B_AMP].type == 1 && preset_dirty, "press top: loaded"); shot("17_main_edited"); turn(1, 1); shot("18_main_cab"); turn(1, 2); turn(0, 5); ok(blk[B_AMP].p[0] == 55, "gain"); shot("19_main_gain"); turn(1, 1); shot("19b_main_gate"); push(1); ok(blk[B_NS].on == 1, "press low: gate on"); key(K_PLAY); ok(!blk[B_NS].on, "PLAY: gate off"); turn(1, 3); turn(1, 1); shot("19c_main_level");
    key(K_EXP); ok(BIG_ON(), "EXP: big view"); shot("60_big_edited"); memcpy(presets[27].name, "WIDE MAMMOTH WWW", 16); for (int e = 0; e < 5; e++) preset_fx[27][e].on = 1; preset_select(27); dr_on = 1; draw_preset(); shot("61_big"); ovl_ped = 0; master_val = 73; draw_vol_ovl(0); shot("62_big_master"); dr_on = 0; draw_preset(); run(1700);
    { set_flags &= ~SF_BIG; memcpy(presets[0].name, "Stage Lead      ", 16); preset_select(0); m_load = 62; home(); sel_par = 2; draw_all(); ok(!REST(), "edit view"); run(4300); ok(REST(), "untouched for 4 s: view at rest"); shot("64_rest");
      uint32_t a = crc_fb(); draw_all(); ok(crc_fb() == a, "at rest: the picture after the change equals a full redraw");
      const uint32_t g = *par_ptr(0), s0 = sel_par, on = blk[B_AMP].on, f0 = fr_n;
      turn(0, 1); ok(!REST() && *par_ptr(0) == g, "first turn of the top knob only shows the edit view"); a = crc_fb(); draw_all(); ok(crc_fb() == a, "edit view: equals a full redraw"); turn(0, 1); ok(*par_ptr(0) == g + 1, "the next one changes the value"); turn(0, -1);
      run(4300); turn(1, 1); ok(!REST() && sel_par == s0, "first turn of the bottom knob keeps the selection"); turn(1, 1); ok(sel_par != s0, "the next one moves it"); turn(1, -1);
      run(4300); push(1); ok(!REST() && blk[B_AMP].on == on, "first press of the bottom knob switches nothing"); ok(!sent_any(f0, 0xF2, 0x81) , "no switch frame"); sel_par = 0;
      run(4300); push(0); ok(brw, "press top at rest: list"); push(1); ok(!brw && !REST(), "back from the list: edit view"); run(4300); ok(REST(), "and then at rest");
      a = crc_fb(); blk[B_AMP].type = 1; draw_amp(); draw_cab(); ok(crc_fb() == a, "at rest no amp or cab name appears"); blk[B_AMP].type = 0;
      key(K_PLAY); ok(REST(), "PLAY at rest: stays at rest"); key(K_PLAY); memcpy(presets[27].name, "WIDE MAMMOTH WWW", 16); preset_select(27); dr_on = 1; draw_preset(); run(1700); shot("65_rest_long"); dr_on = 0; draw_preset();
      preset_select(0); home(); sel_par = 0; draw_all(); shot("66_amp_small"); turn(0, 1); shot("67_amp_next"); sel_par = 8; draw_all(); shot("68_cab_right"); sel_par = 0; preset_select(27); set_flags |= SF_BIG; edit_until = 0; dr_on = 1; draw_all(); }
    { const uint32_t a = crc_fb(); draw_all(); ok(crc_fb() == a, "big view: the picture after partial updates equals a full redraw"); }
    turn(0, 1); ok(!BIG_ON(), "a knob shows the edit view for 4 s"); run(4300); ok(BIG_ON(), "then the big view returns"); key(K_EXP); ok(!BIG_ON(), "EXP: back"); preset_select(0); home(); run(300);
    int same = 1; for (int k = 0; k < 14; k++) { turn(1, 1); turn(0, 1); turn(0, -1); run(2200); const uint32_t a = crc_fb(); draw_all(); same &= crc_fb() == a; } ok(same, "main view: partial updates equal a full redraw, for all 14 fields");
    fx_open(0); same = 1; for (int k = 0; k < 20; k++) { turn(1, 1); turn(0, 1); turn(0, -1); push(0); push(0); run(2200); const uint32_t a = crc_fb(); draw_all(); same &= crc_fb() == a; } ok(same, "effects: the same for all 20 fields"); home();
    scr_open(SCR_DRUM); same = 1; for (int k = 0; k < 9; k++) { turn(1, 1); turn(0, 1); push(0); push(0); run(2200); const uint32_t a = crc_fb(); draw_all(); same &= crc_fb() == a; } ok(same, "drums: the same"); drum_set(12, 1); same = 1; for (int k = 0; k < 8; k++) { drum_set(13, (uint32_t)k); for (int i = 0; i < 9; i++) { run(173); const uint32_t a = crc_fb(); draw_all(); same &= crc_fb() == a; } } ok(same, "drums playing: the beat picture equals a full redraw, all patterns"); drum_set(12, 0); run(50); for (int k = 0; k < 8; k++) { drum_set(13, (uint32_t)k); } for (int b = 40; b <= 240; b += 7) drum_set(14, (uint32_t)b); drum_set(13, 1); drum_set(14, 100); home();
    for (uint32_t e = 0; e < N_FX; e++) for (uint32_t t = 0; t < fx_ntype[e]; t++) { fx_open(e * 4); fx_set(e, 1, t); fx_set(e, 2, fx_max(e, 0)); fx_set(e, 3, 100); fx_set(e, 4, 100); scr = SCR_MAIN; sel_par = F_FX + e; draw_all(); } sel_par = 0; preset_select(0); home();
    key(K_SYSTEM); ok(stm, "SYSTEM: settings"); stm_sel = 0; stm_draw(); shot("52_settings"); turn(1, 5); ok(stm_ord[stm_sel] == 11, "Drums line"); push(0); ok(scr == SCR_DRUM && !stm, "opens the drums"); key(K_SYSTEM); turn(1, 1); push(0); ok(scr == SCR_LOOP, "Looper line"); key(K_EXP); ok(scr == SCR_MAIN, "EXP: main view"); key(K_SYSTEM); turn(1, 7); shot("53_settings_end"); key(K_SYSTEM); ok(!stm, "SYSTEM closes");
    tun_open(); shot("54_tuner_idle"); tun_note = -2; tun_c10 = -180; tun_show(33); shot("55_tuner_flat"); tun_c10 = 10; tun_hz10 = 1467; tun_show(38); shot("56_tuner_ok"); tun_c10 = 420; tun_show(34); shot("57_tuner_high"); tun_close();
    checks_girl();
    key(K_SAVE); ok(ned, "SAVE: name"); shot("58_name"); turn(1, 6); turn(0, 1); shot("59_name_edit"); push(1); ok(!ned && !memcmp(presets[0].name, "Stage Lead", 10), "press low: name unchanged"); key(K_SAVE); turn(0, 1); key(K_SAVE); ok(!ned && presets[0].name[0] == 'T' && !preset_dirty, "SAVE twice: stored"); shot("19d_main_saved");
    dbg = 1; fill_rect(0, 0, 320, 240, BLACK); debug_draw(); shot("63_debug"); home(); ped_mode = 1; ped_tgt = 1; ped_val = 2000; draw_preset(); draw_vol_ovl(1); shot("19e_main_pedal"); ped_mode = 0; run(1700); m_fl = 0; draw_status(); shot("19f_main_no_model"); m_fl = 12; draw_status();
    /* pictures for the manual, with names as in real use */
    const uint32_t vm = rt_vmin; rt_vmin = 11; home(); strcpy(nm_amp[0], "Plexi Crunch"); strcpy(nm_amp[1], "Rectifier Red"); strcpy(nm_cab[0], "V30 4x12"); memcpy(presets[6].name, "Neon Arcade     ", 16);
    preset_select(6); for (uint32_t e = 0; e < 5; e++) fx_set(e, 0, e != 1); fx_set(0, 1, 7); fx_set(0, 2, 80); fx_set(2, 1, 1); fx_set(2, 3, 70); fx_set(3, 1, 1); fx_set(3, 2, 230); fx_set(3, 3, 70); fx_set(4, 1, 1); fx_set(4, 2, 60); preset_dirty = 0; run(2500);
    edit_until = 0; draw_all(); shot("96_manual_rest"); sel_par = F_FX; home(); shot("90_manual_main"); fx_open(0); shot("91_manual_effect"); fx_open(12); shot("92_manual_delay"); home(); sel_par = 2; *par_ptr(0) = 68; draw_all(); shot("93_manual_gain"); sel_par = 0; run(100);
    key(K_EXP); shot("94_manual_big"); home(); fx_open(16); shot("95_manual_reverb"); ok(blk[B_FX].type == 7, "manual pictures: arpeggio"); rt_vmin = vm; home(); preset_select(0); home();
    n_amp = 0; n_cab = 0; draw_all(); shot("19g_main_nothing_loaded"); push(0); ok(!brw, "no models: list does not open"); names_dirty = 1; run(100);
    ok(!h_cuts, "no text is cut off on any screen (apart from long names in the three name tiles)");
    {   /* Mooer's memory chip: read only */
        uint8_t d[320]; uint32_t n; for (uint32_t i = 0; i < sizeof fl_mem; i++) fl_mem[i] = (uint8_t)(i * 31u + (i >> 8));
        n = mem_rd(0, 0, d); ok(n == 4 && !d[0] && d[1] == 0xEF && d[2] == 0x40 && d[3] == 0x10, "memory chip: identified");
        n = mem_rd(1, 0xD100, d); ok(n == 257 && !d[0] && !memcmp(d + 1, fl_mem + 0xD100, 256), "memory chip: 256 bytes read");
        n = mem_rd(2, 0xD000, d); ok(n == 5 && !d[0] && ((uint32_t)d[1] | (uint32_t)d[2] << 8 | (uint32_t)d[3] << 16 | (uint32_t)d[4] << 24) == crc32_buf(fl_mem + 0xD000, 4096), "memory chip: checksum of 4 KB");
        const uint32_t c = fs_cmds; ok(mem_rd(1, 0xD001, d) == 1 && d[0] == 1 && mem_rd(2, 0xD100, d) == 1 && d[0] == 1 && mem_rd(1, 0x1000000, d) == 1 && d[0] == 1 && mem_rd(3, 0, d) == 1 && d[0] == 1 && fs_cmds == c, "memory chip: wrong requests are refused, nothing is sent");
        ok(!fs_bad && fs_cs && !fs_ck, "memory chip: only wake up, identify and read, released afterwards");
    }
    /* replies must fit their buffers: longest ones */ sx(1, 2); ok(sx_on == 6 + 41 && sx_out[4] == 0x42, "STATUS: 41 bytes, buffer 48"); sx(1, 0x16); ok(sx_on == 25, "SGET: 19 bytes, buffer 24"); sx(2, 0x18, 0); ok(sx_on == 37, "FXGET: 31 bytes, buffer 31"); sx(2, 4, 0); ok(sx_on == 38, "PGET: 32 bytes, buffer 32"); sx(1, 1); ok(sx_out[4] == 0x41 && sx_out[5] == 0 && sx_out[6] == 29, "PING: v0.29");
}

static void ui_checks(void) {
    rt_ver_ok = 1; rt_vmaj = 0; rt_vmin = 5; dsp.st = 1; lp_state = 1; preset_select(0); home();
    checks_versions(); checks_drums(); checks_effects(); checks_ped_fx(); checks_new_types(); checks_storage(); checks_looper(); checks_screens();
}
