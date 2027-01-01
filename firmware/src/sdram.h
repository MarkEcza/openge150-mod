#pragma once
#include <stdint.h>
/* 32 MB SDRAM at 0x80000000, only used by the looper. Started from the main loop, in small steps, while audio and UART already run.
 * Nothing here waits without a limit. If anything fails, sdram_poll() reports it once and the memory stays closed (MPU: no access). */
#define SDRAM_BASE 0x80000000u
#define SDRAM_BYTES (32u * 1024u * 1024u)
enum { SDRAM_BUSY, SDRAM_READY, SDRAM_FAILED };
int sdram_poll(void);                             /* main loop: one short step (< 0.3 ms); the result is final */
const char *sdram_error(void);                    /* why it failed, for the debug log */
