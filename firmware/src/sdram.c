/* SDRAM start-up in C, because our boot header has no DCD on purpose (see boot_header.c).
 *
 * Source of every register value: NXP's own start-up table for the i.MX RT1050 evaluation board,
 * evkbimxrt1050_sdram_ini_dcd.c, "Copyright 2017 NXP", The Clear BSD License, from the MCUXpresso SDK; read in the public copy at
 * https://github.com/ErichStyger/mcuoneclipse, Examples/MCUXpresso/i.MX RT1050_EVK/MIMXRT1052_HelloWorld_xip/xip/.
 * NXP's J-Link script for the same board (evkbimxrt1050_sdram_init.jlinkscript) has the same clock, pad and timing values.
 * docs/HARDWARE.md: the original GE150 firmware starts its SDRAM with the table of that board.
 * Bit positions in CCM/CCM_ANALOG: NXP fsl_clock.h (mcux-sdk, MIMXRT1052) and Apache NuttX imxrt105x_ccm.h.
 * Check against the chip on the board (Nanya NT5SV16M16, -6K; data sheet REV 1.7, page 38: 8192 rows x 512 columns x 4 banks, 166 MHz at
 * CL 3, tRP/tRCD 16 ns, tRAS 36, tRC 54, tRRD 12, tWR 12 ns, 8192 refreshes in 64 ms), at 163.9 MHz = 6.1 ns:
 *   CR0 0xF31: 16 bit, burst 8, 9 column bits, CL 3
 *   CR1 0x652922 (cycles - 1): tRP 3, tRCD 3, refresh recovery 10 = 61 ns, tWR 3, tRAS 7 = 43 ns
 *   CR2 0x10920: refresh to refresh 10 = 61 ns, bank to bank 2 = 12.2 ns
 *   CR3 0x50210A08: prescaler 160 clocks, timer 34 -> 5 refreshes every 33 us = 6.6 us per row (allowed 7.8 us)
 *
 * Checked against everything else that runs (main.c, bridge.c, qspi.c):
 *   pins    SAI1, SAI2, LPUART5 and the GPIOs use AD_B0, AD_B1, B1 and SD_B1; only GPIO_EMC_00..39 are touched here.
 *   clocks  only PLL2 PFD2 and the SEMC fields of CBCDR change. Core, bus and IPG run from PLL1, the UART from PLL3, SAI from PLL4.
 *           The flash clock can be derived from SEMC or from PLL2 PFD2. The boot ROM chooses that, so it is checked at run time:
 *           if it is so, the SDRAM stays off, because changing the clock under the running program would crash it. */
#include "rt1052.h"
#include "sdram.h"

#ifndef OG_SDRAM
#define OG_SDRAM 1                                /* 0: never start it; the looper then reports "not available" */
#endif

#define CYCCNT      0xE0001004u
#define CCM_CDHIPR  (CCM_BASE + 0x48)
#define ANA_PFD_528 (ANA_BASE + 0x100)
#define SEMC        0x402F0000u
#define SEMC_INTR   (SEMC + 0x3C)
#define US(x)       ((x) * 600u)
#define MPU_CTRL 0xE000ED94u
#define MPU_RNR  0xE000ED98u
#define MPU_RBAR 0xE000ED9Cu
#define MPU_RASR 0xE000EDA0u
#define SCB_CCR  0xE000ED14u
#define SCB_CFSR 0xE000ED28u

static const char *s_err = "";
const char *sdram_error(void) { return s_err; }

#if !OG_SDRAM
int sdram_poll(void) { s_err = "switched off at compile time"; return SDRAM_FAILED; }
#else
static uint32_t now(void) { return REG32(CYCCNT); }
static void wait_us(uint32_t us) { const uint32_t t = now(); while (now() - t < US(us)) { } }
static int wait_clear(uint32_t reg, uint32_t mask)     /* at most 100 us */
{
    const uint32_t t = now();
    while (REG32(reg) & mask) if (now() - t > US(100)) return 0;
    return 1;
}

/* Attributes. Region 6: the whole external RAM area is closed, also for speculative reads of the core. Region 7 opens the 32 MB as
 * normal memory without cache (the data cache is off anyway), not executable. All other addresses keep the default map. */
static void mpu(int open)
{
    __asm__ volatile("cpsid i\n dsb");
    REG32(MPU_RNR) = 6; REG32(MPU_RBAR) = SDRAM_BASE; REG32(MPU_RASR) = (1u << 28) | (28u << 1) | 1u;                      /* 512 MB, no access */
    REG32(MPU_RNR) = 7; REG32(MPU_RBAR) = SDRAM_BASE;
    REG32(MPU_RASR) = open ? (1u << 28) | (3u << 24) | (1u << 19) | (24u << 1) | 1u : 0u;                                  /* 32 MB, TEX 1 C 0 B 0 */
    REG32(MPU_CTRL) = (1u << 2) | 1u;             /* on, default map for everything else */
    __asm__ volatile("dsb\n isb\n cpsie i");
}

static int clock_start(void)
{
    const uint32_t fsel = (REG32(CCM_CSCMR1) >> 29) & 3u;                       /* FLEXSPI_CLK_SEL: 0 SEMC, 1 PLL3, 2 PLL2 PFD2, 3 PLL3 PFD0 */
    if (fsel == 0u || fsel == 2u) { s_err = "flash clock depends on the SDRAM clock"; return 0; }
    if (!(REG32(ANA_PLL_SYS) & (1u << 31)) || (REG32(ANA_PLL_SYS) & (1u << 16))) { s_err = "PLL2 not running"; return 0; }
    /* PFD2 = 528 MHz * 18 / 29 = 327.7 MHz; the other three PFDs keep their settings. Stopped while the fraction changes. */
    __asm__ volatile("cpsid i");
    uint32_t p = REG32(ANA_PFD_528) | (1u << 23);
    REG32(ANA_PFD_528) = p;
    p = (p & ~(0x3Fu << 16)) | (29u << 16);
    REG32(ANA_PFD_528) = p;
    REG32(ANA_PFD_528) = p & ~(1u << 23);
    __asm__ volatile("cpsie i");
    wait_us(50);
    REG32(CCM_CCGR(3)) |= 3u << 4;                /* SEMC gate (CG2); main.c already opens all gates */
    /* SEMC root = PLL2 PFD2 / 2 = 163.9 MHz: source first (selected input, then the switch), divider last */
    REG32(CCM_CBCDR) &= ~(1u << 7);
    REG32(CCM_CBCDR) |= 1u << 6;
    if (!wait_clear(CCM_CDHIPR, 0x3Fu)) { s_err = "clock switch"; return 0; }
    REG32(CCM_CBCDR) = (REG32(CCM_CBCDR) & ~(7u << 16)) | (1u << 16);
    if (!wait_clear(CCM_CDHIPR, 1u)) { s_err = "clock divider"; return 0; }
    wait_us(10);
    return 1;
}
static void pads(void)
{
    for (int i = 0; i < 40; i++) {
        REG32(IOMUX_MUX(i)) = i == 39 ? 0x10u : 0u;                             /* EMC_39 = DQS, input path on */
        REG32(IOMUX_PAD(i)) = 0x000110F9u;
    }
}
static int command(uint32_t cmd)
{
    REG32(SEMC_INTR) = 3u;
    REG32(SEMC + 0x90) = SDRAM_BASE;
    REG32(SEMC + 0x9C) = 0xA55A0000u | cmd;
    const uint32_t t = now();
    while (!(REG32(SEMC_INTR) & 1u)) if (now() - t > US(100)) { s_err = "no answer to a command"; return 0; }
    const int bad = (REG32(SEMC_INTR) & 2u) != 0u;
    REG32(SEMC_INTR) = 3u;
    if (bad) s_err = "command refused";
    return !bad;
}
static int controller(void)
{
    REG32(SEMC + 0x00) = 0x10000004u;             /* MCR: on, DQS from the pad */
    REG32(SEMC + 0x08) = 0x00030524u;             /* BMCR0/1: queue weights */
    REG32(SEMC + 0x0C) = 0x06030524u;
    REG32(SEMC + 0x10) = SDRAM_BASE | 0x1Bu;      /* BR0: 32 MB, valid */
    REG32(SEMC + 0x04) = 0x000079A8u;             /* IOCR */
    REG32(SEMC + 0x40) = 0x00000F31u;             /* SDRAMCR0..3 */
    REG32(SEMC + 0x44) = 0x00652922u;
    REG32(SEMC + 0x48) = 0x00010920u;
    REG32(SEMC + 0x4C) = 0x50210A08u;
    REG32(SEMC + 0x94) = 2u;                      /* IPCR1/2 */
    REG32(SEMC + 0x98) = 0u;
    wait_us(200);                                 /* data sheet: 200 us of clock before the first command */
    if (!command(0x0F) || !command(0x0C) || !command(0x0C)) return 0;           /* precharge all, 2 x auto refresh */
    REG32(SEMC + 0xA0) = 0x33u;                   /* mode register: burst 8, CL 3 */
    if (!command(0x0A)) return 0;
    REG32(SEMC + 0x4C) = 0x50210A09u;             /* refresh on */
    return 1;
}

/* First contact: one read with bus faults turned into a status bit. FAULTMASK holds off all interrupts for this one access only. */
static int probe(uint32_t addr)
{
    const uint32_t ccr = REG32(SCB_CCR);
    __asm__ volatile("cpsid f\n dsb\n isb");
    REG32(SCB_CFSR) = 0x0000FF80u;
    REG32(SCB_CCR) = ccr | (1u << 8);             /* BFHFNMIGN */
    __asm__ volatile("dsb\n isb");
    (void)REG32(addr);
    __asm__ volatile("dsb\n isb");
    const uint32_t f = REG32(SCB_CFSR) & 0x0000FF80u;
    REG32(SCB_CFSR) = f;
    REG32(SCB_CCR) = ccr;
    __asm__ volatile("dsb\n isb\n cpsie f");
    if (f) s_err = "bus fault";
    return f == 0u;
}

/* Memory test. Step 1: data lines and address lines. Step 2: one word every 4 KB plus 4 blocks of 16 KB in a row get a value made from
 * their address; 200 ms later (three refresh periods) all are read back. Step 3 and 4: the same with inverted values. */
static uint32_t pat(uint32_t a, uint32_t inv) { return ((a * 2654435761u) ^ (a >> 13)) ^ inv; }
#define W(n) REG32(SDRAM_BASE + (n))
static int lines(void)
{
    for (uint32_t i = 0; i < 32u; i++) {
        W(0) = 1u << i; W(4) = ~(1u << i);
        if (W(0) != 1u << i || W(4) != ~(1u << i)) { s_err = "data line"; return 0; }
    }
    W(8) = 0u;
    for (uint32_t i = 0; i < 4u; i++) REG8(SDRAM_BASE + 8u + i) = (uint8_t)(0x11u * (i + 1u));
    if (W(8) != 0x44332211u) { s_err = "byte lanes"; return 0; }
    W(0) = 0xA5A50000u;
    for (uint32_t a = 4u; a < SDRAM_BYTES; a <<= 1) W(a) = 0xA5A50000u + a;
    if (W(0) != 0xA5A50000u) { s_err = "address line"; return 0; }
    for (uint32_t a = 4u; a < SDRAM_BYTES; a <<= 1) if (W(a) != 0xA5A50000u + a) { s_err = "address line"; return 0; }
    return 1;
}
#define POINTS (SDRAM_BYTES / 4096u + 4u * 4096u)
static uint32_t point(uint32_t i)                 /* address of test point i */
{
    if (i < SDRAM_BYTES / 4096u) return SDRAM_BASE + i * 4096u + ((i * 52u) & 0xFFCu);
    i -= SDRAM_BYTES / 4096u;
    return SDRAM_BASE + 0x2000u + (i >> 12) * (SDRAM_BYTES / 4u) + (i & 4095u) * 4u;
}

int sdram_poll(void)
{
    static uint32_t step, i, t;
    int ok = 1;
    switch (step) {
    case 0: mpu(0); ok = clock_start(); step = 1; break;
    case 1: pads(); ok = controller(); step = 2; break;
    case 2:
        mpu(1);
        ok = probe(SDRAM_BASE) && probe(SDRAM_BASE + SDRAM_BYTES - 4u) && lines();
        i = 0; step = 3; break;
    case 3: case 6: {                             /* write */
        const uint32_t inv = step == 6u ? 0xFFFFFFFFu : 0u;
        for (uint32_t n = 0; n < 256u && i < POINTS; n++, i++) { const uint32_t a = point(i); REG32(a) = pat(a, inv); }
        if (i == POINTS) { t = now(); step++; }
        break; }
    case 4: case 7: if (now() - t > US(200000)) { i = 0; step++; } break;
    case 5: case 8: {                             /* read */
        const uint32_t inv = step == 8u ? 0xFFFFFFFFu : 0u;
        for (uint32_t n = 0; n < 256u && i < POINTS; n++, i++) { const uint32_t a = point(i); if (REG32(a) != pat(a, inv)) { s_err = "memory cell"; ok = 0; break; } }
        if (ok && i == POINTS) { i = 0; step++; }
        break; }
    case 9: return SDRAM_READY;
    default: return SDRAM_FAILED;
    }
    if (ok) return SDRAM_BUSY;
    step = 10; mpu(0);
    return SDRAM_FAILED;
}
#endif
