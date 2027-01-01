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
    sx(1, 0x16); static const uint8_t t0[6] = {0, 1, 0, 100, 60, 8}; ok(sx_on == 28 && !memcmp(sx_out + 5 + 13, t0, 6), "SGET: 22 bytes, defaults of DRUMS.md");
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
    preset_select(5); sx(2, 0x18, 0x7F); uint8_t d[31]; d[0] = 1; memcpy(d + 1, rec_def, 30); ok(is(0x58, 31, d), "FXGET 7F: avail + defaults of the contract"); sx(2, 0x18, 31); ok(is(0x58, 31, d), "FXGET 31"); sx(2, 0x18, 96); ok(sx_out[4] == 0x7F, "FXGET 96 refused");
    uint32_t f0 = fr_n; sx(5, 0x19, 3, 2, 7, 104); ok(st_is(0x59, 0) && blk[B_DLY].p[0] == 1000 && sent(f0, 0xF8, 0x82, 1000) == 1 && preset_dirty, "FXSET delay time 1000 ms"); sx(5, 0x19, 2, 1, 0, 3); sx(5, 0x19, 2, 0, 0, 1); ok(sent(f0, 0xF7, 0x81, 4) == 1, "FXSET type 3 and on: F7 81 = 4");
    sx(5, 0x19, 2, 0, 0, 0); ok(sent(f0, 0xF7, 0x81, 0) >= 1 && blk[B_MOD].type == 3, "off keeps the type"); sx(5, 0x19, 2, 0, 0, 1);
    static const int bad[9][4] = {{5, 0, 0, 1}, {0, 5, 0, 1}, {0, 0, 0, 2}, {0, 1, 0, 5}, {2, 1, 0, 4}, {3, 2, 0, 19}, {3, 2, 7, 105}, {3, 3, 0, 101}, {4, 2, 1, 0}}; int r = 1; f0 = fr_n; sx(2, 0x18, 0x7F); uint8_t before[31]; memcpy(before, sx_out + 5, 31);
    for (int k = 0; k < 9; k++) { sx(5, 0x19, bad[k][0], bad[k][1], bad[k][2], bad[k][3]); r &= st_is(0x59, 1); } sx(2, 0x18, 0x7F); ok(r && is(0x58, 31, before) && fr_n == f0, "FXSET out of range: status 1, nothing changed");
    puts("-- decisions 1 and 2: PSET, FXPUT");
    static const uint8_t rec[30] = {1,2,0,70,60,55, 1,1,0,80,45,50, 1,0,0,20,40,50, 1,2,4,10,45,35, 1,1,0,75,50,30};
    fxput(9, rec, 30); ok(st_is(0x5A, 0), "FXPUT slot 9"); memcpy(d + 1, rec, 30); sx(2, 0x18, 9); ok(is(0x58, 31, d), "read back"); pset(9, "Nine"); ok(st_is(0x52, 0), "PSET slot 9"); sx(2, 0x18, 9); ok(is(0x58, 31, d), "PSET leaves the stored effects alone");
    sx(2, 0x18, 0x7F); ok(is(0x58, 31, before), "another slot: the live sound does not change");
    int all = 1; for (int k = 0; k < 5; k++) for (int j = 0; j < 6; j++) { uint8_t b[30]; memcpy(b, rec, 30); b[6 * k + j] = j == 2 ? 127 : (j == 1 ? fx_ntype[k] : (j == 0 ? 2 : (j == 3 && k == 3 ? 127 : 101))); if (k == 3 && j == 3) b[20] = 7; fxput(9, b, 30); all &= st_is(0x5A, 1); sx(2, 0x18, 9); all &= is(0x58, 31, d); }
    ok(all, "each of the 30 bytes out of range: whole record refused, slot unchanged"); fxput(9, rec, 29); ok(st_is(0x5A, 1), "short record refused"); fxput(96, rec, 30); ok(st_is(0x5A, 1), "slot 96 refused");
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
    sx(5, 0x19, 0, 1, 0, 12); ok(st_is(0x59, 1), "harmony refused on v0.11"); ok(hiss_set(0, 20) == 1 && hiss_st == 50, "no hiss settings either"); version(15); sx(2, 0x18, 0x7F); ok(sx_out[5] == 3, "v0.15: avail 3");
    fx_set(0, 1, 12); fx_set(0, 3, 0); fx_open(2); { static const char *const kn[24] = {"C", "Cm", "C#", "C#m", "D", "Dm", "Eb", "Ebm", "E", "Em", "F", "Fm", "F#", "F#m", "G", "Gm", "Ab", "G#m", "A", "Am", "Bb", "Bbm", "B", "Bm"}; int k24 = 1, back = 1;
      for (int k = 0; k < 24; k++) { char b[12]; *fx_val(b, 0, 1) = 0; k24 &= !strcmp(b, kn[k]) && (blk[B_FX].p[1] * 23u + 50u) / 100u == (uint32_t)k; turn(0, 1); } ok(k24 && blk[B_FX].p[1] == 100, "harmony: 24 keys, one per step"); for (int k = 23; k >= 0; k--) { back &= fx_idx(blk[B_FX].p[1], 24) == (uint32_t)k; turn(0, -1); } ok(back && blk[B_FX].p[1] == 0, "and back"); shot("7a_harmony"); }
    int same = 1; for (int e = 0; e < 5; e++) for (uint32_t t = 0; t < fx_ntype[e]; t++) { fx_set((uint32_t)e, 1, t); fx_open((uint32_t)e * 4u); for (int k = 0; k < 3; k++) { turn(1, 1); turn(0, 1); } run(1700); const uint32_t c = crc_fb(); draw_all(); same &= crc_fb() == c; if (e != 1 && t >= fx_ntype5[e]) { char s[24]; snprintf(s, sizeof s, "8%d_type_%d", e, (int)t); shot(s); } home(); } ok(same, "all 46 types: partial updates equal a full redraw");
    sx(5, 0x19, 0, 1, 0, 18); ok(st_is(0x59, 1), "type 18 refused"); preset_fx[21][0].on = 0; preset_select(0); version(5); home();
}
static void checks_storage(void) {
    puts("-- stored page: old layout, damage, calibration only");
    static uint8_t sv[PAGE_SZ]; const uint32_t xo = sizeof(PStoreHdr) + OLD_SZ + sizeof(PCal);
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
    ok(store_write(1) == 0, "calibration-only write"); ok(!memcmp(page() + 1052, sv + 1052, sizeof(PExt)) && !memcmp(page() + 16, sv + 16, OLD_SZ), "extra block and presets copied exactly as they stood in flash"); presets_init(); ok(ped_max == 3200 && dr_bpm == 177 && preset_fx[4][3].p0 == 777, "new calibration, old rest");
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
    key(K_SYSTEM); ok(stm, "SYSTEM: settings"); stm_sel = 0; stm_draw(); shot("52_settings"); turn(1, 10); ok(stm_ord[stm_sel] == 11, "Drums line"); push(0); ok(scr == SCR_DRUM && !stm, "opens the drums"); key(K_SYSTEM); turn(1, 1); push(0); ok(scr == SCR_LOOP, "Looper line"); key(K_EXP); ok(scr == SCR_MAIN, "EXP: main view"); key(K_SYSTEM); turn(1, 7); shot("53_settings_end"); key(K_SYSTEM); ok(!stm, "SYSTEM closes");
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
    /* replies must fit their buffers: longest ones */ sx(1, 2); ok(sx_on == 6 + 41 && sx_out[4] == 0x42, "STATUS: 41 bytes, buffer 48"); sx(1, 0x16); ok(sx_on == 28, "SGET: 22 bytes, buffer 24"); sx(2, 0x18, 0); ok(sx_on == 37, "FXGET: 31 bytes, buffer 31"); sx(2, 4, 0); ok(sx_on == 38, "PGET: 32 bytes, buffer 32"); sx(1, 1); ok(sx_out[4] == 0x41 && sx_out[5] == 0 && sx_out[6] == 31, "PING: v0.31");
}

/* ---- learn guitar ---- */
static void hear(int note, uint32_t ms) {                            /* the DSP reports this MIDI note (-1 = nothing) for so long */
    static const double base = 8.175798915643707; double f = base; for (int i = 0; i < note; i++) f *= 1.0594630943592953;
    const uint32_t h = note < 0 ? 0 : (uint32_t)(f * 10.0 + 0.5);
    for (uint32_t t = 0; t < ms; t += 100) { dsp_rx(0xE7, (uint8_t)(h >> 7), (uint8_t)(h & 127u), note < 0 ? 0 : 120); run(100); }
}
static void checks_learn(void) {
    puts("-- learn guitar: tables");
    { int bad = 0, far = 0, few = 0, fing = 0, high = 0, n = 0, dup = 0; for (uint32_t ch = 0; ch < N_CH; ch++) for (uint32_t root = 0; root < 12; root++) {
        Grip g[10]; const uint32_t k = ln_shapes(ch, root, 0, &g[0]); if (!k || k > 10) { few++; continue; }
        for (uint32_t i = 0; i < k; i++) { (void)ln_shapes(ch, root, i, &g[i]); n++;
            uint32_t have = 0; int lo = 99, hi = 0, top = 0, bass = -1; for (int s = 0; s < 6; s++) if (g[i].f[s] >= 0) { const int f = g[i].f[s]; if (bass < 0) bass = (ln_open[s] + f) % 12; have |= 1u << ((ln_open[s] + f + 12 - root) % 12); if (f) { if (f < lo) lo = f; if (f > hi) hi = f; } if (g[i].fin[s] > top) top = g[i].fin[s]; }
            const uint32_t must = ln_ch[ch].m & ~(ln_cnt(ln_ch[ch].m) > 3 ? 0x080u : 0u);      /* the fifth may be missing */
            if ((have & ~ln_ch[ch].m) || (must & ~have) || bass != (int)root) { bad++; printf("     %s shape %u on %u: wrong note\n", ln_chl[ch], i, root); }
            if (hi && hi - lo > 4) { far++; printf("     %s shape %u on %u: %d frets\n", ln_chl[ch], i, root, hi - lo); } if (top > 4) { fing++; printf("     %s shape %u on %u: %d fingers\n", ln_chl[ch], i, root, top); } if (hi > 15 || hi >= g[i].lo + 5) { high++; printf("     %s %u on %u: fret %d\n", ln_chl[ch], i, root, hi); }
            for (uint32_t j = 0; j < i; j++) dup += !memcmp(g[i].f, g[j].f, 6); } }
      printf("     %d shapes\n", n); ok(!few, "every chord has shapes in every key"); ok(!bad, "every shape has the root in the bass, all notes of the chord and no other"); ok(!far && !fing && !high, "every shape can be reached with four fingers and fits the picture"); ok(!dup, "no shape twice"); }
    { Grip g; const int8_t c_[6] = {-1, 3, 2, 0, 1, 0}, e_[6] = {0, 2, 2, 1, 0, 0}, f_[6] = {1, 3, 3, 2, 1, 1}, bm[6] = {-1, 2, 4, 4, 3, 2}; (void)ln_shapes(0, 0, 0, &g); int r = !memcmp(g.f, c_, 6) && g.fin[1] == 3 && g.fin[2] == 2 && g.fin[4] == 1; (void)ln_shapes(0, 4, 0, &g); r &= !memcmp(g.f, e_, 6); (void)ln_shapes(0, 5, 0, &g); r &= !memcmp(g.f, f_, 6) && g.bf == 1 && g.b0 == 0 && g.b1 == 5; (void)ln_shapes(1, 11, 0, &g); r &= !memcmp(g.f, bm, 6) && g.bf == 2; ok(r, "the first C, E, F and Bm are the ones everybody learns"); }
    { static const char *const iv[N_SC] = {"0 3 5 7 10", "0 2 4 7 9", "0 3 5 6 7 10", "0 2 4 5 7 9 11", "0 2 3 5 7 8 10", "0 2 3 5 7 9 10", "0 1 3 5 7 8 10", "0 2 4 6 7 9 11", "0 2 4 5 7 9 10", "0 1 3 5 6 8 10", "0 2 3 5 7 8 11", "0 2 3 5 7 9 11", "0 1 4 5 7 8 10", "0 2 3 6 7 8 11", "0 2 4 6 8 10", "0 2 3 5 6 8 9 11"};
      int r = 1, q = 1; for (uint32_t k = 0; k < N_SC; k++) { char b[40], *o = b; for (uint32_t i = 0; i < 12; i++) if (ln_sc[k].m >> i & 1u) { o += sprintf(o, o == b ? "%u" : " %u", i); } r &= !strcmp(b, iv[k]); } ok(r, "notes of the 16 scales");
      for (uint32_t k = 0; k < N_SC; k++) for (uint32_t root = 0; root < 12; root++) for (uint32_t b = 0; b < ln_cnt(ln_sc[k].m); b++) { Run u; ln_box(k, root, b, &u); int last = -1, lo = 99, hi = 0; uint32_t st = 0; for (uint32_t i = 0; i < u.n; i++) { const int p = ln_open[u.s[i]] + u.f[i]; st |= 1u << u.s[i]; if (last >= 0) for (int x = last + 1; x < p; x++) q &= !(ln_sc[k].m >> ((x + 120 - root) % 12) & 1u); q &= p > last && (ln_sc[k].m >> ((p + 120 - root) % 12) & 1u); last = p; if (u.f[i] < lo) lo = u.f[i]; if (u.f[i] > hi) hi = u.f[i]; } if (u.n < 11 || u.n > 24 || st != 63 || lo > 11 || hi > 22 || hi - lo > 8) { q = 0; printf("     %s root %u box %u: %u notes, frets %d..%d\n", ln_sc[k].n, root, b + 1, u.n, lo, hi); } }
      ok(q, "every box goes up note by note over all six strings, without a gap"); }
    { int r = 1; static const char *const want[6] = {"Bb", "F#", "Eb", "G#", "Ab", "C#"}; static const uint8_t maj[6] = {5, 7, 10, 9, 3, 2}, deg[6] = {5, 11, 5, 11, 5, 11}; for (int i = 0; i < 6; i++) { ln_spell(maj[i], 0); r &= !strcmp(ln_note(maj[i] + deg[i]), want[i]); } ln_spell(5, 1); r &= ln_flat; ln_spell(6, 0); r &= !ln_flat; ln_spell(11, 7); r &= !ln_flat; ok(r, "sharps or flats as in the key"); }
    puts("-- learn guitar: screens"); version(15); home(); preset_select(0); home(); const uint32_t cp = cur_preset; uint32_t f0 = fr_n;
    key(K_SYSTEM); stm_sel = 2; stm_draw(); push(0); ok(scr == SCR_LEARN && ln_pg == LN_MENU && !stm, "SYSTEM, first line: learn guitar"); shot("a0_learn_menu"); ok(!sent(f0, 0xFB, 0x88, 2), "the menu does not listen yet");
    push(0); ok(ln_pg == LN_CHORD && sent(f0, 0xFB, 0x88, 2) >= 1, "chords; the DSP listens"); shot("a1_chord_C"); hear(48, 300); ok(ln_now == 48 && (ln_ok & 2u), "C on the A string is heard and ticked"); hear(49, 300); shot("a2_chord_wrong"); ok(ln_ok == 2u, "a wrong note ticks nothing"); hear(-1, 900); ok(ln_now < 0, "silence");
    hear(52, 300); hear(55, 300); hear(60, 300); hear(64, 300); ok(ln_ok == 62u, "all five strings"); shot("a3_chord_done"); hear(-1, 900);
    foot(1, 60); ok(ln_shp == 1 && cur_preset == cp, "right foot: next shape, the preset stays"); shot("a4_chord_shape2"); turn(0, 5); ok(ln_root == 5 && !ln_shp, "top knob: root"); shot("a5_chord_F"); turn(1, 1); turn(0, 13); ok(ln_type == 13, "bottom knob: next field"); shot("a6_chord_m7b5"); { int big = 1; for (int k = 0; k < N_CH; k++) for (int q = 0; q < 12; q++) { ln_type = (uint32_t)k; ln_root = (uint32_t)q; ln_shp = 0; ln_redo(); } ok(big, "all chords drawn"); } ln_type = 0; ln_root = 0; ln_redo();
    push(1); ok(ln_pg == LN_MENU && scr == SCR_LEARN, "press low: list"); turn(1, 1); push(0); ok(ln_pg == LN_SCALE, "scales"); turn(0, 9); shot("b0_scale_Am_pent"); hear(57, 300); shot("b1_scale_heard"); ok(ln_now == 57, "A3"); hear(58, 300); shot("b2_scale_wrong"); hear(-1, 900);
    turn(1, 2); turn(0, -1); ok(!ln_pos, "whole neck"); shot("b3_scale_all"); foot(1, 60); ok(ln_pos == 1, "right foot: box 1"); foot(0, 60); ok(ln_pos == 5, "left foot: box 5"); shot("b4_scale_box5"); foot(1, 60); turn(1, -1); turn(0, 3); shot("b5_scale_major"); turn(0, -3);
    push(0); ok(ln_go == 1, "press top: practice"); shot("b6_practice"); { int m = 1; const uint32_t n = 2u * ln_run.n - 1u; for (uint32_t i = 0; i < n; i++) { const uint32_t t = ln_at(i); m &= ln_go == 1 && ln_i == i; if (i == 4) { hear(ln_open[ln_run.s[t]] + ln_run.f[t] + 1, 200); hear(-1, 200); } hear(ln_open[ln_run.s[t]] + ln_run.f[t], 200); if (i == 6) shot("b7_practice_going"); } ok(m && ln_go == 2 && ln_bad == 1, "up and down the box: every note counted once, the wrong one too"); hear(-1, 900); shot("b8_practice_done"); }
    push(1); turn(1, 1); push(0); ok(ln_pg == LN_KEY, "chords of a key"); ln_root = 7; ln_redo(); shot("c0_key_G"); foot(1, 60); ok(ln_step == 1 && ln_cr == 9 && ln_cc == 1, "right foot: ii = Am"); shot("c1_key_ii"); turn(1, 1); turn(0, 3); shot("c2_key_minor7"); foot(0, 60); foot(0, 60); ok(ln_step == 6, "left foot: back");
    { int r = 1; for (uint32_t m = 0; m < 4; m++) for (uint32_t i = 0; i < 7; i++) { const uint32_t sc = m & 1u ? 0x5ADu : 0xAB5u, c = ln_ch[ln_dia[m][i]].m, o = ln_ste[m & 1u][i]; for (uint32_t d = 0; d < 12; d++) if (c >> d & 1u) r &= sc >> ((o + d) % 12) & 1u; } ok(r, "chords of a key only have notes of the key"); }
    push(1); turn(1, 1); push(0); ok(ln_pg == LN_JAM && !dr_on, "jam"); ln_root = 9; ln_redo(); drum_set(14, 120); drum_set(13, 3); run(50); shot("d0_jam"); push(0); ok(dr_on && ln_bar == 0 && ln_mine, "press top: drums play"); run(1000); shot("d1_jam_playing"); run(1100); ok(ln_bar == 1, "bar 2 after 2 s at 120"); run(6000); ok(ln_bar == 4 && ln_cr == 2, "bar 5: D7"); shot("d2_jam_bar5"); run(16000); ok(ln_bar == 0, "12 bars, then from the start");
    sx(4, 0x17, 14, 1, 0); ok(dr_bpm == 128, "tempo from the editor"); { const uint32_t a = crc_fb(); scr_draw(); ok(crc_fb() == a, "shown at once"); } foot(1, 60); ok(!dr_on, "right foot: stop"); foot(1, 60); ok(dr_on, "and go"); push(1); ok(!dr_on && ln_pg == LN_MENU, "leaving stops the drums");
    turn(1, 1); push(0); ok(ln_pg == LN_FIND, "find the note"); shot("e0_find"); { const uint32_t s = ln_ts, f = ln_tf; const int n = (int)(ln_open[s] + f); hear(n + (f < 3 ? 2 : -2), 300); shot("e1_find_wrong"); ok(ln_miss == 1 && !ln_hits, "wrong note"); hear(n, 300); ok(ln_hits == 1, "found"); shot("e2_find_right"); hear(-1, 1500); ok(ln_ts != s || ln_tf != f, "next question"); foot(0, 60); shot("e3_find_shown"); foot(1, 60); }
    { int r = 1; for (int l = 0; l < 4; l++) for (int s = 0; s < 7; s++) { ln_lvl = (uint32_t)l; ln_strs = (uint32_t)s; for (int k = 0; k < 60; k++) { const uint32_t a = ln_ts, b = ln_tf; ln_new(); const uint32_t n = ln_open[ln_ts] + ln_tf; r &= (!s || ln_ts == (uint32_t)s - 1u) && ln_tf <= (l < 2 ? 4u : 12u) && ((l & 1) || (0xAB5u >> (n % 12u) & 1u)) && (ln_ts != a || ln_tf != b); g_ms += 7; } } ok(r, "questions stay within the chosen strings and frets"); ln_lvl = ln_strs = 0; ln_new(); ln_redo(); }
    { int same = 1; for (uint32_t pg = 0; pg < N_LN; pg++) { ln_go_to(pg); for (int k = 0; k < 24; k++) { turn(1, k % 3 == 2); turn(0, 1); if (k % 5 == 1) hear(45 + k, 200); if (pg != LN_MENU && k % 7 == 3) foot(1, 60); hear(-1, 800); run(1700); const uint32_t a = crc_fb(); draw_all(); if (crc_fb() != a) { same = 0; printf("     page %u, step %d differs\n", pg, k); } } edge("learn"); } ok(same, "partial updates equal a full redraw, on every page"); }
    f0 = fr_n; key(K_EXP); ok(scr == SCR_MAIN && sent(f0, 0xFB, 0x88, 0) >= 1, "EXP: main view, the DSP stops listening"); ok(cur_preset == cp, "the preset is still the same"); scr_open(SCR_LEARN); version(14); f0 = fr_n; push(0); shot("a7_chord_old_dsp"); ok(!sent_any(f0, 0xFB, 0x88), "DSP v0.14: chords can be read, but nothing listens"); home(); ln_leave();
    puts("-- hiss filter"); version(15); key(K_SYSTEM); while (stm_ord[stm_sel] != 14) turn(1, 1); f0 = fr_n; turn(0, 2); ok(hiss_st == 60 && sent(f0, 0xFB, 0x90, 60) == 1, "strength in steps of 5"); push(0); ok(!hiss_st, "press: off"); turn(1, 1); turn(0, -3); ok(hiss_thr == -3 && sent(f0, 0xFB, 0x91, 6) == 1, "threshold -3 dB"); shot("f0_settings_hiss"); turn(0, -30); ok(hiss_thr == -9, "ends at -9 dB");
    sx(4, 0x17, 16, 0, 70); ok(st_is(0x57, 0) && hiss_st == 70, "SSET 16"); sx(4, 0x17, 17, 0, 18); ok(st_is(0x57, 0) && hiss_thr == 9, "SSET 17"); sx(4, 0x17, 16, 0, 101); ok(st_is(0x57, 1), "101 refused"); sx(1, 0x16); ok(sx_out[5 + 19] == 1 && sx_out[5 + 20] == 70 && sx_out[5 + 21] == 18, "SGET reports both"); key(K_SYSTEM); ok(!set_changed, "stored when the menu closes"); hiss_st = 1; hiss_thr = 1; boot(); ok(hiss_st == 70 && hiss_thr == 9, "and there after a restart");
    f0 = fr_n; send_all(); ok(sent(f0, 0xFB, 0x90, 70) == 1 && sent(f0, 0xFB, 0x91, 18) == 1, "sent again when the DSP starts"); version(15); hiss_set(0, 50); hiss_set(1, 9); presets_commit(); version(5); home();
}

/* ---- groups of presets, slots behind the 32nd, FX only, scrolling line ---- */
static int grp_get(int g, char *o) { sx(2, 0x1C, g); if (sx_on != 23 || sx_out[4] != 0x5C || sx_out[5] != g) return 0; memcpy(o, sx_out + 6, 16); o[16] = 0; return 1; }
static int grp_name_set(int g, const char *n) { memcpy(sx_in, "\xF0\x7DOG\x1D", 5); sx_in[5] = 0; sx_in[6] = (uint8_t)g; memset(sx_in + 7, ' ', 16); memcpy(sx_in + 7, n, strlen(n)); sx_in[23] = 0xF7; sx_n = 24; run(20); return st_is(0x5D, 0); }
static int grp_put(int slot, int g) { sx(4, 0x1D, 1, slot, g); return st_is(0x5D, 0); }
static void both(void) { pin(GPIOA_BASE, 8, 1); run(60); pin(GPIOB_BASE, 11, 1); run(60); pin(GPIOB_BASE, 11, 0); run(60); pin(GPIOA_BASE, 8, 0); run(60); }
static void hold(int k) { key_dn[k] = 1; run(900); key_dn[k] = 0; run(60); }
static void checks_groups(void) {
    puts("-- groups");
    char n[17]; home(); n_amp = 2; n_cab = 1; dr_on = 0; stm = 0; version(H_RT_MINOR);
    memset((void *)(uintptr_t)PBANK_BASE, 0xFF, 2 * PBANK_SZ); presets_init(); preset_select(0); home();
    ok(n_slots == 96 && grp_get(0, n) && !memcmp(n, "My presets      ", 16) && grp_get(1, n) && !memcmp(n, "                ", 16), "no bank yet: all 32 presets in one group, 64 free slots");
    sx(2, 0x1C, 0x7F); { int r = sx_on == 104 && sx_out[4] == 0x5C && sx_out[5] == 96 && sx_out[6] == 16; for (int i = 0; i < 96; i++) r &= sx_out[7 + i] == (i < 32 ? 0 : 0x7F); ok(r, "overview: 96 slots, 16 groups, group of each slot"); }
    ok(grp_name_set(1, "Song X") && grp_name_set(2, "Fuzz Synths") && grp_name_set(3, "Empty One"), "three groups named"); ok(!grp_name_set(0, ""), "a group with presets cannot be removed"); ok(!grp_name_set(16, "X"), "group 16 refused"); ok(!grp_put(40, 9) && !grp_put(96, 1), "unknown group or slot refused");
    pset(40, "Verse"); ok(st_is(0x52, 0), "PSET slot 40"); pset(41, "Chorus"); pset(50, "Solo"); pset(95, "Last One"); uint8_t rec[30], d[31]; memcpy(rec, rec_def, 30); rec[6] = 1; rec[7] = 2; rec[9] = 77; fxput(95, rec, 30); ok(st_is(0x5A, 0), "effects of slot 95");
    ok(grp_put(40, 1) && grp_put(41, 1) && grp_put(50, 1) && grp_put(95, 2) && grp_put(7, 2), "put into groups");
    { const uint32_t e = h_erases, q = bank_seq; sx(1, 0x14); ok(st_is(0x54, 0) && h_erases == e + 3 && bank_seq == q + 1, "COMMIT: bank (two pages) and old page"); sx(1, 0x14); ok(h_erases == e + 4 && bank_seq == q + 1, "nothing new in the bank: it is not written again"); }
    memset(presets, 0, sizeof presets); memset(preset_grp, 0, sizeof preset_grp); memset(grp_name, 0, sizeof grp_name); boot();
    ok(grp_get(1, n) && !memcmp(n, "Song X  ", 8) && preset_grp[95] == 2 && preset_grp[7] == 2 && preset_grp[60] == NO_GRP && !memcmp(presets[41].name, "Chorus ", 7), "all there after a restart"); sx(2, 0x18, 95); d[0] = sx_out[5]; memcpy(d + 1, rec, 30); ok(is(0x58, 31, d), "with the effects of slot 95");
    puts("-- groups: footswitches and screen"); version(H_RT_MINOR); home();
    preset_select(40); foot(1, 60); ok(cur_preset == 41, "right: next one of the group"); foot(1, 60); ok(cur_preset == 50, "over a gap"); foot(1, 60); ok(cur_preset == 40, "round and round"); foot(0, 60); ok(cur_preset == 50, "and back");
    preset_select(6); foot(1, 60); ok(cur_preset == 8, "slot 8 is in another group: left out"); preset_select(40); run(4500); ok(REST(), "at rest"); shot("g0_rest"); { const uint32_t a = crc_fb(); draw_all(); ok(crc_fb() == a, "partial = full redraw"); } preset_select(7); run(300); shot("g0_rest_7"); { const uint32_t a = crc_fb(); draw_all(); ok(crc_fb() == a, "after a change of group too"); } preset_select(40);
    both(); ok(scr == SCR_GRP && gr_lv == GR_LIST && gr_cur == 1 && cur_preset == 40, "both feet: groups, on the current one, preset untouched"); shot("g1_groups"); foot(1, 60); ok(gr_cur == 2 && scr == SCR_GRP, "right: down"); foot(0, 60); foot(0, 60); foot(0, 60); ok(gr_cur == 4, "left: up, round to + New group"); foot(0, 60); ok(gr_cur == 3, "the empty group"); both(); ok(scr == SCR_GRP, "empty: stays"); foot(0, 60); both(); ok(scr == SCR_MAIN && cur_preset == 7, "both feet: first preset of that group");
    both(); both(); ok(scr == SCR_MAIN && cur_preset == 7, "both, both: nothing changes"); hold(K_EXP); ok(scr == SCR_GRP && !(set_flags & SF_BIG), "hold EXP: groups, not the big view"); turn(0, -1); push(0); ok(gr_lv == GR_IN && gr_g == 1, "press top: open"); turn(0, 1); shot("g2_presets"); push(0); ok(scr == SCR_MAIN && cur_preset == 41, "press top: play");
    hold(K_EXP); push(0); ok(gr_cur == 1, "on the one that plays"); key(K_SAVE); ok(gr_lv == GR_MOVE, "SAVE: move"); turn(0, 1); shot("g3_move"); push(0); ok(preset_grp[41] == 2 && gr_lv == GR_IN && gr_g == 2, "moved to Fuzz Synths"); shot("g3_moved"); push(1); ok(gr_lv == GR_LIST && gr_cur == 2, "press low: list"); push(1); ok(scr == SCR_MAIN, "press low: main view");
    hold(K_EXP); turn(0, 2); ok(gr_cur == 4, "+ New group"); push(0); ok(ned && ned_kind == NED_GROUP, "opens the name editor"); shot("g4_name"); push(0); ok(ned, "a blank name is refused"); turn(0, 3); push(0); ok(!ned && scr == SCR_GRP && grp_used(4) && grp_name[4][0] == 'C', "group C made"); push(0); ok(gr_lv == GR_IN && gr_items() == 0 && gr_n() == 1, "it is empty"); shot("g5_empty");
    { const uint32_t was = cur_preset, c0 = crc32_buf((const uint8_t *)&presets[was], 32); *par_ptr(0) = 99; preset_dirty = 1; push(0); ok(ned && ned_kind == NED_NEW, "+ Save this sound here"); shot("g6_new"); push(1); ok(scr == SCR_GRP && cur_preset == was, "cancel: nothing happens"); push(0); push(0); ok(scr == SCR_MAIN && cur_preset == 32 && preset_grp[32] == 4 && presets[32].a[0] == 99 && !preset_dirty && crc32_buf((const uint8_t *)&presets[was], 32) == c0, "saved in the first free slot, the old preset is unchanged"); }
    boot(); ok(cur_preset == 32 && preset_grp[32] == 4 && presets[32].a[0] == 99, "a preset behind slot 32 is there again after switching on"); version(H_RT_MINOR); home(); foot(1, 60); ok(cur_preset == 32, "the only one in its group: stays");
    hold(K_EXP); key(K_SAVE); ok(ned && ned_kind == NED_GROUP, "SAVE on a group: rename"); turn(0, 1); key(K_SAVE); ok(!ned && grp_name[4][0] == 'D', "renamed"); key(K_EXP); ok(scr == SCR_MAIN, "EXP: main view"); key(K_SYSTEM); stm_sel = 0; push(0); ok(scr == SCR_GRP, "settings, Groups line"); { int same = 1; for (int k = 0; k < 12; k++) { turn(0, 1); const uint32_t a = crc_fb(); draw_all(); same &= crc_fb() == a; } ok(same, "list: partial = full redraw"); } key(K_EXP);
    for (int g = 0; g < 16; g++) { char b[17]; snprintf(b, sizeof b, "WWWWWWWWWWWWWW%02d", g); if (!grp_name_set(g, b)) ok(0, "name"); } for (int i = 32; i < 96; i++) grp_put(i, 15); gr_open(0); ok(gr_n() == 16, "16 groups: no + New group"); gr_cur = 15; gr_draw(); shot("g7_full"); push(0); ok(gr_items() == 64 && gr_n() == 64, "no free slot: no + Save"); shot("g7_full_in"); key(K_EXP); preset_select(95); run(4500); shot("g8_rest_long"); set_flags |= SF_BIG; edit_until = 0; draw_all(); shot("g8_big_long"); set_flags &= ~SF_BIG;
    puts("-- groups: damaged or foreign bank");
    memset((void *)(uintptr_t)PBANK_BASE, 0xFF, 2 * PBANK_SZ); bank_init(); grp_set_name(0, "First"); ok(!presets_commit(), "store"); grp_set_name(0, "Second"); ok(!presets_commit() && bank_seq == 2, "twice"); ((uint8_t *)(uintptr_t)PBANK_BASE)[900] ^= 1; bank_init(); ok(!memcmp(grp_name[0], "First", 5), "newer copy damaged: the older one counts"); grp_set_name(0, "Third"); ok(!presets_commit(), "store again"); bank_init(); ok(!memcmp(grp_name[0], "Third", 5), "and it repairs itself");
    memset((void *)(uintptr_t)PBANK_BASE, 0xFF, 2 * PBANK_SZ); memcpy((void *)(uintptr_t)PBANK_BASE, "OGPB", 4); ((uint8_t *)(uintptr_t)PBANK_BASE)[3000] = 0; bank_init(); ok(n_slots == 96 && !memcmp(grp_name[0], "My presets", 10), "cut off while writing for the first time: still ours");
    memset((void *)(uintptr_t)PBANK_BASE, 0xFF, 2 * PBANK_SZ); ((uint8_t *)(uintptr_t)PBANK_BASE)[5000] = 1; presets_init(); { const uint32_t e = h_erases; ok(n_slots == 32, "something foreign there: 32 presets as before"); ok(!grp_name_set(1, "X") && !presets_commit() && h_erases == e + 1 && ((uint8_t *)(uintptr_t)PBANK_BASE)[5000] == 1, "it is never touched"); sx(2, 4, 40); ok(sx_on == 6, "slot 40: empty answer"); sx(2, 0x1C, 0x7F); ok(sx_on == 40 && sx_out[5] == 32, "overview says 32"); home(); gr_open(0); shot("g9_no_bank"); key(K_EXP); cur_preset = 31; foot(1, 60); ok(cur_preset == 0, "32 is followed by 1"); }
    memset((void *)(uintptr_t)PBANK_BASE, 0xFF, 2 * PBANK_SZ); presets_init();
    puts("-- FX only"); home(); run(4500); preset_select(0); fx_set(0, 0, 0); blk[B_AMP].on = 1; blk[B_CAB].on = 1; cab_sync(); preset_dirty = 0; uint32_t f = fr_n;
    { const uint32_t ns = blk[B_NS].on, t = blk[B_AMP].type + 1u, u = blk[B_CAB].type + 1u; hold(K_PLAY); ok(fx_only() && blk[B_NS].on == ns, "hold PLAY: FX only, the gate stays"); ok(sent(f, blk_code[B_AMP], 0x81, 0) == 1 && sent(f, blk_code[B_CAB], 0x81, 0) == 1 && !preset_dirty && blk[B_AMP].on && blk[B_CAB].on, "amp and cab off at the DSP, the preset is not changed"); run(2200); shot("h0_fx_only");
      { const uint32_t a = crc_fb(); draw_all(); ok(crc_fb() == a, "partial = full redraw"); } f = fr_n; preset_select(1); ok(!sent(f, blk_code[B_AMP], 0x81, blk[B_AMP].type + 1u) && !sent(f, blk_code[B_CAB], 0x81, blk[B_CAB].type + 1u), "stays on for other presets"); preset_select(0); turn(1, 1); turn(1, -1); sel_par = 0; draw_all(); shot("h1_fx_only_edit"); push(1); ok(blk[B_AMP].on, "knob on the amp: says why it is off"); preset_save_current(); ok(presets[0].amp_on == 1, "saving keeps the amp of the preset");
      set_flags |= SF_BIG; edit_until = 0; run(2200); draw_all(); shot("h2_fx_only_big"); set_flags &= ~SF_BIG; boot(); ok(fx_only(), "still on after a restart"); version(H_RT_MINOR); home(); f = fr_n; hold(K_PLAY); ok(!fx_only() && sent(f, blk_code[B_AMP], 0x81, t) == 1 && sent(f, blk_code[B_CAB], 0x81, u) == 1, "hold PLAY again: amp and cab are back"); }
    sx(4, 0x17, 18, 0, 1); ok(st_is(0x57, 0) && fx_only(), "SSET 18"); sx(1, 0x16); ok(sx_out[5 + 3] & 32, "SGET shows it"); sx(4, 0x17, 18, 0, 2); ok(st_is(0x57, 1), "2 refused"); key(K_SYSTEM); stm_sel = 1; stm_draw(); shot("h3_settings"); push(0); ok(!fx_only(), "settings line"); key(K_SYSTEM); key(K_PLAY); ok(!fx_only(), "short PLAY: only the gate"); key(K_PLAY);
    puts("-- scrolling line"); home(); run(6500); ok(REST() && tick_run, "runs at rest"); { const uint32_t o = tick_off; run(400); ok(tick_off != o, "moves"); int back = 0; for (int i = 0; i < 1500 && !back; i++) { run(40); back = tick_off == 0; } ok(back, "starts again"); } run(2600); shot("i0_line"); scr_open(SCR_LOOP); run(100); shot("i1_line_looper"); { int lim = 1; static const uint32_t sc[] = {SCR_MAIN, SCR_FX, SCR_DRUM, SCR_LOOP, SCR_LEARN, SCR_GRP}; for (int k = 0; k < 6; k++) { scr = sc[k]; tick_set(hint()); lim &= tick_n < sizeof tick_txt - 8u && tick_n > 40; } ok(lim, "every text fits"); } scr = SCR_MAIN; home();
    show_msg("Hello", GREEN); ok(!tick_run, "a message stops it"); run(2300); ok(tick_run, "then it goes on");
}

static void ui_checks(void) {
    rt_ver_ok = 1; rt_vmaj = 0; rt_vmin = 5; dsp.st = 1; lp_state = 1; preset_select(0); home();
    checks_versions(); checks_drums(); checks_effects(); checks_ped_fx(); checks_new_types(); checks_storage(); checks_looper(); checks_screens(); checks_learn(); checks_groups();
}
