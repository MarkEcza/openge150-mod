/* Converter clock: nothing changes while a SAI gate is open, a stuck PLL does not hang the start, and the guard tells "dead" from "busy". */
#include <stdio.h>
#include <string.h>
#include "mockreg.h"
#include "audioclk.h"
static int fails; static uint32_t cyc, pll, gate = 0xFFFFFFFFu, num, den, misc = 0xFFFFFFFFu, mux, d1, d2, other; static int lock = 1, open_writes; static uint32_t seen[6];
static void ok(int c, const char *t) { printf("%s %s\n", c ? "ok  " : "FAIL", t); fails += !c; }
/* every access is seen before it happens: a register whose value differs from the last access was written in between */
static void watch(void)
{
    const uint32_t v[6] = { pll & 0x7FFFFFFFu, num, den, mux, d1, d2 };
    if (memcmp(v, seen, sizeof v)) { if (gate & 0x3C0000u) open_writes++; memcpy(seen, v, sizeof v); }
}
void *mock_reg(uint32_t a)
{
    watch();
    if (a == 0xE0001004u) { cyc += 100; return &cyc; }
    if (a == 0x400D8070u) { if (lock && (pll & 1u << 13) && !(pll & 1u << 12)) pll |= 1u << 31; else pll &= ~(1u << 31); return &pll; }
    if (a == 0x400D8080u) return &num;
    if (a == 0x400D8090u) return &den;
    if (a == 0x400D8170u) return &misc;
    if (a == 0x400FC07Cu) return &gate;
    if (a == 0x400FC01Cu) return &mux;
    if (a == 0x400FC028u) return &d1;
    if (a == 0x400FC02Cu) return &d2;
    printf("FAIL unexpected register %08X\n", (unsigned)a); fails++; return &other;
}
int main(void)
{
    ok(audio_clock(32, 768, 1000) && open_writes == 0, "cold start: every change with closed gates");
    ok((pll & 0x7FFFFFFFu) == (1u << 13 | 2u << 19 | 32u) && num == 768 && den == 1000, "PLL4 786.432 MHz, bypass and power-down off");
    ok((mux >> 10 & 15u) == 10u && (d1 & 0x1FFu) == 63u && (d2 & 0x1FFu) == 59u && !(misc & (1u << 15 | 1u << 23)), "SAI1 = PLL4 / 64, SAI2 = PLL4 / 60");
    ok(gate == 0xFFFFFFFFu, "gates open again, the others untouched");
    ok(audio_clock(32, 768, 1000) && open_writes == 0 && gate == 0xFFFFFFFFu, "a second time, clock already running");
    lock = 0; const uint32_t t = cyc; ok(!audio_clock(32, 768, 1000) && cyc - t < 12000000u, "a PLL that never locks: reported after 10 ms, no hang"); lock = 1;
    uint32_t now = 4000000000u, f = 0; int d = 0;
    for (int i = 0; i < 100000; i++) { now += 30000; if (i % 7 == 0) f += 8; d += audio_dead(f, now); } ok(d == 0, "running converters: never dead, also when the counter wraps");
    for (int i = 0; i < 100; i++) { now += 240000000u; d += audio_dead(f, now); } ok(d == 0, "100 flash erases of 0.4 s without a sample: not dead");
    f++; audio_dead(f, now); int n = 0; while (!audio_dead(f, now += 30000)) n++; ok(n > 5900 && n < 6100, "no sample for 0.3 s: dead");
    n = 0; while (!audio_dead(f, now += 30000)) n++; ok(n > 5900 && n < 6100, "still nothing 0.3 s later: dead again");
    for (int i = 0; i < 300; i++) audio_count_restart(); ok(audio_restarts() == 255, "restart counter stops at 255");
    puts(fails ? "FAILED" : "audioclk: all ok"); return fails != 0;
}
