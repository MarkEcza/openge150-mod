/* Crash guard: the note survives the restart, the count goes up, four restarts in a row end the watchdog, and an update gets its time. */
#include <stdio.h>
#include <string.h>
#define GUARD_HOST 1
#include "guard_host.c"
static int fails; static uint32_t note[4], srsr, srsr_w, cyc, step, cfsr, aircr, iser, other; static uint16_t wcr, wsr, wicr; static uint8_t ipr; static int feeds;
static void ok(int c, const char *t) { printf("%s %s\n", c ? "ok  " : "FAIL", t); fails += !c; }
void *mock_reg(uint32_t a)
{
    if (a >= 0x400F8028u && a < 0x400F8038u) return &note[(a - 0x400F8028u) / 4];
    if (a == 0x400F8008u) return &srsr;
    if (a == 0xE0001004u) { cyc += step; return &cyc; }
    if (a == 0xE000ED28u) return &cfsr;
    if (a == 0xE000ED0Cu) return &aircr;
    if (a == 0x400B8000u) return &wcr;
    if (a == 0x400B8002u) { feeds++; return &wsr; }
    if (a == 0x400B8006u) return &wicr;
    if (a == 0xE000E400u + 92) return &ipr;
    if (a == 0xE000E100u + 8) return &iser;
    printf("FAIL unexpected register %08X\n", (unsigned)a); fails++; return &other;
}
static void reset(void) { wcr = 0x30; wicr = 4; iser = 0; aircr = 0; feeds = 0; ipr = 0xFF; }
static uint32_t le(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
int main(void)
{
    uint8_t r[GUARD_REPORT]; (void)srsr_w;
    for (int i = 0; i < 4; i++) note[i] = 0;
    reset(); srsr = 1; guard_init(); guard_report(r);
    ok(r[0] == 0 && r[1] == 0 && le(r + 14) == 1, "after power-on: no restarts noted, reset cause kept");
    ok(wcr == 0x0F34 && wicr == 0xC008 && iser == 1u << 28 && ipr == 0 && wsr == 0xAAAA && feeds == 2, "watchdog 8 s, warning 4 s before, above every other interrupt");
    /* the stack frame is on the PC stack here, so its address is not one of the chip: pc and lr stay 0 and nothing is read */
    const uint32_t frame[8] = { 0 }; cfsr = 0x8200;
    guard_note(frame, 1); guard_report(r); ok(aircr == 0x05FA0004u && r[0] == 1 && r[1] == 1 && le(r + 2) == 0 && le(r + 10) == 0x8200, "a fault: noted, restart; a stack pointer outside the memory is not used");
    reset(); cfsr = 0; guard_init(); guard_report(r); ok(r[0] == 1 && r[1] == 1 && le(r + 10) == 0x8200 && wcr == 0x0F34, "the note is still there after the restart");
    step = 300000000u; for (int i = 0; i < 50; i++) guard_feed(); ok((note[0] & 0xF000u) == 0 && (note[0] & 0xFFu) == 1, "20 s without trouble end a row, the count stays"); step = 0;
    for (int i = 0; i < 4; i++) { guard_note(frame, 2); reset(); guard_init(); ok((iser != 0) == (i < 3), i < 3 ? "restart in a row: watchdog on" : "fourth one: watchdog stays off"); }
    guard_report(r); ok(r[0] == 5 && r[1] == 2, "five in all, the last one a standstill");
    for (int i = 0; i < 300; i++) guard_note(frame, 1);
    guard_report(r); ok(r[0] == 255 && (note[0] >> 12 & 15u) == 15u && note[0] >> 16 == 0x4F47u, "the counters stop at their end");
    reset(); wcr = 0x0F34; guard_long(); ok(wcr == 0xFF34 && feeds == 2, "before an update: 128 s, still running");
    printf(fails ? "%d FAILED\n" : "all guard tests ok\n", fails); return fails != 0;
}
