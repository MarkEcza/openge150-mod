#pragma once
/* Drum machine: synthesised voices and a sample-accurate step sequencer (contract: docs/DRUMS.md).
 * Setters: main context, clamped, staged and picked up as one set at the start of the next audio block. */
#define DRUMS_PATTERNS 8
#define DRUMS_BPM_MIN 40
#define DRUMS_BPM_MAX 240

void drums_init(void);                           /* before the audio starts */
void drums_set_on(unsigned on);                  /* 0 -> 1 starts at beat 1; 1 while already running changes nothing */
void drums_set_pattern(unsigned p);              /* 0..7 */
void drums_set_tempo(unsigned bpm);              /* 40..240 */
void drums_set_level(unsigned pct);              /* 0..100, 0 = silent */

int drums_beat(float *beat);                     /* audio context: 1 while running; position at the start of the next block, 0 .. 8 beats */
/* Audio context, n <= 32: adds the drums to both channels. gain = MASTER knob, linear; 0 = muted (tuner).
 * Returns 0 when the drums are idle: the buffers were not touched, not even by adding zero.
 * The sum is not limited here; the caller measures and limits it. */
int drums_mix(float *l, float *r, int n, float gain);
