#pragma once
#include <stdint.h>
/* Crash guard. If the program runs into a fault, or the main loop stands still for 4 s, it notes the place and restarts the chip, so the sound comes back
 * by itself instead of staying away until the pedal is switched off. The note is kept in registers that survive this restart (not switching off). */
void guard_init(void);                 /* right before the main loop */
void guard_feed(void);                 /* in every turn of the main loop, and in anything that takes longer than a second */
void guard_long(void);                 /* before the firmware copies itself: 128 s, because that must never be cut short */
int  guard_report(uint8_t *o);         /* GUARD_REPORT bytes: restarts since power-on, kind (0 none, 1 fault, 2 standstill), then pc, lr, CFSR, reset cause (u32 each) */
#define GUARD_REPORT 18
