/* PC test of src/sdram.c with simulated registers and a simulated memory chip with faults. Proves the order of the steps, the time limits
 * and that every fault ends in SDRAM_FAILED. It cannot prove that the values fit the real board. */
#include "testutil.h"
#include "sdram_host.c"

static uint32_t cell[4096]; static uint32_t key[4096], nkey;     /* registers by address */
static uint8_t *ram;
static uint32_t cyc;
static struct { int no_done, cmd_err, cdhipr, fsel, stuck_or, alias, dead, bad_cell; } f;
static int faulted; static uint32_t cmds[16], ncmd, last_a;
static uint32_t *r32(uint32_t a) { for (uint32_t i = 0; i < nkey; i++) if (key[i] == a) return &cell[i]; key[nkey] = a; return &cell[nkey++]; }
void *mock_reg(uint32_t a)
{
    if (last_a == SEMC + 0x9C) {                                  /* a command was written just before */
        if (ncmd < 16) cmds[ncmd++] = *r32(last_a);
        *r32(SEMC_INTR) = f.no_done ? 0 : f.cmd_err ? 3 : 1;
    }
    last_a = a; cyc += 20;
    if (a >= SDRAM_BASE && a < SDRAM_BASE + SDRAM_BYTES) {
        uint32_t o = a - SDRAM_BASE;
        if (f.dead) { faulted = 1; o = 0; }
        if (f.alias) o &= ~(1u << f.alias);
        uint32_t *w = (uint32_t *)(ram + (o & ~3u));
        if (f.stuck_or) *w |= 1u << (f.stuck_or - 1);
        if (f.bad_cell && (o & ~3u) == 0x1002034u) *w &= 0xFFFF7FFFu;
        return ram + o;
    }
    uint32_t *c = r32(a);
    if (a == CYCCNT) *c = cyc;
    if (a == CCM_CDHIPR) *c = f.cdhipr ? 0xFFFFFFFF : 0;
    if (a == SCB_CFSR) { *c = faulted ? 0x8200 : 0; }
    return c;
}
static int run(uint32_t *steps, uint32_t *worst)
{
    for (*steps = 1, *worst = 0; *steps < 100000; ++*steps) {
        const uint32_t t = cyc; const int r = sdram_poll();
        if (cyc - t > *worst) *worst = cyc - t;
        cyc += 60000;                                             /* the rest of the main loop: 0.1 ms */
        if (r != SDRAM_BUSY) return r;
    }
    return -1;
}
int main(int argc, char **argv)
{
    ram = calloc(1, SDRAM_BYTES);
    const int k = argc > 1 ? atoi(argv[1]) : -1;
    if (k < 0) {                                                  /* static state inside: one process per case */
        int bad = 0; for (int i = 0; i < 10; i++) { char c[600]; snprintf(c, sizeof c, "\"%s\" %d", argv[0], i); fflush(stdout); bad |= system(c); }
        puts(bad ? "FAILED" : "sdram: all ok"); return bad != 0;
    }
    *r32(CCM_CSCMR1) = 3u << 29; *r32(ANA_PLL_SYS) = 1u << 31 | 1u << 13 | 1; *r32(CCM_CBCDR) = 0x000A8300; *r32(ANA_PFD_528) = 0x18131818;
    static const char *nm[10] = { "good chip", "no answer to commands", "command error", "clock switch hangs", "flash runs from PLL2 PFD2", "data line 13 stuck", "address line 20 open", "bus fault", "one bad cell at a test point", "flash runs from SEMC clock" };
    f.no_done = k == 1; f.cmd_err = k == 2; f.cdhipr = k == 3; if (k == 4) *r32(CCM_CSCMR1) = 2u << 29; if (k == 9) *r32(CCM_CSCMR1) = 0;
    f.stuck_or = k == 5 ? 14 : 0; f.alias = k == 6 ? 20 : 0; f.dead = k == 7;
    f.bad_cell = k == 8;
    const uint32_t cb = *r32(CCM_CBCDR), pf = *r32(ANA_PFD_528);
    uint32_t n, w; const int r = run(&n, &w);
    ok(r == (k ? SDRAM_FAILED : SDRAM_READY) && w < 1200 * 600 && cyc < 600u * 1000000u, "%-30s -> %s (%s), %u steps, longest %u us, finished after %u ms", nm[k], r == SDRAM_READY ? "ready" : "failed", sdram_error(), n, w / 600, cyc / 600000);
    if (k == 4 || k == 9) ok(*r32(CCM_CBCDR) == cb && *r32(ANA_PFD_528) == pf, "  clocks untouched");
    if (k == 0) {
        ok(*r32(CCM_CBCDR) == ((cb & ~(7u << 16 | 1u << 7)) | 1u << 16 | 1u << 6), "  CBCDR: only the SEMC fields changed (%08X -> %08X)", cb, *r32(CCM_CBCDR));
        ok(*r32(ANA_PFD_528) == ((pf & 0xFF00FFFF) | 29u << 16), "  PFDs: only PFD2 changed (%08X -> %08X)", pf, *r32(ANA_PFD_528));
        ok(ncmd == 4 && cmds[0] == 0xA55A000F && cmds[1] == 0xA55A000C && cmds[2] == 0xA55A000C && cmds[3] == 0xA55A000A, "  commands: precharge, refresh, refresh, mode");
        ok(*r32(SEMC + 0x4C) == 0x50210A09, "  refresh is on");
        int pads_ok = 1; for (uint32_t i = 0; i < nkey; i++) if (key[i] >= 0x401F8000 && key[i] < 0x401F9000 && !((key[i] >= 0x401F8014 && key[i] <= 0x401F80B0) || (key[i] >= 0x401F8204 && key[i] <= 0x401F82A0))) pads_ok = 0;
        ok(pads_ok, "  pads: only GPIO_EMC_00..39 written");
    }
    if (k) ok((*r32(MPU_RASR) & 1u) == 0, "  memory closed again");
    return fails != 0;
}
