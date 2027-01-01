/* Groups of presets, like folders ("Song X", "Fuzz", "Covers"): the screen that lists them and their presets. Included by ui.h only.
 * Both footswitches or a long press on EXP open it. Inside a group the footswitches only step through the presets of that group. */
#pragma once

static uint32_t grp_used(uint32_t g);
static uint32_t grp_find(uint32_t g, uint32_t nth);
static uint32_t grp_count(uint32_t g, uint32_t upto);
static uint32_t grp_step(uint32_t i, int32_t d);
static void grp_set_name(uint32_t g, const char *s);
static void preset_select(uint32_t i);
static void midi_pc_out(void);

#define GR_ROWS 8u
enum { GR_LIST, GR_IN, GR_MOVE };                                   /* the groups, the presets of one group, where to move a preset */
static uint32_t gr_lv, gr_cur, gr_top, gr_g, gr_mv;

static void txt16(char *o, const char *s) { uint32_t n = 0; for (uint32_t k = 0; k < 16; k++) { o[k] = s[k]; if (s[k] && s[k] != ' ') n = k + 1; } o[n] = 0; }
static void grp_text(uint32_t g, char *o) { if (g < N_GROUPS) txt16(o, grp_name[g]); else *ap(o, "No group") = 0; }
static uint32_t gr_groups(void) { uint32_t n = 0; for (uint32_t g = 0; g < N_GROUPS; g++) n += grp_used(g); return n; }
static uint32_t gr_nth(uint32_t n) { for (uint32_t g = 0; g < N_GROUPS; g++) if (grp_used(g) && !n--) return g; return NO_GRP; }     /* group in line n */
static uint32_t gr_line(uint32_t g) { uint32_t n = 0; for (uint32_t k = 0; k < g && k < N_GROUPS; k++) n += grp_used(k); return grp_used(g) ? n : 0; }
static uint32_t gr_items(void) { return gr_lv == GR_IN ? grp_count(gr_g, n_slots) : gr_groups(); }
/* the last line: make something new, if there is room */
static uint32_t gr_n(void) { return gr_items() + (n_slots > N_OLD && ((gr_lv == GR_LIST && gr_groups() < N_GROUPS) || (gr_lv == GR_IN && grp_find(NO_GRP, 0) != NO_GRP)) ? 1u : 0u); }
static const char *gr_hint(void) {
    if (gr_lv == GR_MOVE) return "PRESS TOP: move it here   PRESS LOW: back";
    if (gr_cur >= gr_items()) return "PRESS TOP: new   PRESS LOW: back";
    return gr_lv == GR_IN ? "PRESS TOP: play   PRESS LOW: back" : "PRESS TOP: open   BOTH FEET: play";
}
static void gr_draw(void) {
    char b[20], *o;
    if (gr_lv == GR_LIST) title("GROUPS", C_GRP);
    else if (gr_lv == GR_IN) { grp_text(gr_g, b); title(b, C_GRP); }
    else title("MOVE PRESET TO", AMBER);
    const uint32_t items = gr_items(), n = gr_n(), act = gr_lv == GR_LIST ? preset_grp[cur_preset] : gr_lv == GR_IN ? cur_preset : preset_grp[gr_mv];
    if (gr_cur >= n) gr_cur = n ? n - 1u : 0;
    if (gr_cur < gr_top) gr_top = gr_cur;
    if (gr_cur >= gr_top + GR_ROWS) gr_top = gr_cur - GR_ROWS + 1u;
    o = b; o = apl(o, items); o = ap(o, gr_lv == GR_IN ? (items == 1 ? " preset" : " presets") : items == 1 ? " group" : " groups"); *o = 0;
    title_right(b, GREY, C_PANEL);
    rect(2, 24, 316, 4, BLACK);
    for (uint32_t r = 0; r < GR_ROWS; r++) {
        const uint32_t i = gr_top + r, y = 28 + r * 24, cur = i == gr_cur && i < n, k = i >= items ? NO_GRP : gr_lv == GR_IN ? grp_find(gr_g, i) : gr_nth(i);
        const uint16_t c = gr_lv == GR_MOVE ? AMBER : C_GRP, bg = cur ? c : BLACK, fg = cur ? BLACK : WHITE;
        char t[28], m[6]; t[0] = m[0] = 0;
        if (k != NO_GRP) {
            if (gr_lv == GR_IN) { txt16(t, presets[k].name); if (!t[0]) *ap(t, "No name") = 0; } else grp_text(k, t);
            *apl(m, gr_lv == GR_IN ? k + 1u : grp_count(k, n_slots)) = 0;
        } else if (i < n) *ap(t, gr_lv == GR_IN ? "+ Save this sound here" : "+ New group") = 0;
        box(FSMALL, 2, y, 20, 24, MID, k != NO_GRP && k == act ? "*" : "", cur ? BLACK : c, bg);
        box(FAUTO, 22, y, 256, 24, LEFT, t, k == NO_GRP && !cur ? c : fg, bg);
        box(FSMALL, 278, y, 32, 24, RIGHT, m, cur ? BLACK : GREY, bg);
        rect(310, y, 8, 24, bg);
    }
    draw_status();
}
static void gr_at(uint32_t lv, uint32_t cur) { gr_lv = lv; gr_cur = cur; gr_top = 0; }
/* lv 0: the groups, on the one that plays; lv 1: the presets of group gr_g, on the one that plays */
static void gr_open(uint32_t lv) {
    if (lv == GR_IN) { const uint32_t n = grp_count(gr_g, n_slots); gr_at(GR_IN, preset_grp[cur_preset] == gr_g && n ? grp_count(gr_g, cur_preset) : 0); }
    else gr_at(GR_LIST, gr_line(preset_grp[cur_preset]));
    if (scr == SCR_GRP) scr_draw(); else scr_open(SCR_GRP);
}
static void gr_step(int32_t d) {
    const int32_t n = (int32_t)gr_n();
    if (!n) return;
    gr_cur = (uint32_t)((((int32_t)gr_cur + d) % n + n) % n);
    gr_draw();
}
static void gr_play(uint32_t i) {
    scr_close();
    if (i != cur_preset) { preset_select(i); midi_pc_out(); }
}
static void gr_back(void) {
    if (gr_lv == GR_LIST) { scr_close(); return; }
    const uint32_t mv = gr_lv == GR_MOVE;
    gr_at(mv ? GR_IN : GR_LIST, mv ? grp_count(gr_g, gr_mv) : gr_line(gr_g));
    scr_draw();
}
static void gr_press(void) {                                        /* top knob */
    const uint32_t neu = gr_cur >= gr_items();
    if (gr_cur >= gr_n()) return;
    if (gr_lv == GR_LIST) {
        if (neu) { uint32_t g = 0; while (g < N_GROUPS - 1u && grp_used(g)) g++; gr_g = g; ned_open(NED_GROUP); }
        else { gr_g = gr_nth(gr_cur); gr_open(GR_IN); }
    } else if (gr_lv == GR_IN) {
        if (neu) ned_open(NED_NEW); else gr_play(grp_find(gr_g, gr_cur));
    } else {
        const uint32_t g = gr_nth(gr_cur);
        uint32_t bad = 0;
        if (g != preset_grp[gr_mv]) { preset_grp[gr_mv] = (uint8_t)g; bad = (uint32_t)presets_commit(); }
        gr_g = g; gr_at(GR_IN, grp_count(g, gr_mv)); scr_draw();
        show_msg(bad ? "Save failed" : "Moved", bad ? RED : GREEN);
    }
}
static void gr_save(void) {                                         /* SAVE: rename the group, or move the preset */
    if (gr_lv == GR_MOVE || gr_cur >= gr_items()) return;
    if (n_slots == N_OLD) { show_msg("No memory for groups", RED); return; }
    if (gr_lv == GR_LIST) { gr_g = gr_nth(gr_cur); ned_open(NED_GROUP); }
    else { gr_mv = grp_find(gr_g, gr_cur); gr_at(GR_MOVE, gr_line(gr_g)); scr_draw(); }
}
static void gr_feet(void) {                                         /* both footswitches: open the list; there: play the first preset of the group, or the selected one */
    if (scr != SCR_GRP) { if (scr) scr_close(); gr_open(GR_LIST); return; }
    if (gr_lv == GR_MOVE || gr_cur >= gr_items()) { if (gr_lv != GR_MOVE) scr_close(); return; }
    if (gr_lv == GR_IN) { gr_play(grp_find(gr_g, gr_cur)); return; }
    const uint32_t g = gr_nth(gr_cur), i = grp_find(g, 0);
    if (i == NO_GRP) show_msg("This group is empty", AMBER);
    else gr_play(g == preset_grp[cur_preset] ? cur_preset : i);      /* the group that plays already: nothing changes */
}
static void preset_step(int32_t d) {                                /* footswitch: next preset of this group */
    const uint32_t i = grp_step(cur_preset, d);
    if (i == cur_preset) { show_msg("The only preset in this group", C_GRP); return; }
    preset_select(i); midi_pc_out();
}
static char *grp_where(char *o) {                                   /* "2/4": which one of the group; nothing for a free slot */
    const uint32_t g = preset_grp[cur_preset];
    if (g < N_GROUPS) { o = apl(o, grp_count(g, cur_preset) + 1u); *o++ = '/'; o = apl(o, grp_count(g, n_slots)); }
    *o = 0;
    return o;
}
static uint32_t grp_key(void) {                                     /* changes when the lines about the group have to be drawn again */
    const uint32_t g = preset_grp[cur_preset];
    uint32_t k = g | (grp_count(g, cur_preset) + 1u) << 8 | grp_count(g, n_slots) << 16;
    for (uint32_t i = 0; g < N_GROUPS && i < 16; i++) k = k * 31u + (uint8_t)grp_name[g][i];
    return k;
}
