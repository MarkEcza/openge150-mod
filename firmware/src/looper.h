#pragma once
#include <stdint.h>
/* Looper: stereo, 16 bit, 48 kHz, one undo level (contract: docs/EFFECTS_LOOPER.md). The sound lives in the SDRAM. */
#define LOOPER_MAX_FRAMES (80u * 48000u)
#define LOOPER_MEM_BYTES (2u * 4u * LOOPER_MAX_FRAMES)   /* two complete versions of the loop: 30.72 MB */
enum { LOOPER_NONE, LOOPER_EMPTY, LOOPER_REC, LOOPER_PLAY, LOOPER_DUB, LOOPER_STOP };
enum { LOOPER_MAIN = 1, LOOPER_HALT, LOOPER_UNDO, LOOPER_CLEAR };
typedef struct { uint8_t state, flags; uint32_t pos, len; } looper_status_t;  /* frames; flags: 1 undo, 2 redo possible */

/* main context */
void looper_init(volatile uint32_t *mem);         /* tested memory of LOOPER_MEM_BYTES; before this call the looper is "not available" */
void looper_action(unsigned action);              /* LOOPER_MAIN .. LOOPER_CLEAR, takes effect at the next audio block */
void looper_set_level(unsigned pct);              /* playback level 0..100 */
void looper_get(looper_status_t *s);

/* Audio context, n <= 32. out = what goes to the output (playback is added), in * rec = signal to record, gain = MASTER knob, linear.
 * Returns 0 when nothing was added: the buffers were not touched. The sum is not limited here. */
int looper_mix(float *l, float *r, const float *in_l, const float *in_r, int n, float rec, float gain);
