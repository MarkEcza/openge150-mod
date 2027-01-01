#pragma once
#include <stdbool.h>
/* The five effect blocks of a preset (contract: docs/EFFECTS_LOOPER.md). FX and DRIVE sit before the amp (mono), MOD, DELAY and
 * REVERB after the cab (stereo). A block that is off costs nothing and does not touch the signal. */
#define EFFECTS_BLOCKS 5
enum { EFF_FX, EFF_DRIVE, EFF_MOD, EFF_DELAY, EFF_REVERB };

void effects_init(void);                         /* before the audio starts */
/* main context: values are clamped, staged and picked up as one set at the start of the next audio block */
void effects_set(int block, bool on, unsigned type, unsigned p0, unsigned p1, unsigned p2);
void effects_pedal(float pos);                   /* main context: expression pedal, 0 heel .. 1 toe, for foot wah and whammy */

void effects_tempo(unsigned bpm);                /* main context: tempo of the arpeggios and the slicer, the same as that of the drums */

/* audio context, n == 32 */
void effects_clock(float beat);                  /* before effects_pre: position of the running drums in beats (0 .. 8), < 0 = no drums, own clock */
void effects_pre(float *x, int n);               /* FX, DRIVE; also takes over new settings: call it once per block */
int  effects_post_active(void);                  /* 0: effects_post would do nothing */
void effects_post(float *l, float *r, int n);    /* MOD, DELAY, REVERB */
