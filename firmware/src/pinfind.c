/* Pin finder (test build only, -DPINFIND=1): every unused pin of the RT1052 keeps sending its own number, so that a probe wire on an
 * ESP32 (tools/pinfinder) finds where it comes out on the board. Sound, effects and the update over USB work as usual.
 *
 * No pin is ever switched to output: the level comes only from the pull resistors inside the chip (22 k up, 100 k down), at most
 * 0.15 mA. So neither a wrong touch nor a chip on the other side can be damaged. At the start each pin is pulled up and down three
 * times; a pin that does not follow is held by something on the board and is left alone from then on. */
#if PINFIND
#include "rt1052.h"
#include "pinfind.h"
#include "pinfind_proto.h"
#ifndef RAMFUNC
#define RAMFUNC __attribute__((section(".ramfunc")))
#define RAMDATA __attribute__((section(".data")))                   /* reading flash would hold up the audio (no data cache) */
#endif
#define PULL_UP 0x1F000u                                            /* hysteresis, pull enabled, 22 k up */
#define PULL_DN 0x13000u                                            /* hysteresis, pull enabled, 100 k down */
#define PAD_REST 0x10B0u                                            /* as the normal firmware leaves it */
typedef struct { uint8_t pad, port, bit; } Pin;                     /* pad index of rt1052.h, GPIO number, bit */
#define AD0(n) {PAD_AD_B0(n), 1, (n)}
#define AD1(n) {PAD_AD_B1(n), 1, 16 + (n)}
#define SD0(n) {106 + (n), 3, 12 + (n)}
RAMDATA static Pin pin[PF_PINS] = {                                 /* order of pf_name[] */
    AD0(12), AD0(13), AD0(2), AD0(3), AD1(2), AD1(3), AD1(6), AD1(7), AD1(10), AD1(11),
    SD0(4), SD0(5), SD0(0), SD0(1), SD0(2), SD0(3), AD0(5), AD0(4), AD0(8), AD0(9), AD0(10),
};
#define GPIO(port) (GPIO1_BASE + 0x4000u * ((port) - 1u))
#define GPIO_PSR 0x08

static uint32_t s_free, s_test, s_tick, s_low;                           /* s_test: 0..11 = trying the pins, then 12 */
static uint8_t s_msg[PF_PINS][PF_LEN];

uint32_t pinfind_free(void) { return s_test >= 12u ? s_free : 0; }

RAMFUNC void SysTick_Handler(void) {
    if (s_test < 12u) {                                             /* 3 x: up, look one bit time later, down, look */
        const uint32_t up = !(s_test & 2u), look = s_test & 1u;
        for (uint32_t i = 0; i < PF_PINS; i++) {
            if (!look) REG32(IOMUX_PAD(pin[i].pad)) = up ? PULL_UP : PULL_DN;
            else if ((REG32(GPIO(pin[i].port) + GPIO_PSR) >> pin[i].bit & 1u) != up) s_free &= ~(1u << i);
        }
        if (++s_test < 12u) return;
        for (uint32_t i = 0; i < PF_PINS; i++) { pf_make(s_msg[i], i + 1u, s_free); REG32(IOMUX_PAD(pin[i].pad)) = s_free >> i & 1u ? PULL_UP : PAD_REST; }
        s_low = 0; s_tick = PF_LEN * 10u;                                /* begin with the rest */
        return;
    }
    for (uint32_t i = 0; i < PF_PINS; i++) {
        const uint32_t low = (s_free >> i & 1u) & !pf_level(s_msg[i], s_tick);
        if (low != (s_low >> i & 1u)) { s_low ^= 1u << i; REG32(IOMUX_PAD(pin[i].pad)) = low ? PULL_DN : PULL_UP; }
    }
    if (++s_tick >= PF_TICKS) s_tick = 0;
}

void pinfind_init(void) {
    for (uint32_t i = 0; i < PF_PINS; i++) {
        REG32(GPIO(pin[i].port) + GPIO_GDIR) &= ~(1u << pin[i].bit);                /* input, before the pad is given to the GPIO */
        REG32(IOMUX_MUX(pin[i].pad)) = 5;
    }
    s_free = (1u << PF_PINS) - 1u; s_test = 0;
    REG32(0xE000ED20) = (REG32(0xE000ED20) & 0x00FFFFFFu) | 0x10000000u;            /* SysTick before the audio: even bit lengths */
    REG32(0xE000E014) = 600000000u / PF_BAUD - 1u; REG32(0xE000E018) = 0; REG32(0xE000E010) = 7;
}
#endif
