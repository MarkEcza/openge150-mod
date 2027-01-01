/* All screens of the pedal. Included by main.c only.
 *
 * Main view   at rest: number and name in large type, dials, effects, levels. A knob brings the edit view for EDIT_MS (4 s): the selected field in large type,
 *             amp and cab names, and one line that says what the knobs do
 * Big view    preset number and name, readable while standing (EXP)
 * Effects     type and three values of FX, DRIVE, MOD, DELAY, REVERB (press the top knob on one of them)
 * Drums       RHYTHM. Looper: RHYTHM again, or hold the right footswitch
 * Lists, name editor, settings, tuner, debug as before
 *
 * The same everywhere outside the main view: press the top knob = do / on / off, press the bottom knob = back. */
#pragma once

/* ---- state ---- */
enum { SCR_MAIN, SCR_FX, SCR_DRUM, SCR_LOOP, SCR_LEARN, SCR_GRP };
/* Nothing is drawn in the outermost PAD pixels of the display: its frame hides part of them. tests/ui_checks.c checks it on every picture. */
#define PAD 2
#include "pic.h"

static uint32_t scr;                               /* effects, drums and looper screen */
static uint32_t dbg;                               /* 1 debug view, 2 tuner */
static uint32_t stm, stm_sel;                      /* settings menu, selected line */
static uint32_t brw, brw_kind, brw_cur, brw_top;   /* list: 0 models, 1 IRs left, 2 IRs right */
static uint32_t ned, ned_pos, ned_kind;                      /* name editor */
static char ned_buf[16];
#define MODAL() (dbg || stm || brw || ned || scr)
#define NOT_DBG() do { if (MODAL() || BIG_ON()) return; } while (0)

/* Fields of the main view: 0 model, 1 IR left, 2..7 Gain Gate Bass Mid Treble Level, 8 IR right, 9..13 effect blocks */
#define N_VP 14
#define F_FX 9u
static uint32_t sel_par;
static const uint8_t sel_order[N_VP] = {0, 1, 8, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13};
static const uint8_t knob_par[6] = {0, 6, 1, 2, 3, 5};
static const char *const knob_lbl[6] = {"GAIN", "GATE", "BASS", "MID", "TREB", "LEVEL"};
static const char *const knob_long[6] = {"GAIN", "GATE THRESHOLD", "BASS", "MIDDLE", "TREBLE", "PRESET LEVEL"};

static uint32_t msg_until;
static const char *msg_txt;
static uint16_t msg_col;

static void draw_all(void);
static void draw_status(void);
static void scr_draw(void);
static uint32_t scr_shows(uint32_t w);
static void scr_open(uint32_t s);
static void scr_close(void);
enum { NED_PRESET, NED_GROUP, NED_NEW };            /* name editor: this preset, a group, this sound as a new preset of group gr_g */
static void ned_open(uint32_t kind);
static void gr_draw(void);
static void gr_open(uint32_t lv);
static const char *gr_hint(void);
static char *grp_where(char *o);
static void grp_text(uint32_t g, char *o);
static uint32_t grp_key(void);
static void fx_only_set(uint32_t on);
static void ln_draw(void);
static void ln_leave(void);
static const char *ln_hint(void);
static int presets_commit(void);
static void preset_save_current(void);
static void mark_dirty(void);
static void show_msg(const char *m, uint16_t col);
static void ped_set_mode(uint32_t m);
static void ped_reset(void);

static const char *amp_name(uint32_t t) { return t < n_amp ? nm_amp[t] : "No model"; }
static const char *cab_name(uint32_t t) { return t < n_cab ? nm_cab[t] : "No IR"; }
static uint16_t *par_ptr(uint32_t k) { return k < 6 ? &blk[B_AMP].p[k] : &blk[B_NS].p[k - 6]; }
static void par_send(uint32_t k) { if (k < 6) send_par(B_AMP, k); else send_par(B_NS, k - 6); }
static uint32_t sel_knob_par(void) { return knob_par[sel_par - 2]; }   /* only for sel_par 2..7 */

/* ---- effect blocks: names ---- */
static const char *const fx_lbl[N_FX] = {"FX", "DRIVE", "MOD", "DELAY", "REVERB"};
static const uint16_t fx_col[N_FX] = {C_FX, C_DRIVE, C_MOD, C_DELAY, C_REV};
static const char *const fx_type[N_FX][18] = {
    {"Compressor", "Boost", "Auto Wah", "Foot Wah", "Whammy", "Synth Lead", "Synth Bass", "Arpeggio", "Pitch Arp", "Octaver", "Swell", "Bit Crush",
        "Harmony", "Synth Pad", "Sync Lead", "Duo Synth", "Organ", "Talk Box"},
    {"Overdrive", "Distortion", "Fuzz", "Octave Fuzz", "Metal"},
    {"Chorus", "Flanger", "Phaser", "Tremolo", "Rotary", "Ring Mod", "Slicer", "Vibrato", "Auto Pan", "Detune", "Step Filter"},
    {"Digital", "Analog", "Ping Pong", "Reverse", "Tape", "Dual"}, {"Room", "Hall", "Plate", "Shimmer", "Abyss", "Gated"}};
/* values with names, spread evenly over 0 .. 100 (eleven: 0, 10 .. 100), the same as in the DSP (effects.c) and in the editor (effects.js) */
static const char *const fx_arp[11] = {"Octaves", "Fifths", "Major", "Minor", "MinRoll", "Sus4", "Major7", "Minor7", "Dimin.", "Penta", "Arcade"};
static const char *const fx_speed[11] = {"1/2", "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/16T", "1/32"};
static const char *const fx_slice[11] = {"Pulse", "Offbeat", "Gallop", "3-3-2", "Samba", "Bossa", "L-R", "LL-RR", "Weave", "Answer", "Chaos"};
static const char *const fx_harm[11] = {"Oct -", "6th -", "5th -", "4th -", "3rd -", "3rd +", "4th +", "5th +", "6th +", "Oct +", "3rd+5th"};
static const char *const fx_key[24] = {"C", "Cm", "C#", "C#m", "D", "Dm", "Eb", "Ebm", "E", "Em", "F", "Fm", "F#", "F#m", "G", "Gm", "Ab", "G#m", "A", "Am", "Bb", "Bbm", "B", "Bm"};
static const char *const fx_vowel[11] = {"O-A", "U-A", "A-E", "A-I", "E-I", "O-E", "U-I", "I-A", "A-O", "A-U", "I-U"};
static const char *fx_par(uint32_t e, uint32_t j) {
    static const char *const fxp[18][2] = {{"Sustain", "Attack"}, {"Drive", "Tone"}, {"Sens", "Reso"}, {"Range", "Reso"}, {"Interval", "Tone"},
        {"Filter", "Glide"}, {"Filter", "Reso"}, {"Pattern", "Speed"}, {"Pattern", "Speed"}, {"Sub", "Up"}, {"Attack", "Sens"}, {"Rate", "Bits"},
        {"Interval", "Key"}, {"Filter", "Attack"}, {"Tone", "Sweep"}, {"Interval", "Key"}, {"Drawbars", "Percuss"}, {"Vowels", "Sens"}};
    static const char *const l[N_FX][3] = {{0, 0, "Level"}, {"Gain", "Tone", "Level"}, {"Rate", "Depth", "Mix"}, {"Time ms", "Feedb.", "Mix"}, {"Decay", "Tone", "Mix"}};
    if (e == 0 && blk[B_FX].type == 12 && j == 2) return "Mix";
    if (e == 2 && blk[B_MOD].type == 6 && j < 2) return j ? "Pattern" : "Speed";
    if (e == 2 && blk[B_MOD].type == 9 && j < 2) return j ? "Delay" : "Detune";
    if (e == 2 && blk[B_MOD].type == 10 && j < 2) return j ? "Reso" : "Speed";
    if (e == 2 && blk[B_MOD].type == 5 && !j) return "Freq";
    if (e == 4 && blk[B_REV].type == 3 && j == 1) return "Shimmer";
    if (e == 4 && blk[B_REV].type == 4 && j == 1) return "Depth";
    if (e == 4 && blk[B_REV].type == 5 && j == 0) return "Length";
    return (e == 0 && j < 2) ? fxp[blk[B_FX].type][j] : l[e][j];
}
#define FX_WHAMMY 4u
static const char *const *fx_list(uint32_t e, uint32_t j, uint32_t *n) {       /* names of the n values, or 0 */
    const uint32_t t = blk[fx_blk[e]].type;
    *n = 11;
    if (e == 0 && (t == 7 || t == 8) && j < 2) return j ? fx_speed : fx_arp;
    if (e == 0 && (t == 12 || t == 15) && j < 2) { if (j) *n = 24; return j ? fx_key : fx_harm; }
    if (e == 0 && t == 17 && !j) return fx_vowel;
    if (e == 2 && t == 6 && j < 2) return j ? fx_slice : fx_speed;
    if (e == 2 && t == 10 && !j) return fx_speed;
    return 0;
}
static uint32_t fx_stepped(uint32_t e, uint32_t j) {                /* number of steps, 0 = a plain number */
    uint32_t n;
    return (e == 0 && j == 0 && blk[B_FX].type == FX_WHAMMY) || fx_list(e, j, &n) ? (fx_list(e, j, &n), n) : 0;
}
static uint32_t fx_idx(uint32_t v, uint32_t n) { return (v * (n - 1u) + 50u) / 100u; }
static uint32_t fx_at(uint32_t i, uint32_t n) { return (i * 100u + (n - 1u) / 2u) / (n - 1u); }       /* value in the middle of step i */
static char *fx_val(char *o, uint32_t e, uint32_t j) {              /* value as text; whammy: interval at the toe in semitones, as in the DSP (effects.c, s_wh_iv) */
    static const int8_t iv[11] = {-24, -12, -5, 5, 7, 12, 14, 16, 17, 19, 24};
    const uint32_t v = blk[fx_blk[e]].p[j];
    uint32_t n; const char *const *l = fx_list(e, j, &n);
    if (l) return ap(o, l[fx_idx(v, n)]);
    if (e || j || blk[B_FX].type != FX_WHAMMY) return apl(o, v);
    const int32_t s = iv[(v + 5u) / 10u];
    *o++ = s < 0 ? '-' : '+';
    return apl(o, (uint32_t)(s < 0 ? -s : s));
}
static uint32_t fx_max(uint32_t e, uint32_t j) { return (e == 3 && j == 0) ? 1000u : 100u; }
static uint32_t fx_min(uint32_t e, uint32_t j) { return (e == 3 && j == 0) ? 20u : 0u; }

/* ---- bottom line: message, moving knob or pedal, or what the controls do here ---- */
#define OVL_MS 1500u
#define MSG_DSP "Needs DSP firmware v0.5 or newer"
#define MSG_DSP15 "Needs DSP firmware v0.15 or newer"
static uint32_t ovl_until, ovl_ped;
static uint32_t tick_run;                                           /* the scrolling line is on the display */
static void bottom(const char *s, uint16_t fg, uint16_t bg) { tick_run = 0; box(FSMALL, PAD, 220, 320 - 2 * PAD, 20 - PAD, MID, s, fg, bg); }
static void draw_ovl(void) {                                        /* MASTER knob or pedal just moved */
    char b[24], *o = b;
    tick_run = 0;
    const uint32_t pc = ovl_ped ? ped_val * 100u / 4095u : master_val;
    o = ap(o, !ovl_ped ? "MASTER " : ped_fx() == 1u ? "WAH " : ped_fx() ? "WHAMMY " : ped_tgt ? "PEDAL IN " : "PEDAL OUT ");
    o = apl(o, pc); *o++ = '%'; *o = 0;
    box(FSMALL, 2, 220, 118, 18, MID, b, WHITE, C_PANEL);
    rect(120, 220, 198, 5, C_PANEL); rect(120, 234, 198, 4, C_PANEL); rect(310, 225, 8, 9, C_PANEL);
    bar(120, 225, 190, 9, pc, 100, GREEN);
}
static const char *hint(void) {
    if (scr == SCR_FX) return "PRESS TOP: on/off    PRESS LOW: back";
    if (scr == SCR_DRUM) return "PRESS LOW: back      RHYTHM: looper";
    if (scr == SCR_LOOP) return "PRESS LOW: back or hold LEFT, tap RIGHT";
    if (scr == SCR_LEARN) return ln_hint();
    if (scr == SCR_GRP) return gr_hint();
    if (sel_par >= F_FX) return "PRESS TOP: edit      PRESS LOW: on/off";
    if (sel_par == 8) return "PRESS TOP: list       PRESS LOW: L = R";
    if (fx_only() && sel_par < 2) return "FX only is on. HOLD PLAY: amp back";
    if (sel_par < 2) return "PRESS TOP: list      PRESS LOW: on/off";
    if (sel_par == 7) return "RHYTHM: drums   HOLD RIGHT FOOT: looper";
    return "TOP: value   LOW: next, press: on/off";
}
/* ---- scrolling line: the names printed on the six buttons belong to the original firmware, this says what they do here ----
 * It stands still for TICK_HOLD with the hint for the knobs, then runs to the left, round and round. Names of buttons are white. */
#define TICK_MS 40u
#define TICK_PX 2u
#define TICK_HOLD 1800u
static uint8_t tick_txt[300];                                       /* bit 7 = white */
static uint32_t tick_n, tick_off, tick_ms, tick_wait;
static const char *btn_text(void) {
    if (scr == SCR_FX) return "SAVE: store   RHYTHM: drums   TAP: delay time   PLAY: gate   EXP: main view   SYSTEM: settings";
    if (scr == SCR_DRUM) return "SAVE: store   RHYTHM: looper   TAP: tempo   PLAY: start, stop   EXP: main view   SYSTEM: settings";
    if (scr == SCR_LOOP) return "SAVE: store level   RHYTHM: main view   TAP: undo, redo   PLAY: record, play   EXP: main view   SYSTEM: settings";
    if (scr == SCR_LEARN) return "RHYTHM: drums   TAP: tempo   PLAY: listen   EXP: main view   SYSTEM: settings";
    if (scr == SCR_GRP) return "SAVE: rename or move   RHYTHM: drums   PLAY: open or play   EXP: main view   SYSTEM: settings";
    return "SAVE: name and store   RHYTHM: drums, looper   TAP: tempo   PLAY: gate   HOLD PLAY: FX only   EXP: big view   HOLD EXP: groups   SYSTEM: settings   "
        "LEFT FOOT: preset down   HOLD: tuner   RIGHT FOOT: preset up   HOLD: looper   BOTH FEET: groups";
}
static void tick_draw(void) {
    const uint16_t pal[2] = {GREY, WHITE};
    set_window(PAD, 220, 320 - 2 * PAD, 18);
    for (uint32_t y = 0; y < 18; y++) {
        uint32_t i = tick_off / 8u, bit = tick_off % 8u;
        uint32_t c = tick_txt[i], g = y && y < 17 ? font8x16[(c & 127u) - 32u][y - 1] : 0;
        for (uint32_t x = PAD; x < 320 - PAD; x++) {
            const uint16_t v = (g << bit) & 0x80u ? pal[c >> 7] : BLACK;
            data((uint8_t)(v >> 8)); data((uint8_t)v);
            if (++bit == 8) { bit = 0; if (++i >= tick_n) i = 0; c = tick_txt[i]; g = y && y < 17 ? font8x16[(c & 127u) - 32u][y - 1] : 0; }
        }
    }
}
static void tick_set(const char *h) {                               /* h: hint for this screen or "" */
    static const char *last_h, *last_b;
    const char *b = btn_text();
    if (h != last_h || b != last_b) {
        uint32_t n = 0, from = 0;
        last_h = h; last_b = b;
        for (uint32_t part = 0; part < 2; part++) {
            const char *t = part ? b : h;
            if (!*t) continue;
            for (; *t && n < sizeof tick_txt - 6u; t++) {
                if (*t != ' ' && n && tick_txt[n - 1] == ' ' && (n < 2 || tick_txt[n - 2] == ' ')) from = n;
                if (*t == ':') for (uint32_t k = from; k < n; k++) tick_txt[k] |= 0x80u;      /* everything before a colon is the name of a button */
                tick_txt[n++] = (uint8_t)*t;
            }
            while (n < 40u && part) tick_txt[n++] = ' ';
            for (uint32_t k = 0; k < 5; k++) tick_txt[n++] = ' ';
            from = n;
        }
        tick_n = n; tick_off = 0; tick_ms = g_ms; tick_wait = TICK_HOLD;
    }
    tick_draw(); tick_run = 1;
}
static void tick_service(void) {
    if (!tick_run || dbg || stm || brw || ned) return;
    if ((uint32_t)(g_ms - tick_ms) < (tick_wait ? tick_wait : TICK_MS)) return;
    tick_ms = g_ms; tick_wait = 0;
    tick_off = (tick_off + TICK_PX) % (tick_n * 8u);
    if (!tick_off) tick_wait = TICK_HOLD;
    tick_draw();
}
static void draw_status(void) {
    if (dbg || stm || brw || ned) return;
    if (ovl_until && (scr == SCR_MAIN)) { draw_ovl(); return; }
    if (msg_until && (int32_t)(msg_until - g_ms) > 0) { bottom(msg_txt, BLACK, msg_col); return; }
    if (scr == SCR_MAIN) {
        if (!rt_ok) {
            char b[24], *o = b; o = ap(o, "Waiting for the DSP  "); o = apn(o, hs_tries == 0xFFFFu ? 0 : hs_tries, 2); *o = 0;
            bottom(b, WHITE, C_PANEL); return;
        }
        if (!(m_fl & 4u)) { bottom((m_fl & 8u) ? "Model damaged: guitar passes unchanged" : "No model: guitar passes unchanged", BLACK, RED); return; }
        if (BIG_ON() || REST()) { tick_set(""); return; }
    }
    tick_set(hint());
}
static void draw_vol_ovl(uint32_t pedal) {
    if (MODAL()) return;
    ovl_ped = pedal; ovl_until = (g_ms + OVL_MS) | 1u;
    draw_status();
}

/* ---- main view ---- */
static uint32_t big_force;                                          /* 1 = draw the header even if nothing changed */
/* Trimmed preset name; returns its length */
static uint32_t name_get(char *nm) {
    uint32_t n = 0;
    for (uint32_t k = 0; k < 16; k++) { nm[k] = presets[cur_preset].name[k]; if (nm[k] && nm[k] != ' ') n = k + 1; }
    nm[n] = 0;
    return n;
}
static uint32_t loop_runs(void) { return lp_state >= 2u && lp_state <= 4u; }
/* Pedal, drums, looper: filled while in use */
static void draw_chips(uint32_t x, uint32_t y, uint32_t dx, uint32_t dy) {
    chip(x, y, 36, 13, "PED", ped_mode || ped_fx(), GREEN);
    chip(x + dx, y + dy, 36, 13, "DRUM", dr_on, C_DRUM);
    chip(x + 2 * dx, y + 2 * dy, 36, 13, "LOOP", loop_runs(), lp_state == 2 ? RED : (lp_state == 4 ? AMBER : GREEN));
}
/* The nine blocks in the order of the lamps on the pedal */
static void draw_chain(uint32_t y) {
    static const char *const l[NB] = {"FX", "DRV", "AMP", "CAB", "GATE", "EQ", "MOD", "DLY", "REV"};
    static const uint16_t c[NB] = {C_FX, C_DRIVE, C_AMP, C_CAB, C_GATE, C_EQ, C_MOD, C_DELAY, C_REV};
    for (uint32_t i = 0; i < NB; i++) box(FSMALL, 4 + i * 35, y, 32, 22, MID, l[i], blk_on(i) ? BLACK : GREY, blk_on(i) ? c[i] : C_PANEL);
}
/* "FX only" while it is on */
static void draw_fxonly(uint32_t x, uint32_t y) { const uint16_t bg = fx_only() ? C_FX : BLACK; box(FSMALL, x, y, 38, 14, MID, fx_only() ? "FX" : "", BLACK, bg); box(FSMALL, x, y + 14, 38, 14, MID, fx_only() ? "ONLY" : "", BLACK, bg); }
static void draw_preset(void) {                                     /* header, or the whole big view; only what changed */
    static uint32_t last = 0xFFFFFFFFu, last_c; static char last_n[17];
    if (MODAL()) return;
    char nm[17], nb[4], *o = nb;
    const uint32_t n = name_get(nm), big = BIG_ON(), rest = REST();
    const uint32_t key = cur_preset | (preset_dirty ? 256u : 0) | (big ? 512u : 0) | (rest ? 1024u : 0);
    uint32_t ck = (ped_mode || ped_fx()) | dr_on << 1 | lp_state << 2 | (fx_only() ? 1u << 24 : 0);
    if (big) for (uint32_t i = 0; i < NB; i++) ck |= (uint32_t)(blk_on(i) ? 1u : 0) << (8 + i);
    const uint32_t gk = grp_key();
    static uint32_t last_g;
    uint32_t same = 1;
    for (uint32_t k = 0; k <= n; k++) if (last_n[k] != nm[k]) same = 0;
    o = apl(o, cur_preset + 1); *o = 0;
    const uint16_t fg = preset_dirty ? BLACK : WHITE, bg = preset_dirty ? AMBER : C_PANEL;    /* amber = edited, not saved */
    if (big) {
        if (big_force || key != last) {
            rect(0, 0, 320, 6, BLACK); rect(0, 104, 320, 6, BLACK); rect(0, 6, 46, 98, BLACK); rect(274, 6, 46, 98, BLACK);
            box(&FXXL, 46, 6, 228, 98, MID, nb, fg, bg);
        }
        if (big_force || !same) box(FAUTO, 0, 110, 320, 46, MID, n ? nm : "No name", n ? WHITE : GREY, BLACK);
        if (big_force || ck != last_c) { draw_chain(162); draw_chips(188, 194, 45, 0); draw_fxonly(5, 6); }
        if (big_force || gk != last_g) { char g[28], *p = g; grp_text(preset_grp[cur_preset], g); while (*p) p++; *p++ = ' '; (void)grp_where(p); box(FSMALL, 4, 192, 180, 17, LEFT, g, C_GRP, BLACK); }
        if (big_force) draw_status();
    } else if (rest) {
        if (big_force || key != last) box(&FXXL, 6, 2, 154, 96, MID, nb, fg, bg);
        if (big_force || gk != last_g) {
            char g[24], *p = g; grp_text(preset_grp[cur_preset], g);
            box(FSMALL, 162, 2, 152, 18, MID, "GROUP", C_GRP, C_PANEL);
            box(FAUTO, 162, 20, 152, 28, MID, g, WHITE, C_PANEL);
            p = grp_where(p); box(&FM, 162, 48, 84, 30, MID, g, GREY, C_PANEL);
        }
        if (big_force || !same) box(FAUTO, 6, 99, 308, 43, MID, n ? nm : "No name", n ? WHITE : GREY, BLACK);
        if (big_force || ck != last_c) { draw_chips(162, 84, 58, 0); box(FSMALL, 246, 48, 68, 30, MID, fx_only() ? "FX ONLY" : "", BLACK, fx_only() ? C_FX : C_PANEL); }
    } else {
        if (big_force || key != last) box(&FXL, 6, 2, 56, 41, MID, nb, fg, bg);
        if (big_force || !same) box(FAUTO, 68, 2, 208, 41, LEFT, n ? nm : "No name", n ? WHITE : GREY, BLACK);
        if (big_force || ck != last_c) draw_chips(278, 2, 0, 14);
    }
    for (uint32_t k = 0; k <= n; k++) last_n[k] = nm[k];
    last = key; last_c = ck; last_g = gk; big_force = 0;
}

static uint16_t field_col(uint32_t f) {
    return f == 0 || f == 2 ? C_AMP : f == 1 || f == 8 ? C_CAB : f == 3 ? C_GATE : f < 7 ? C_EQ : f == 7 ? GREEN : fx_col[f - F_FX];
}
static uint32_t field_blk(uint32_t f) { return f == 0 || f == 2 ? B_AMP : f == 1 || f == 8 ? B_CAB : f == 3 ? B_NS : f < 7 ? B_EQ : fx_blk[f - F_FX]; }
static uint32_t field_on(uint32_t f) { return f == 7 ? 1u : f == 2 ? blk_on(B_AMP) : blk_on(field_blk(f)); }
static char *knob_str(uint32_t k, char *o) {                        /* k = 0..5 */
    const uint32_t par = knob_par[k], v = *par_ptr(par);
    const int db = par == 6 ? -80 + (int)(v * 60u / 100u) : -36 + (int)(v * 36u / 100u);
    if (par < 5) return apl(o, v);
    if (db < 0) *o++ = '-';
    return apl(o, (uint32_t)(db < 0 ? -db : db));
}
/* The selected field in large type: label, on/off, value, and a bar or the three values of the effect */
static void draw_focus(void) {
    NOT_DBG();
    if (REST()) return;
    const uint32_t f = sel_par, on = field_on(f);
    const uint16_t c = field_col(f);
    char b[44], *o = b;
    const char *val = b, *lbl;
    uint32_t cur = 0, cnt = 0;
    if (f == 0) { lbl = "AMP MODEL"; val = amp_name(blk[B_AMP].type); cur = blk[B_AMP].type + 1u; cnt = n_amp; }
    else if (f == 1) { lbl = "CAB LEFT"; val = cab_name(blk[B_CAB].type); cur = blk[B_CAB].type + 1u; cnt = n_cab; }
    else if (f == 8) { lbl = "CAB RIGHT"; val = cab_r ? cab_name(cab_r - 1) : "Same as left"; cur = cab_r; cnt = cab_r ? n_cab : 0; }
    else if (f < F_FX) { lbl = knob_long[f - 2]; o = knob_str(f - 2, b); if (f == 3 || f == 7) o = ap(o, " dB"); *o = 0; }
    else { lbl = fx_lbl[f - F_FX]; val = fx_type[f - F_FX][blk[field_blk(f)].type]; }
    rect(6, 44, 5, 77, on ? c : C_OFF);
    box(&FM, 11, 44, 7, 20, LEFT, "", c, C_PANEL);
    box(&FM, 18, 44, 188, 20, LEFT, lbl, on ? c : GREY, C_PANEL);
    char p[8] = {0}, *q = p;
    if (cnt) { q = apl(q, cur); *q++ = '/'; q = apl(q, cnt); *q = 0; }
    box(FSMALL, 206, 44, 56, 20, RIGHT, p, GREY, C_PANEL);
    rect(262, 44, 8, 20, C_PANEL); rect(310, 44, 4, 20, C_PANEL); rect(270, 44, 40, 3, C_PANEL); rect(270, 61, 40, 3, C_PANEL);
    if (f == 7) rect(270, 47, 40, 14, C_PANEL); else chip(270, 47, 40, 14, on ? "ON" : "OFF", on, c);
    rect(11, 64, 7, 41, C_PANEL);
    if (f >= 2 && f <= 7) {                                          /* a large dial next to the value */
        box(FAUTO, 18, 64, 226, 41, LEFT, val, on ? WHITE : GREY, C_PANEL);
        rect(11, 105, 233, 16, C_PANEL); rect(300, 64, 14, 57, C_PANEL); rect(244, 120, 56, 1, C_PANEL);
        dial(244, 64, 56, *par_ptr(sel_knob_par()), 100, on ? c : GREY, C_PANEL);
    } else {
        if (f < F_FX) {                                              /* amp or cab: small, between the one before and the one after it */
            const uint32_t amp = f == 0, n = amp ? n_amp : f == 1 ? n_cab : n_cab + 1u, i = f == 8 ? cab_r : blk[amp ? B_AMP : B_CAB].type;
            for (uint32_t k = 0; k < 2; k++) {
                const uint32_t j = n ? (i + (k ? 1u : n - 1u)) % n : 0;
                const char *s = n < 2u || i >= n || (k && n == 2u) ? "" : amp ? amp_name(j) : f == 1 ? cab_name(j) : j ? cab_name(j - 1u) : "Same as left";
                box(FSMALL, 18, k ? 104 : 64, 296, 17, LEFT, s, GREY, C_PANEL);
            }
            box(FAUTO, 18, 81, 296, 23, LEFT, val, on ? WHITE : GREY, C_PANEL);
            rect(11, 105, 7, 16, C_PANEL);
            return;
        }
        uint32_t nw;
        {                                             /* name, and the picture of the sound in the space that is left */
            const Blk *k = &blk[field_blk(f)];
            nw = text_w(&FL, val) + 12u;
            if (nw > 236u) nw = 236u;
            pic(f - F_FX, type_known(field_blk(f)) ? k->type : 0, k->p, 18u + nw, 66, 288u - nw, 36, on ? c : C_OFF, C_PANEL);
            rect(18u + nw, 64, 288u - nw, 2, C_PANEL); rect(18u + nw, 102, 288u - nw, 3, C_PANEL); rect(306, 64, 8, 41, C_PANEL);
        }
        box(FAUTO, 18, 64, nw, 41, LEFT, val, on ? WHITE : GREY, C_PANEL);
        char s[44], *w = s;
        {
            for (uint32_t j = 0; j < 3; j++) {
                uint32_t n; if (!fx_list(f - F_FX, j, &n)) { w = ap(w, fx_par(f - F_FX, j)); *w++ = ' '; }        /* names speak for themselves */
                w = fx_val(w, f - F_FX, j);
                if (j < 2) w = ap(w, "   ");
            }
        }
        *w = 0;
        rect(11, 105, 7, 16, C_PANEL);
        box(FSMALL, 18, 105, 296, 16, LEFT, s, GREY, C_PANEL);
    }
}
/* One field in the overview; the selected one has a white border */
static void draw_cell(uint32_t f) {
    const uint32_t on = field_on(f), sel = f == sel_par && !REST();
    const uint16_t c = field_col(f), b = sel ? WHITE : BLACK;
    if (f == 0 || f == 1 || f == 8) {
        if (REST()) return;
        const uint32_t x = f == 0 ? 6 : (f == 1 ? 126 : 222), w = f == 0 ? 118 : f == 1 ? 94 : 92;
        char s[28], *o = s;
        if (f) { *o++ = f == 1 ? 'L' : 'R'; *o++ = ' '; }
        o = ap(o, f == 0 ? amp_name(blk[B_AMP].type) : f == 1 ? cab_name(blk[B_CAB].type) : cab_r ? cab_name(cab_r - 1) : "= left"); *o = 0;
        frame(x, 123, w, 19, b);
        rect(x + 1, 124, 4, 17, on ? c : C_OFF);
        rect(x + 5, 124, 3, 17, C_PANEL);
        box(FSMALL, x + 8, 124, w - 9, 17, LEFT, s, on ? WHITE : GREY, C_PANEL);
    } else if (f < F_FX) {
        const uint32_t i = f - 2, x = 6 + i * 51 + (i > 4 ? 1 : 0), w = i > 3 ? 52 : 51;
        char s[8]; *knob_str(f - 2, s) = 0;
        frame(x, 144, w, 38, b);
        box(FSMALL, x + 1, 145, w - 2, 14, MID, knob_lbl[f - 2], on ? c : GREY, C_PANEL);
        rect(x + 1, 159, 2, 22, C_PANEL); dial(x + 3, 159, 22, *par_ptr(knob_par[f - 2]), 100, on ? c : GREY, C_PANEL);
        box(FSMALL, x + 25, 159, w - 26, 22, MID, s, on ? WHITE : GREY, C_PANEL);
    } else {
        const uint32_t x = 6 + (f - F_FX) * 62;
        const Blk *k = &blk[field_blk(f)];
        frame(x, 183, 60, 36, b);                                    /* a little pedal: name in its colour, below what it does */
        box(FSMALL, x + 1, 184, 58, 14, MID, fx_lbl[f - F_FX], on ? BLACK : GREY, on ? c : C_PANEL);
        rect(x + 1, 198, 58, 1, C_PANEL); rect(x + 1, 217, 58, 1, C_PANEL); rect(x + 1, 199, 2, 18, C_PANEL); rect(x + 57, 199, 2, 18, C_PANEL);
        pic(f - F_FX, type_known(field_blk(f)) ? k->type : 0, k->p, x + 3, 199, 54, 18, on ? c : C_OFF, C_PANEL);
    }
}
static void draw_field(uint32_t f) { NOT_DBG(); draw_cell(f); if (f == sel_par) draw_focus(); }
static void draw_amp(void) { draw_field(0); }
static void draw_cab(void) { draw_field(1); draw_field(8); }
static void draw_gate(void) { draw_field(3); }
static void draw_knob_val(uint32_t k) { draw_field(k + 2); }
static void draw_amp_params(void) { for (uint32_t f = 2; f <= 7; f++) draw_field(f); }
static void draw_fx(void) { for (uint32_t f = F_FX; f < N_VP; f++) draw_field(f); }
static void sel_move(int sl) {
    const uint32_t old = sel_par;
    int32_t pos = 0;
    for (int32_t i = 0; i < N_VP; i++) if (sel_order[i] == sel_par) pos = i;
    pos = (pos + sl) % N_VP;
    if (pos < 0) pos += N_VP;
    sel_par = sel_order[pos];
    NOT_DBG();
    draw_cell(old); draw_cell(sel_par); draw_focus(); draw_status();
}

/* Between the edit view and the view at rest: only the upper part and the frame of the selected field change */
static void draw_top(void) {
    if (MODAL()) return;
    rect(6, 2, 308, 141, BLACK);
    big_force = 1; draw_preset();
    for (uint32_t f = 0; f < N_VP; f++) if (f < 2 || f == 8 || f == sel_par) draw_cell(f);
    draw_focus(); draw_status();
}

static uint8_t d_load = 254;
static void draw_load(void) {                                       /* only when it gets tight; otherwise in the debug view */
    NOT_DBG();
    static uint32_t hot;
    if (m_load > 127 || m_load < 80) hot = 0;
    else if (m_load >= 92 && !hot) { hot = 1; show_msg("The DSP is almost at its limit", AMBER); }
    d_load = m_load;
}
static uint8_t d_in = 255, d_out = 255, d_fl = 255;
static void draw_meter_v(uint32_t x, uint32_t f) {                  /* level at the edge of the display: 35 steps of 5 px, the top ones red */
    const uint32_t g = f > 33 ? 33 : f;
    rect(x, 44, 3, (35 - f) * 5, C_OFF); rect(x, 44 + (35 - f) * 5, 3, (f - g) * 5, RED); rect(x, 219 - g * 5, 3, g * 5, GREEN);
}
static void meters_draw(uint32_t force) {                           /* input left, output right */
    NOT_DBG();
    const uint8_t fi = (uint8_t)(((uint32_t)m_in * 35u + 63u) / 127u), fo = (uint8_t)(((uint32_t)m_out * 35u + 63u) / 127u), fl = m_fl & 0x0Cu;
    if (force || fi != d_in) { d_in = fi; draw_meter_v(PAD, fi); }
    if (force || fo != d_out) { d_out = fo; draw_meter_v(320 - PAD - 3, fo); }
    if (force || fl != d_fl) { d_fl = fl; draw_status(); }
    if (m_load != d_load) draw_load();
}
static void draw_all(void) {
    if (scr) { scr_draw(); return; }
    fill_rect(0, 0, 320, 240, BLACK);
    big_force = 1;
    draw_preset();
    if (BIG_ON()) return;
    for (uint32_t i = 0; i < N_VP; i++) draw_cell(i);
    draw_focus();
    draw_status();
    meters_draw(1);
}
static void ui_back(void) { d_in = d_out = d_fl = 255; draw_all(); }

/* Title line of the screens below */
static void title(const char *s, uint16_t c) {
    rect(2, 2, 5, 22, c); rect(7, 2, 8, 22, C_PANEL);
    box(&FM, 15, 2, 209, 22, LEFT, s, c, C_PANEL);
}
static void title_right(const char *s, uint16_t fg, uint16_t bg) { box(FSMALL, 224, 2, 94, 22, MID, s, fg, bg); }

/* ---- effects screen ---- */
static uint32_t fx_f;                                               /* selected field: block * 4 + (0 type, 1..3 value) */
static void fx_strip(void) {
    for (uint32_t e = 0; e < N_FX; e++) {
        const uint32_t on = blk[fx_blk[e]].on, x = 3 + e * 63;
        box(FSMALL, x, 2, 62, 22, MID, fx_lbl[e], on ? BLACK : GREY, on ? fx_col[e] : C_PANEL);
        rect(x, 26, 62, 3, e == fx_f / 4u ? WHITE : BLACK);
    }
}
static void fx_pic(void) {                                          /* what it does to the sound, over the whole width */
    const uint32_t e = fx_f / 4u; const Blk *k = &blk[fx_blk[e]];
    frame(4, 79, 312, 52, C_PANEL); frame(5, 80, 310, 50, C_PANEL);
    pic(e, type_known(fx_blk[e]) ? k->type : 0, k->p, 6, 81, 308, 48, k->on ? fx_col[e] : C_OFF, C_PANEL);
}
static void fx_field(uint32_t j) {                                  /* 0 type, 1..3 values of the current block */
    const uint32_t e = fx_f / 4u;
    const Blk *k = &blk[fx_blk[e]];
    const uint16_t c = k->on ? fx_col[e] : GREY, b = j == fx_f % 4u ? WHITE : C_OFF;
    char s[12], *o = s;
    if (j == 0) {
        char q[8], *w = q; w = apl(w, k->type + 1u); *w++ = '/'; w = apl(w, fx_types(e)); *w = 0;
        frame(4, 32, 312, 44, b);
        rect(5, 33, 8, 42, C_PANEL); box(FAUTO, 13, 33, 248, 42, LEFT, type_known(fx_blk[e]) ? fx_type[e][k->type] : "Update the DSP", k->on ? WHITE : GREY, C_PANEL);
        box(FSMALL, 261, 33, 48, 20, RIGHT, q, GREY, C_PANEL); rect(261, 53, 6, 22, C_PANEL); chip(267, 54, 42, 16, k->on ? "ON" : "OFF", k->on, fx_col[e]);
        rect(267, 53, 42, 1, C_PANEL); rect(267, 70, 42, 5, C_PANEL); rect(309, 33, 6, 42, C_PANEL);
        fx_pic();
    } else {
        const uint32_t x = 4 + (j - 1) * 105, v = k->p[j - 1];
        frame(x, 134, 102, 64, b);
        box(FAUTO, x + 1, 135, 100, 21, MID, fx_par(e, j - 1), c, C_PANEL);
        o = fx_val(o, e, j - 1); *o = 0;
        rect(x + 1, 156, 3, 41, C_PANEL); dial(x + 4, 156, 38, v - fx_min(e, j - 1), fx_max(e, j - 1) - fx_min(e, j - 1), c, C_PANEL); rect(x + 4, 194, 38, 3, C_PANEL);
        box(FAUTO, x + 42, 156, 59, 41, MID, s, k->on ? WHITE : GREY, C_PANEL);
        if (j < 3) fx_pic();
    }
}
static void fx_draw(void) { fx_strip(); for (uint32_t j = 0; j < 4; j++) if (j != 1 && j != 2) fx_field(j); fx_field(1); fx_field(2); }
static void fx_open(uint32_t f) { fx_f = f; scr = SCR_FX; draw_all(); }

/* ---- drums screen ---- */
static uint32_t dr_sel = 1, dr_beat = 9;                            /* 0 tempo, 1 pattern, 2 level; beat shown */
static const char *const dr_name[N_PATTERNS] = {"Metronome", "Rock", "Hard Rock", "Blues Shuffle", "Metal", "Funk", "Ballad", "Punk"};
static void drum_lamps(void) { for (uint32_t k = 0; k < 4; k++) rect(160 + k * 40, 28, 38, 46, k == dr_beat ? (k ? C_DRUM : WHITE) : C_OFF); }
static void drum_beat(uint32_t was) {                               /* another beat: only what changes */
    drum_lamps();
    if (was < 4u) pic_beat(dr_pat, was, 0, 4 + was * 78, 126, C_DRUM);
    if (dr_beat < 4u) pic_beat(dr_pat, dr_beat, 1, 4 + dr_beat * 78, 126, C_DRUM);
}
static void drum_state(void) { title_right(dr_on ? "PLAYING" : "STOPPED", dr_on ? BLACK : GREY, dr_on ? C_DRUM : C_PANEL); }
static void drum_field(uint32_t j) {
    char s[16], *o = s;
    const uint16_t b = j == dr_sel ? WHITE : C_OFF;
    if (j == 0) {
        o = apl(o, dr_bpm); *o = 0;
        frame(2, 28, 152, 46, b);
        box(&FXL, 3, 29, 98, 44, MID, s, WHITE, C_PANEL);
        box(&FM, 101, 29, 52, 44, LEFT, "BPM", C_DRUM, C_PANEL);
    } else if (j == 1) {
        o = apl(o, dr_pat + 1); o = ap(o, "/8"); *o = 0;
        frame(2, 78, 316, 96, b);                                    /* name, below it one bar: cymbals, snare, kick */
        box(FSMALL, 3, 79, 40, 43, MID, s, GREY, C_PANEL);
        box(FAUTO, 43, 79, 274, 43, LEFT, dr_name[dr_pat], WHITE, C_PANEL);
        rect(3, 122, 314, 4, C_PANEL); rect(3, 171, 314, 2, C_PANEL); rect(3, 126, 1, 45, C_PANEL); rect(316, 126, 1, 45, C_PANEL);
        for (uint32_t q = 0; q < 4u; q++) pic_beat(dr_pat, q, q == dr_beat, 4 + q * 78, 126, C_DRUM);
    } else {
        o = apl(o, dr_lvl); *o = 0;
        frame(2, 178, 316, 24, b);
        box(FSMALL, 3, 179, 60, 22, MID, "LEVEL", C_DRUM, C_PANEL);
        rect(63, 179, 200, 6, C_PANEL); rect(63, 195, 200, 6, C_PANEL);
        bar(63, 185, 200, 10, dr_lvl, 100, C_DRUM);
        box(&FM, 263, 179, 54, 22, MID, s, WHITE, C_PANEL);
    }
}
static void drum_draw(void) {
    title("DRUMS", C_DRUM); drum_state(); drum_lamps();
    for (uint32_t j = 0; j < 3; j++) drum_field(j);
}

/* ---- looper screen: the two boxes at the bottom are the two footswitches ---- */
#define LP_UNDO_MS 900u              /* hold the left footswitch: undo / redo */
#define LP_CLEAR_MS 2500u            /* hold it while stopped: clear */
static uint32_t lp_hold;             /* 0 = not holding, otherwise share of the clear time, 1..100 */
static const char *lp_word(void) {
    static const char *const w[6] = {"Not available", "Empty", "Recording", "Playing", "Overdub", "Stopped"};
    return w[lp_state];
}
static uint16_t lp_col(void) { return lp_state == 2 ? RED : lp_state == 3 ? GREEN : lp_state == 4 ? AMBER : GREY; }
static char *tenths(char *o, uint32_t t) { o = apl(o, t / 10u); *o++ = '.'; *o++ = (char)('0' + t % 10u); return o; }
static uint32_t lp_len_now(void) {                                  /* 0.1 s; while recording the time since the start */
    if (lp_state != 2) return lp_state < 2 ? 0 : lp_len;
    const uint32_t t = (uint32_t)(g_ms - lp_t0) / 100u;
    return t > 800u ? 800u : t;
}
static uint32_t lp_pos_now(void) { return lp_state == 2 ? lp_len_now() : (lp_state == 3 || lp_state == 4 ? lp_pos * lp_len / 128u : 0); }
static void loop_time(void) {
    char s[24], *o = s;
    const uint32_t len = lp_len_now(), pos = lp_pos_now();
    if (lp_state >= 2) { o = tenths(o, pos); o = ap(o, " / "); o = lp_state == 2 ? ap(o, "80") : tenths(o, len); o = ap(o, " s"); }
    else o = ap(o, lp_state ? "Up to 80 seconds" : dsp_ok() ? "Memory test failed" : "Needs DSP v0.5");
    *o = 0;
    box(&FL, 0, 70, 320, 30, MID, s, lp_state ? WHITE : GREY, BLACK);
    bar(4, 102, 312, 18, pos, lp_state == 2 ? 800 : (len ? len : 1), lp_col());
}
static void loop_foot(void) {
    static const char *const r[6] = {"-", "RECORD", "PLAY", "OVERDUB", "PLAY", "PLAY"};
    const uint32_t act = lp_state >= 2;
    const char *h = lp_state == 5 ? "hold: clear" : lp_state < 3 ? "" : (lp_flags & 1u) ? "hold: undo" : (lp_flags & 2u) ? "hold: redo" : "";
    box(FSMALL, 4, 126, 154, 18, MID, "LEFT", GREY, C_PANEL);
    if (lp_hold) box(&FL, 4, 144, 154, 30, MID, "CLEAR ...", RED, C_PANEL);
    else box(&FL, 4, 144, 154, 30, MID, act && lp_state != 5 ? "STOP" : "-", act && lp_state != 5 ? WHITE : GREY, C_PANEL);
    if (lp_hold) { rect(4, 174, 154, 6, C_PANEL); rect(4, 188, 154, 6, C_PANEL); rect(4, 180, 6, 8, C_PANEL); rect(152, 180, 6, 8, C_PANEL); bar(10, 180, 142, 8, lp_hold, 100, RED); }
    else box(FSMALL, 4, 174, 154, 20, MID, h, C_EQ, C_PANEL);
    box(FSMALL, 162, 126, 154, 18, MID, "RIGHT", GREY, C_PANEL);
    box(&FL, 162, 144, 154, 30, MID, r[lp_state], lp_state == 1 || lp_state == 3 ? (lp_state == 1 ? RED : AMBER) : lp_state ? GREEN : GREY, C_PANEL);
    box(FSMALL, 162, 174, 154, 20, MID, lp_state == 2 || lp_state == 4 ? "ends the recording" : "", GREY, C_PANEL);
}
static void loop_level(void) {
    char s[12], *o = s; o = ap(o, "LEVEL "); o = apl(o, lp_lvl); *o = 0;
    title_right(s, WHITE, C_PANEL);
}
static void loop_draw(void) {
    title("LOOPER", GREEN); loop_level();
    box(&FXL, 0, 27, 320, 42, MID, lp_word(), lp_state == 1 ? WHITE : lp_col(), BLACK);
    loop_time(); loop_foot();
}
static void loop_event(void) {                                      /* state or flags changed */
    if (scr == SCR_LOOP && !(dbg || stm || brw || ned)) { loop_draw(); draw_status(); }
    else draw_preset();
}

static void scr_draw(void) {                                        /* the open one of the three screens, completely */
    fill_rect(0, 0, 320, 240, BLACK);
    if (scr == SCR_FX) { fx_draw(); box(FSMALL, 2, 200, 316, 18, MID, "TOP: change  LOW: next  TAP: delay time", GREY, BLACK); }
    else if (scr == SCR_DRUM) { drum_draw(); box(FSMALL, 2, 204, 316, 16, MID, "FEET: LEFT tap tempo   RIGHT start/stop", GREY, BLACK); }
    else if (scr == SCR_LEARN) ln_draw();
    else if (scr == SCR_GRP) { gr_draw(); return; }
    else { loop_draw(); box(FSMALL, 2, 199, 316, 18, MID, "TOP: level  TAP: undo  PLAY: as RIGHT", GREY, BLACK); }
    draw_status();
}
static uint32_t dr_changed;                                         /* pattern, tempo, drum or looper level not stored yet */
static void scr_open(uint32_t s) { ovl_until = msg_until = 0; lp_hold = 0; scr = s; draw_all(); }
static void scr_close(void) {
    if (scr == SCR_LEARN) ln_leave();
    scr = SCR_MAIN; lp_hold = 0;
    if (dr_changed) { if (presets_commit()) show_msg("Save failed", RED); }
    ui_back();
}

/* ---- lists of models and IRs ---- */
#define BRW_ROWS 8
static uint32_t brw_n(void) { return brw_kind ? n_cab : n_amp; }
static uint32_t brw_act(void) { return brw_kind == 2 ? (cab_r ? cab_r - 1 : 0xFFFFu) : (brw_kind ? blk[B_CAB].type : blk[B_AMP].type); }
static const char *brw_name(uint32_t i) { return brw_kind ? cab_name(i) : amp_name(i); }
static void brw_draw(void) {
    const uint16_t c = brw_kind ? C_CAB : C_AMP;
    title(brw_kind == 2 ? "CAB RIGHT" : (brw_kind ? "CAB LEFT" : "AMP MODELS"), c);
    char s[8], *o = s; o = apl(o, brw_cur + 1); *o++ = '/'; o = apl(o, brw_n()); *o = 0;
    title_right(s, GREY, C_PANEL);
    rect(2, 24, 316, 4, BLACK);
    const uint32_t act = brw_act(), n = brw_n();
    for (uint32_t r = 0; r < BRW_ROWS; r++) {
        const uint32_t i = brw_top + r, y = 28 + r * 24, cur = i == brw_cur, use = i < n;
        const uint16_t bg = !use ? BLACK : cur ? c : BLACK, fg = cur ? BLACK : WHITE;
        box(FSMALL, 2, y, 20, 24, MID, use && i == act ? "*" : "", cur ? BLACK : c, bg);
        box(FAUTO, 22, y, 296, 24, LEFT, use ? brw_name(i) : "", fg, bg);
    }
    bottom("TOP: select, press: load   LOW: back", GREY, BLACK);
}
static void brw_open(uint32_t kind) {
    brw_kind = kind;
    const uint32_t n = brw_n();
    if (!n) { show_msg(kind ? "No IR in memory" : "No model in memory", RED); return; }
    brw_cur = kind == 2 ? (cab_r ? cab_r - 1 : blk[B_CAB].type) : (kind ? blk[B_CAB].type : blk[B_AMP].type);
    if (brw_cur >= n) brw_cur = 0;
    brw_top = brw_cur >= BRW_ROWS ? brw_cur - BRW_ROWS + 1 : 0;
    brw = 1;
    brw_draw();
}
static void brw_close(uint32_t apply) {
    uint32_t changed = 0;
    brw = 0;
    if (apply) {
        const uint32_t bi = brw_kind ? B_CAB : B_AMP;
        if (brw_kind == 2) { if (cab_r != brw_cur + 1) { cab_r = brw_cur + 1; send_cab_r(); changed = 1; } }
        else if (blk[bi].type != brw_cur) { blk[bi].type = (uint8_t)brw_cur; send_type(bi); changed = 1; }
    }
    if (changed) preset_dirty = 1;
    ui_back();
}
static void brw_step(int steps) {
    const int32_t n = (int32_t)brw_n();
    if (!n) return;
    int32_t c = ((int32_t)brw_cur + steps) % n;
    if (c < 0) c += n;
    brw_cur = (uint32_t)c;
    if (brw_cur < brw_top) brw_top = brw_cur;
    if (brw_cur >= brw_top + BRW_ROWS) brw_top = brw_cur - BRW_ROWS + 1;
    brw_draw();
}

#include "groups.h"

/* ---- name editor (SAVE) ---- */
static const char ned_cs[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.+#/()&!";
#define NED_N ((int32_t)sizeof ned_cs - 1)
static int32_t ned_idx(void) { for (int32_t i = 0; i < NED_N; i++) if (ned_cs[i] == ned_buf[ned_pos]) return i; return 0; }
static void ned_char(uint32_t i) {
    const char c[2] = {ned_buf[i], 0};
    const uint32_t cur = i == ned_pos;
    box(&FM, 8 + i * 19, 88, 18, 28, MID, c, cur ? BLACK : WHITE, cur ? AMBER : C_PANEL);
}
static void ned_strip(void) {                                       /* neighbours of the current character */
    const int32_t k = ned_idx();
    for (int32_t d = -4; d <= 4; d++) {
        const char c[2] = {ned_cs[(k + d + NED_N) % NED_N], 0};
        box(d ? &FL : &FXL, (uint32_t)(142 + d * 35), 126, 34, 44, MID, c, d ? GREY : BLACK, d ? BLACK : AMBER);
    }
}
static void ned_preview(void) {
    char nm[17]; uint32_t n = 0;
    for (uint32_t i = 0; i < 16; i++) { nm[i] = ned_buf[i]; if (nm[i] != ' ') n = i + 1; }
    nm[n] = 0;
    box(FAUTO, 0, 32, 320, 46, MID, nm, WHITE, BLACK);
}
static void ned_draw(void) {
    fill_rect(0, 0, 320, 240, BLACK);
    title(ned_kind == NED_GROUP ? "GROUP NAME" : ned_kind == NED_NEW ? "NEW PRESET" : "SAVE PRESET", AMBER);
    char b[12], *o = b; if (ned_kind != NED_GROUP) { o = ap(o, "PRESET "); o = apl(o, (ned_kind == NED_NEW ? grp_find(NO_GRP, 0) : cur_preset) + 1); } *o = 0;
    title_right(b, WHITE, C_PANEL);
    ned_preview();
    for (uint32_t i = 0; i < 16; i++) ned_char(i);
    ned_strip();
    box(FSMALL, 0, 180, 320, 18, MID, "TOP: character     LOW: position", GREY, BLACK);
    box(FSMALL, 0, 200, 320, 18, MID, ned_kind == NED_GROUP ? "PRESS TOP or SAVE: store the name" : "PRESS TOP or SAVE: store name and sound", GREEN, BLACK);
    bottom("PRESS LOW: back without saving", GREY, BLACK);
}
static void ned_open(uint32_t kind) {
    const char *s = kind == NED_GROUP ? grp_name[gr_g] : presets[cur_preset].name;
    for (uint32_t i = 0; i < 16; i++) { const char c = s[i]; ned_buf[i] = (c >= 32 && c < 127) ? c : ' '; }
    ned_pos = 0; ned = 1; ned_kind = kind;
    ned_draw();
}
static void ned_close(uint32_t save) {
    if (save && ned_kind == NED_GROUP) {
        uint32_t blank = 1;
        for (uint32_t i = 0; i < 16; i++) if (ned_buf[i] != ' ') blank = 0;
        if (blank) { bottom("A group needs a name", BLACK, AMBER); return; }
        grp_set_name(gr_g, ned_buf);
        ned = 0; gr_at(GR_LIST, gr_line(gr_g));
        const int r = presets_commit();
        ui_back(); show_msg(r ? "Save failed" : "Group saved", r ? RED : GREEN);
        return;
    }
    ned = 0;
    if (save && ned_kind == NED_NEW) {                              /* the sound that plays becomes a new preset of the group; the old one stays as it was */
        const uint32_t i = grp_find(NO_GRP, 0);
        if (i != NO_GRP) { cur_preset = i; preset_grp[i] = (uint8_t)gr_g; scr = SCR_MAIN; }
    }
    if (save) {
        for (uint32_t i = 0; i < 16; i++) presets[cur_preset].name[i] = ned_buf[i];
    }
    ui_back();
    if (save) { preset_save_current(); if (ned_kind == NED_NEW) midi_pc_out(); }
}
static void ned_step(int steps) {
    int32_t k = (ned_idx() + steps) % NED_N;
    if (k < 0) k += NED_N;
    ned_buf[ned_pos] = ned_cs[k];
    ned_char(ned_pos); ned_strip(); ned_preview();
}
static void ned_move(int steps) {
    const uint32_t old = ned_pos;
    int32_t c = ((int32_t)ned_pos + steps) % 16;
    if (c < 0) c += 16;
    ned_pos = (uint32_t)c;
    ned_char(old); ned_char(ned_pos); ned_strip();
}

/* ---- debug view: everything as text ---- */
static char *ap_ver(char *o) { o = apl(o, FW_VMAJOR); *o++ = '.'; return apl(o, FW_VMINOR); }
static void debug_draw(void) {
    char b[48], *o;
    o = b; o = ap(o, "DEBUG  GD32 v"); o = ap_ver(o); o = ap(o, "  SYSTEM = menu"); *o = 0; line(0, b, GREEN);
    o = b; o = ap(o, "RT "); o = ap(o, rt_ok ? "OK" : "wait"); o = ap(o, "  hs "); o = apn(o, hs_tries == 0xFFFFu ? 0 : hs_tries, 2);
    o = ap(o, "  tx "); o = apn(o, tx_frames % 100000u, 5); *o = 0; line(2, b, rt_ok ? GREEN : AMBER);
    const uint32_t di = 60u - (uint32_t)m_in * 60u / 127u, dO = 60u - (uint32_t)m_out * 60u / 127u;
    o = b; o = ap(o, "IN -"); o = apn(o, di, 2); o = ap(o, " dB  OUT -"); o = apn(o, dO, 2); o = ap(o, " dB"); *o = 0; line(3, b, WHITE);
    o = b; o = ap(o, "flags "); o = apn(o, m_fl & 15u, 2); o = ap(o, (m_fl & 1u) ? " gate open" : " gate closed");
    o = ap(o, (m_fl & 2u) ? " CLIP" : ""); *o = 0; line(4, b, WHITE);
    o = b; o = ap(o, "Model "); o = ap(o, (m_fl & 4u) ? "active" : "none"); o = ap(o, "  Pack "); o = ap(o, (m_fl & 8u) ? "ok" : "missing");
    o = ap(o, "  n "); o = apn(o, n_amp, 2); o = ap(o, "/"); o = apn(o, n_cab, 2); *o = 0; line(5, b, WHITE);
    o = b; o = ap(o, "rx "); o = apn(o, rx_bytes % 100000u, 5); o = ap(o, " E5 "); o = apn(o, rx_e5 % 100000u, 5);
    o = ap(o, " err "); o = apn(o, (rx_ore + rx_fe + rx_ne) % 1000u, 3); o = ap(o, " hs+"); o = apn(o, rx_rehs % 100u, 2); *o = 0; line(6, b, WHITE);
    o = b; o = ap(o, "Pedal "); o = ap(o, ped_mode || ped_fx() ? "on " : "off"); o = ap(o, " raw "); o = apn(o, ped_raw, 4);
    o = ap(o, " min "); o = apn(o, ped_min > 4095u ? 0 : ped_min, 4); o = ap(o, " max "); o = apn(o, ped_max, 4); *o = 0; line(7, b, AMBER);
    o = b; o = ap(o, "Pedal value "); o = apn(o, ped_val * 100u / 4095u, 3); o = ap(o, "%  Vol "); o = apn(o, master_val, 3); o = ap(o, " r"); o = apn(o, master_raw, 4); *o = 0; line(8, b, AMBER);
    o = b; o = ap(o, "Looper state "); o = apl(o, lp_state); o = ap(o, " flags "); o = apl(o, lp_flags); o = ap(o, " len "); o = apl(o, lp_len); *o = 0; line(9, b, WHITE);
    o = b; o = ap(o, "Preset "); o = apn(o, cur_preset + 1, 2); o = ap(o, preset_dirty ? " modified" : " saved   ");
    o = ap(o, "  MIDI channel "); o = apn(o, midi_ch + 1, 2); *o = 0; line(10, b, WHITE);
    o = b; o = ap(o, "Preset flash "); o = ap(o, store_base ? "ok" : "missing"); o = ap(o, "  Seq "); o = apn(o, store_seq % 10000u, 4); *o = 0; line(11, b, WHITE);
    o = b; o = ap(o, "USB rst"); o = apn(o, g_usb.resets % 1000, 3); o = ap(o, " set"); o = apn(o, g_usb.setups % 1000, 3);
    o = ap(o, " cfg"); o = apn(o, g_usb.configured % 100, 2); o = ap(o, " sx"); o = apn(o, g_usb.sysex_rx % 1000, 3);
    o = ap(o, " e"); o = apn(o, g_usb.errors % 100, 2); *o = 0; line(13, b, g_usb.configured ? GREEN : AMBER);
}

/* ---- tuner (dbg == 2): the DSP sends E7 hz_hi hz_lo conf (0.1 Hz); the output is silent meanwhile (FB 88) ---- */
static uint32_t tun_hz10, tun_conf, tun_ms, tun_valid_ms;
static int32_t tun_c10;                                             /* smoothed deviation in 0.1 cent */
static int tun_note = -1; static uint16_t tun_col; static int32_t tun_pos = 9999;
#include "tun_calc.h"
#include "tun_girl.h"
static void tun_scale(int32_t pos, uint16_t col) {                  /* -50..+50 cent, needle at pos (pixel, 236 = in tune), in one pass */
    set_window(158, 160, 156, 44);
    for (int32_t y = 0; y < 44; y++) {
        for (int32_t x = 158; x < 314; x++) {
            const int32_t d = x - 236, a = d < 0 ? -d : d;
            uint16_t c = BLACK;
            if (pos != 9999 && x >= pos - 4 && x <= pos + 4) c = col;
            else if (a <= 1) c = WHITE;
            else if (a <= 6 && y >= 12 && y < 32) c = C_OFF;        /* the zone that counts as in tune */
            else if (a % 14 == 0 && y >= 8 && y < 36) c = GREY;
            else if (y >= 21 && y < 23) c = C_OFF;
            data((uint8_t)(c >> 8)); data((uint8_t)c);
        }
    }
}
static void tun_show(int n) {
    const int32_t c = tun_c10;
    const uint32_t good = n >= 0 && c >= -40 && c <= 40;
    const uint16_t col = good ? GREEN : (n >= 0 ? AMBER : GREY);
    if (n != tun_note || col != tun_col) {
        static const char *const nm[12] = {"C", "C", "D", "D", "E", "F", "F", "G", "G", "A", "A", "B"};
        const uint32_t j = n < 0 ? 0 : (uint32_t)n % 12u, oct = n < 0 ? 0 : (uint32_t)n / 12u;
        const char d[2] = {(char)('0' + (oct > 9 ? 9 : oct)), 0};
        tun_note = n; tun_col = col;
        box(&FXXL, 158, 30, 100, 100, MID, n < 0 ? "-" : nm[j], col, BLACK);
        box(&FXL, 262, 30, 50, 50, LEFT, n >= 0 && ((0x54Au >> j) & 1u) ? "#" : "", col, BLACK);
        box(&FXL, 262, 80, 50, 50, LEFT, n >= 0 ? d : "", GREY, BLACK);
        tun_pos = 9998;
    }
    int32_t pos = 9999;
    if (n >= 0) { const int32_t cc = c > 500 ? 500 : (c < -500 ? -500 : c); pos = 236 + cc * 7 / 50; }
    if (pos != tun_pos) {
        tun_pos = pos; tun_scale(pos, col);
        box(&FM, 158, 132, 156, 24, MID, n < 0 ? "" : good ? "OK" : c > 0 ? "HIGH" : "LOW", good ? GREEN : AMBER, BLACK);
    }
    char b[12] = "", *o = b;
    if (n >= 0) { o = tenths(o, tun_hz10); o = ap(o, " Hz"); *o = 0; }
    box(FSMALL, 158, 204, 156, 14, MID, b, GREY, BLACK);
}
static void tun_open(void) {
    dbg = 2; tun_note = -2; tun_col = 0; tun_pos = 9998; tun_ms = 0; tun_valid_ms = g_ms; tun_c10 = 0; tg_open();
    fill_rect(0, 0, 320, 240, BLACK);
    title("TUNER", GREEN); title_right("MUTED", GREY, C_PANEL);
    bottom("Any switch, button or knob: back", GREY, BLACK);
    send_frame(0xFB, 0x88, 1);                                      /* DSP: tuner on, output silent */
    tun_show(-1);
}
static void tun_close(void) {
    send_frame(0xFB, 0x88, 0);
    dbg = 0; tun_note = -1;
    ui_back();
}
static void tun_service(void) {
    static uint32_t last, girl;
    if (tg_y < TG_H) tg_slice();
    else if ((uint32_t)(g_ms - girl) >= TG_MS) { girl = g_ms; tg_step(tun_note, tun_c10, tun_col == GREEN); }
    if ((uint32_t)(g_ms - last) < 50u) return;
    last = g_ms;
    if (tun_ms && (uint32_t)(g_ms - tun_ms) < 600u && tun_conf >= 20u && tun_hz10 >= 164u && tun_hz10 < 14000u) {
        int32_t c; const int n = tun_calc(tun_hz10, &c);
        if (n >= 0) {
            tun_c10 = (n == tun_note) ? (tun_c10 * 2 + c) / 3 : c;   /* same note: smooth */
            tun_valid_ms = g_ms; tun_show(n);
            return;
        }
    }
    if (tun_note != -1 && (uint32_t)(g_ms - tun_valid_ms) > 600u) tun_show(-1);   /* note gone: hold briefly, then "-" */
}

/* ---- settings (SYSTEM) ---- */
#define N_SET 19
#define STM_ROWS 8u
static const uint8_t stm_ord[N_SET] = {17, 18, 16, 4, 5, 6, 10, 14, 15, 13, 11, 12, 9, 0, 1, 2, 3, 7, 8};   /* order of the lines: pedal first */
static uint32_t stm_top;
static void stm_draw(void) {
    char b[24], *o;
    static const char *const lbl[N_SET] = {"MIDI channel", "MIDI send preset", "MIDI receive preset", "MIDI controllers", "Pedal (this preset)", "Pedal controls",
        "Recalibrate pedal", "Cab simulation", "Debug view", "Tuner", "Input level", "Drums", "Looper", "Effects",
        "Hiss filter", "Hiss threshold", "Learn guitar", "Groups", "FX only, no amp"};
    if (stm_sel < stm_top) stm_top = stm_sel;
    if (stm_sel >= stm_top + STM_ROWS) stm_top = stm_sel - STM_ROWS + 1u;
    title("SETTINGS", C_EQ);
    o = b; o = apl(o, stm_sel + 1); *o++ = '/'; o = apl(o, N_SET); *o = 0; title_right(b, GREY, C_PANEL);
    rect(2, 24, 316, 4, BLACK);
    for (uint32_t r = 0; r < STM_ROWS; r++) {
        const uint32_t i = stm_ord[stm_top + r], cur = stm_top + r == stm_sel, y = 28 + r * 22;
        o = b;
        if (i == 0) { if (midi_ch >= 16) o = ap(o, "Omni"); else o = apl(o, midi_ch + 1); }
        else if (i == 1) o = ap(o, (set_flags & SF_NO_SEND) ? "Off" : "On");
        else if (i == 2) o = ap(o, (set_flags & SF_NO_RECV) ? "Off" : "On");
        else if (i == 3) o = ap(o, (set_flags & SF_NO_CC) ? "Off" : "On");
        else if (i == 4) o = ap(o, ped_mode || ped_fx() ? "On" : "Off");
        else if (i == 5) o = ap(o, ped_fx() == 1u ? "Foot Wah" : ped_fx() ? "Whammy" : ped_tgt ? "Input" : "Output");
        else if (i == 7) o = ap(o, blk[B_CAB].on ? "On" : "Off");
        else if (i == 10) { if (in_trim) *o++ = in_trim < 0 ? '-' : '+'; o = apl(o, (uint32_t)(in_trim < 0 ? -in_trim : in_trim)); o = ap(o, " dB"); }
        else if (i == 14) { if (!dsp_new()) o = ap(o, "--"); else if (hiss_st) { o = apl(o, hiss_st); *o++ = '%'; } else o = ap(o, "Off"); }
        else if (i == 15) { if (!dsp_new()) o = ap(o, "--"); else { const int32_t t = hiss_thr; if (t) *o++ = t < 0 ? '-' : '+'; o = apl(o, (uint32_t)(t < 0 ? -t : t)); o = ap(o, " dB"); } }
        else if (i == 18) o = ap(o, fx_only() ? "On" : "Off");
        else o = ap(o, i == 6 ? "Press" : ">");
        *o = 0;
        const uint16_t bg = cur ? C_EQ : BLACK;
        rect(2, y, 8, 22, bg);
        box(&FM, 10, y, 212, 22, LEFT, lbl[i], cur ? BLACK : WHITE, bg);
        box(&FM, 222, y, 88, 22, RIGHT, b, cur ? BLACK : C_EQ, bg);
        rect(310, y, 8, 22, bg);
    }
    char v[40]; o = v; o = ap(o, "Pedal UI v"); o = ap_ver(o); o = ap(o, "    DSP ");
    if (rt_ver_ok) { *o++ = 'v'; o = apl(o, rt_vmaj); *o++ = '.'; o = apl(o, rt_vmin); } else o = ap(o, "--");
    *o = 0;
    box(FSMALL, 0, 204, 320, 16, MID, v, GREY, BLACK);
    bottom("TOP: change, press: do  LOW press: back", GREY, BLACK);
}
static void stm_open(void) { if (scr) { if (scr == SCR_LEARN) ln_leave();  scr = SCR_MAIN; lp_hold = 0; } stm = 1; stm_draw(); }
static void stm_close(void) {
    stm = 0; dbg = 0;
    if (set_changed || dr_changed) { const int r = presets_commit(); show_msg(r == 0 ? "Settings saved" : "Save failed", r == 0 ? GREEN : RED); }
    if (ped_edit && preset_dirty) show_msg("Press SAVE to keep it in this preset", AMBER);
    ped_edit = 0;
    ui_back();
}
static void stm_change(int steps, uint32_t press) {
    switch (stm_ord[stm_sel]) {
    case 0: { int32_t c = ((int32_t)midi_ch + steps) % 17; if (c < 0) c += 17; midi_ch = (uint32_t)c; set_changed = 1; break; }
    case 1: if (steps || press) { set_flags ^= SF_NO_SEND; set_changed = 1; } break;
    case 2: if (steps || press) { set_flags ^= SF_NO_RECV; set_changed = 1; } break;
    case 3: if (steps || press) { set_flags ^= SF_NO_CC; set_changed = 1; } break;
    case 4: case 5:
        if (!steps && !press) break;
        if (ped_fx()) { bottom("The FX block uses the pedal here", BLACK, AMBER); return; }
        if (stm_ord[stm_sel] == 5) { ped_edit = 1; ped_tgt ^= 1u; send_frame(0xFB, 0x87, ped_tgt); mark_dirty(); break; }
        { ped_set_mode(!ped_mode); mark_dirty(); ped_edit = 1; } break;
    case 6: if (press) { ped_reset(); bottom("Now move the pedal from heel to toe", BLACK, GREEN); return; } break;
    case 7: if (steps || press) { blk[B_CAB].on ^= 1u; cab_sync(); send_type(B_CAB); leds_update(); } break;
    case 10: {
        int32_t t = in_trim + steps;
        if (press) t = 0;                                               /* press = back to 0 dB */
        t = t < -IN_TRIM_MAX ? -IN_TRIM_MAX : (t > IN_TRIM_MAX ? IN_TRIM_MAX : t);
        if (t != in_trim) { in_trim = t; send_in_trim(); set_changed = 1; }
        break;
    }
    case 14: case 15: {
        if (!steps && !press) break;
        if (!dsp_new()) { bottom(MSG_DSP15, BLACK, AMBER); return; }
        if (stm_ord[stm_sel] == 14) { const int32_t t = press ? (hiss_st ? 0 : 50) : (int32_t)hiss_st + steps * 5; hiss_set(0, (uint32_t)(t < 0 ? 0 : t > 100 ? 100 : t)); }       /* press = off and on */
        else { const int32_t t = press ? 0 : hiss_thr + steps; hiss_set(1, (uint32_t)((t < -HISS_THR ? -HISS_THR : t > HISS_THR ? HISS_THR : t) + HISS_THR)); }
        break;
    }
    case 16: if (press) { stm = 0; scr_open(SCR_LEARN); return; } break;
    case 17: if (press) { stm = 0; gr_open(GR_LIST); return; } break;
    case 18: if (steps || press) fx_only_set(!fx_only()); break;
    case 9: if (press) { stm = 0; tun_open(); return; } break;
    case 8: if (press) { stm = 0; dbg = 1; fill_rect(0, 0, 320, 240, BLACK); debug_draw(); return; } break;
    case 11: if (press) { stm = 0; scr_open(SCR_DRUM); return; } break;
    case 12: if (press) { stm = 0; scr_open(SCR_LOOP); return; } break;
    case 13: if (press) { stm = 0; fx_open(0); return; } break;
    }
    stm_draw();
}
static void sys_press(void) {                                   /* SYSTEM: menu open/close, from the debug view back to the menu */
    if (dbg == 2) tun_close();
    else if (dbg) { dbg = 0; stm_open(); }
    else if (stm) stm_close();
    else stm_open();
}
#include "learn.h"
