#include "rt1052.h"
#include "guard.h"

/* SRC general purpose registers 3 .. 6: kept over a software reset, cleared at power-on. 1, 2, 9 and 10 belong to the boot ROM. */
#define NOTE(n) REG32(0x400F8028u + 4u * (n))
#define SRC_SRSR 0x400F8008u
#define MAGIC 0x4F470000u                                   /* NOTE(0) = magic | in a row << 12 | kind << 8 | restarts since power-on */
#define IRQ_WDOG1 92
#define WCR REG16(WDOG1_BASE + 0x0)
#define WSR REG16(WDOG1_BASE + 0x2)
#define WICR REG16(WDOG1_BASE + 0x6)
#define MANY 4u                                              /* so many restarts in a row: stop trying, as the firmware before did */
#ifdef GUARD_HOST
#define HALT() return
#define NORET
#else
#define HALT() for (;;) { }
#define NORET noreturn,
#endif
#define CALM 20u                                             /* seconds without trouble that end a row */

static uint32_t s_srsr, s_t, s_s; static uint8_t s_calm;

__attribute__((section(".ramfunc"), noinline, NORET used)) void guard_note(const uint32_t *sp, uint32_t kind)
{
    uint32_t a = NOTE(0); if ((a & 0xFFFF0000u) != MAGIC) a = MAGIC;
    uint32_t row = a >> 12 & 15u, n = a & 255u;
    if (row < 15u) row++;
    if (n < 255u) n++;
    NOTE(0) = MAGIC | row << 12 | kind << 8 | n;
    NOTE(1) = 0; NOTE(2) = 0; NOTE(3) = REG32(0xE000ED28u);
    if ((uint32_t)(uintptr_t)sp >= 0x20000000u && (uint32_t)(uintptr_t)sp <= 0x20050000u - 32u) { NOTE(1) = sp[6]; NOTE(2) = sp[5]; }
    __asm__ volatile("dsb");
    REG32(0xE000ED0Cu) = 0x05FA0004u;                        /* SYSRESETREQ */
    HALT();
}
#ifndef GUARD_HOST
__attribute__((naked, section(".ramfunc"))) void HardFault_Handler(void) { __asm__ volatile("mov r0, sp\n movs r1, #1\n b guard_note\n"); }
__attribute__((naked, section(".ramfunc"))) void WDOG1_IRQHandler(void)  { __asm__ volatile("mov r0, sp\n movs r1, #2\n b guard_note\n"); }
#endif

void guard_init(void)
{
    s_srsr = REG32(SRC_SRSR); REG32(SRC_SRSR) = s_srsr;      /* write 1 to clear */
    s_t = REG32(DWT_CYCCNT); s_s = 0; s_calm = 0;
    if ((NOTE(0) & 0xFFFF0000u) != MAGIC) NOTE(0) = MAGIC;
    if ((NOTE(0) >> 12 & 15u) >= MANY) return;               /* without the watchdog; a fault still restarts, which costs nothing more */
    REG8(NVIC_IPR(IRQ_WDOG1)) = 0;                           /* before everything else: the audio itself may be what hangs */
    REG32(NVIC_ISER(IRQ_WDOG1 / 32)) = 1u << (IRQ_WDOG1 % 32);
    WICR = 1u << 15 | 1u << 14 | 8u;                         /* interrupt 4 s before the time is up */
    WCR = 15u << 8 | 1u << 5 | 1u << 4 | 1u << 2;            /* 8 s, then the hardware resets on its own */
    guard_feed();
}

void guard_feed(void)
{
    WSR = 0x5555; WSR = 0xAAAA;
    const uint32_t now = REG32(DWT_CYCCNT);
    if (!s_calm && now - s_t >= 600000000u) { s_t = now; if (++s_s >= CALM) { s_calm = 1; NOTE(0) &= ~0xF000u; } }
}

void guard_long(void) { WCR = (uint16_t)(WCR | 0xFF00u); WSR = 0x5555; WSR = 0xAAAA; }

int guard_report(uint8_t *o)
{
    const uint32_t a = NOTE(0), v[4] = { NOTE(1), NOTE(2), NOTE(3), s_srsr };
    o[0] = (uint8_t)a; o[1] = (uint8_t)(a >> 8 & 15u);
    for (int i = 0; i < 16; i++) o[2 + i] = (uint8_t)(v[i >> 2] >> (8 * (i & 3)));
    return GUARD_REPORT;
}
