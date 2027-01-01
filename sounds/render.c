/* Plays one sound through the pedal's real signal chain (firmware/src/chain.c) on the PC. Built and run by render.py.
 * stdin (int32 / float32): amp cab eq stereo gate drums-pattern(-1 off) bpm drum-level pedal(0..100, -1 = up and down every 4 s) | trim gain bass mid treble presence out thr release depth |
 * 5 x (on type p0 p1 p2) | 1871 weights | 560 + 560 IR taps | n (multiple of 32) | n samples. stdout: n stereo float32 frames. */
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include <math.h>
#include "chain.h"
#include "drums.h"
#include "effects.h"
static void get(void *p, size_t n) { if (fread(p, 4, n, stdin) != n) exit(3); }
int main(void)
{
#ifdef _WIN32
    _setmode(0, _O_BINARY); _setmode(1, _O_BINARY);
#endif
    static int32_t s[9], fx[25], n; static float v[10], w[1871], ir[2][560], z[32], l[32], r[32];
    get(s, 9); get(v, 10); get(fx, 25); get(w, 1871); get(ir, 1120); get(&n, 1);
    float *x = malloc((size_t)n * 4); get(x, (size_t)n);
    chain_init(); chain_load_ir48(0, ir[0], 560); chain_load_ir48(1, ir[1], 560); chain_set_model(w, v[0]);
    chain_params_t p; chain_get_params(&p);
    p.amp_on = s[0]; p.cab_on = s[1]; p.ir_slot = 0; p.ir_slot_r = s[3] ? 1 : -1; p.gate_on = p.hiss_on = s[4]; p.in_trim_db = 0; p.in_gain_db = v[1];
    p.bass_db = s[2] ? v[2] : 0; p.mid_db = s[2] ? v[3] : 0; p.treble_db = s[2] ? v[4] : 0; p.presence_db = s[2] ? v[5] : 0;
    p.out_db = v[6]; p.master_db = 0; p.gate_thr_db = v[7]; p.gate_rel_ms = v[8]; p.gate_depth_db = v[9]; chain_set_params(&p);
    for (int b = 0; b < 5; b++) effects_set(b, fx[5 * b], fx[5 * b + 1], fx[5 * b + 2], fx[5 * b + 3], fx[5 * b + 4]);
    effects_tempo(s[6]);
    effects_pedal(s[8] < 0 ? 0 : s[8] / 100.0f);
    for (int i = 0; i < 750; i++) chain_process(z, l, r, 32);                                  /* half a second to settle */
    if (s[5] >= 0) { drums_set_pattern(s[5]); drums_set_tempo(s[6]); drums_set_level(s[7]); drums_set_on(1); }
    for (int32_t i = 0; i < n; i += 32) { if (s[8] < 0 && i % 960 == 0) effects_pedal(0.5f - 0.5f * cosf(6.2831853f * (float)i / 192000.0f)); chain_process(x + i, l, r, 32); for (int k = 0; k < 32; k++) { fwrite(l + k, 4, 1, stdout); fwrite(r + k, 4, 1, stdout); } }
    return 0;
}
