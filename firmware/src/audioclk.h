#pragma once
#include <stdbool.h>
#include <stdint.h>
/* Clock of the converters, and a guard that notices when they stand still.
 * Seen on 31.12.2026: after the restart that ends an update over USB (0.8 -> 0.11) the converters gave not one sample until the pedal was switched off and on.
 * Cause not proven. Suspected: clock sources and dividers were changed while the clock ran into them, so this is now done with the SAI gates closed. */
bool audio_clock(uint32_t div, uint32_t num, uint32_t den);        /* PLL4 = 24 MHz * (div + num / den), SAI1 = PLL4 / 64, SAI2 = PLL4 / 60. false: PLL4 does not lock */
bool audio_dead(uint32_t frames, uint32_t now);                    /* call in the main loop with the SAI1 frame counter and CYCCNT: true after 0.3 s without a new frame */
void audio_count_restart(void);
uint8_t audio_restarts(void);                                      /* since power-on or reset, for the INFO frame; stops at 255 */
