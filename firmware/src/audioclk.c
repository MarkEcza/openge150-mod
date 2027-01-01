#include "audioclk.h"
#include "rt1052.h"

#define CYC DWT_CYCCNT
#define SAI_GATES (3u << 18 | 3u << 20)                            /* CCGR5: CG9 = SAI1, CG10 = SAI2 */
static void wait(uint32_t cyc) { const uint32_t t = REG32(CYC); while (REG32(CYC) - t < cyc) { } }

bool audio_clock(uint32_t div, uint32_t num, uint32_t den)
{
    bool locked = true;
    REG32(CCM_CCGR(5)) &= ~SAI_GATES;
    __asm__ volatile("" ::: "memory");
    wait(6000);
    REG32(ANA_PLL_AUDIO) = 1u << 16 | 1u << 12 | 2u << 19 | div;   /* bypass and powered down, whatever state a restart left it in */
    wait(60000);                                                   /* 0.1 ms */
    REG32(ANA_PLL_AUDIO_NUM) = num;
    REG32(ANA_PLL_AUDIO_DEN) = den;
    REG32(ANA_PLL_AUDIO) = 1u << 16 | 1u << 13 | 2u << 19 | div;
    for (const uint32_t t = REG32(CYC); !(REG32(ANA_PLL_AUDIO) & 1u << 31); ) if (REG32(CYC) - t > 6000000u) { locked = false; break; }    /* 10 ms */
    REG32(ANA_PLL_AUDIO) &= ~(1u << 16);                           /* leave bypass */
    REG32(ANA_MISC2) &= ~(1u << 15 | 1u << 23);                    /* audio post div /1 */
    REG32(CCM_CSCMR1) = (REG32(CCM_CSCMR1) & ~(3u << 10 | 3u << 12)) | 2u << 10 | 2u << 12;
    REG32(CCM_CS1CDR) = (REG32(CCM_CS1CDR) & ~0x1FFu) | 63u;
    REG32(CCM_CS2CDR) = (REG32(CCM_CS2CDR) & ~0x1FFu) | 59u;
    wait(6000);
    REG32(CCM_CCGR(5)) |= SAI_GATES;
    (void)REG32(CCM_CCGR(5));
    wait(6000);
    return locked;
}

/* Time only counts while the main loop turns: erasing flash blocks the interrupts for up to 0.4 s, and that is not a dead converter. */
bool audio_dead(uint32_t frames, uint32_t now)
{
    static uint32_t last, before, still; static bool begun;
    const uint32_t dt = now - before; before = now;
    if (!begun || frames != last) { begun = true; last = frames; still = 0; return false; }
    still += dt > 600000u ? 600000u : dt;                          /* at most 1 ms per turn */
    if (still < 180000000u) return false;
    still = 0; return true;
}

static uint8_t s_restarts;
void audio_count_restart(void) { if (s_restarts < 255u) s_restarts++; }
uint8_t audio_restarts(void) { return s_restarts; }
