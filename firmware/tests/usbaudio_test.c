/* PC test of src/usbaudio.c: a simulated USB controller (registers, transfer descriptors) and a computer on the other end that enumerates, records, pauses and unplugs. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define USB_TEST
#define HOT
#define FAST
static uint32_t rd(uint32_t a); static void wr(uint32_t a, uint32_t v); static uint32_t cycles(void) { static uint32_t c; return c += 1000; }
#define ADDR(p) ((uint32_t)((const char *)(p) - (const char *)&d) + 0x20000000u)
#define BARRIER()
#define LOCK()
#define UNLOCK()
#include "usbaudio.c"

static int fails; static void ok(int c, const char *f, ...) { va_list a; va_start(a, f); printf(c ? "ok   " : "FAIL "); vprintf(f, a); puts(""); va_end(a); fails += !c; }
static uint32_t R[256], phy[32]; static int resets, dead, bad_access;
static void *mem(uint32_t a) { if (a < 0x20000000u || a >= 0x20000000u + sizeof d) { bad_access++; return &d; } return (char *)&d + (a - 0x20000000u); }
#define REG(a) R[((a) - U) >> 2]
static uint32_t rd(uint32_t a) { if (a >= U && a < U + 0x400) return REG(a); if (a >= PHY && a < PHY + 0x80) return phy[(a - PHY) >> 2]; return 0; }
static void wr(uint32_t a, uint32_t v)
{
    if (a >= PHY && a < PHY + 0x80) { phy[(a - PHY) >> 2] = v; return; }
    if (a < U || a >= U + 0x400) return;
    if (a == USBSTS || a == EPSETUPSTAT || a == EPCOMPLETE) { REG(a) &= ~v; return; }                       /* write 1 to clear */
    if (a == EPFLUSH) { REG(EPSTAT) &= ~v; return; }
    if (a == EPPRIME) {
        REG(EPSTAT) |= v;
        for (int e = 0; e < 4; e++) if (v & (e & 1 ? 1u << 16 : 1u) << (e >> 1)) { const dtd_t *t = mem(d.qh[e].next); if (d.qh[e].next & 31u || !(t->token & ACTIVE)) bad_access++; }
        return;
    }
    if (a == USBCMD && (v & 2u)) { resets++; memset(R, 0, sizeof R); if (dead) REG(USBCMD) = 2; return; }
    REG(a) = v;
}
static void irq(uint32_t s) { REG(USBSTS) |= s; if ((REG(USBSTS) & REG(USBINTR)) && (REG(USBCMD) & 1u)) USB1_IRQHandler(); }
/* the computer collects what an IN endpoint has ready: length, or -1 when there is nothing */
static int take(int ep, uint8_t *o)
{
    const uint32_t bit = 1u << (16 + ep); if (!(REG(EPSTAT) & bit)) return -1;
    dtd_t *t = mem(d.qh[2 * ep + 1].next); const int n = t->token >> 16 & 0x7FFF; if (n) memcpy(o, mem(t->page[0]), (size_t)n);
    const int ioc = !!(t->token & IOC); t->token &= 0xFFFFu & ~ACTIVE; REG(EPSTAT) &= ~bit; if (ioc) { REG(EPCOMPLETE) |= bit; irq(STS_UI); } return n;
}
static uint8_t dev_addr;
static int ctrl(int type, int req, int val, int idx, int len, uint8_t *o)                                  /* data length, -1 = refused */
{
    REG(EPCTRL0) &= ~0x10001u;                                                                              /* the hardware takes the stall back with a new setup packet */
    d.qh[0].setup[0] = (uint32_t)(type | req << 8 | val << 16); d.qh[0].setup[1] = (uint32_t)(idx | len << 16); REG(EPSETUPSTAT) |= 1; irq(STS_UI);
    if (REG(EPSETUPSTAT) & 1u) return -9;
    if (REG(EPCTRL0) & 0x10001u) return -1;
    if (type & 0x80) { const int n = take(0, o); if (!(REG(EPSTAT) & 1u)) return -8; REG(EPSTAT) &= ~1u; return n > len ? -7 : n; }
    const int n = take(0, o); if (REG(DEVICEADDR) & 1u << 24) { dev_addr = (uint8_t)(REG(DEVICEADDR) >> 25); REG(DEVICEADDR) &= ~(1u << 24); } return n;
}
static int plug(void)
{
    uint8_t b[512]; irq(STS_URI); int e = REG(DEVICEADDR) != 0 || usbaudio_active();
    e |= ctrl(0x80, 6, 0x100, 0, 64, b) != 18; irq(STS_URI); e |= ctrl(0, 5, 23, 0, 0, b) != 0 || dev_addr != 23;
    e |= ctrl(0x80, 6, 0x200, 0, 9, b) != 9 || ctrl(0x80, 6, 0x200, 0, b[2] | b[3] << 8, b) != (b[2] | b[3] << 8); e |= ctrl(0, 9, 1, 0, 0, b) != 0; return e;
}
static void descriptors(void)
{
    uint8_t v[64], c[512]; int n = ctrl(0x80, 6, 0x100, 0, 18, v), e = 0;
    ok(n == 18 && v[0] == 18 && v[1] == 1 && v[7] == 64 && v[17] == 1 && v[2] == 0x10, "device descriptor, id %02x%02x:%02x%02x", v[9], v[8], v[11], v[10]);
    n = ctrl(0x80, 6, 0x200, 0, 255, c); const int tot = c[2] | c[3] << 8; int i = 0, ifc = -1, alt = -1, cs = 0, eps = 0, need = 0, link = 0, outs = 0, ins = 0, ch = 0, sub = 0, bits = 0, rate = 0, maxp = 0, sets[2] = { 0, 0 };
    while (i < n) {                                                                                         /* walk like a class driver does */
        const uint8_t *q = c + i; if (q[0] < 2 || i + q[0] > n) { e++; break; }
        if (q[1] == 4) { if (eps != need) e++; ifc = q[2]; alt = q[3]; need = q[4]; eps = 0; if (ifc > 1) e++; else sets[ifc]++; e += q[5] != 1 || q[6] != ifc + 1 || alt != sets[ifc] - 1; }
        else if (q[1] == 0x24 && ifc == 0 && q[2] == 1) { cs = q[5] | q[6] << 8; int s = 0, k = i; while (k < n && c[k + 1] == 0x24) { s += c[k]; k += c[k]; } e += s != cs || q[7] != 1 || q[8] != 1; }
        else if (q[1] == 0x24 && ifc == 0 && q[2] == 2) { ins = q[3]; ch = q[7]; e += q[0] != 12 || (q[8] | q[9] << 8) != 3; }
        else if (q[1] == 0x24 && ifc == 0 && q[2] == 3) { outs = q[3]; e += q[0] != 9 || q[7] != ins || (q[4] | q[5] << 8) != 0x0101; }
        else if (q[1] == 0x24 && ifc == 1 && q[2] == 1) { link = q[3]; e += (q[5] | q[6] << 8) != 1; }
        else if (q[1] == 0x24 && ifc == 1 && q[2] == 2) { e += q[4] != ch || q[0] != 8 + 3 * q[7]; sub = q[5]; bits = q[6]; rate = q[8] | q[9] << 8 | q[10] << 16; }
        else if (q[1] == 5) { eps++; maxp = q[4] | q[5] << 8; e += q[2] != 0x81 || q[3] != 5 || q[6] != 1 || q[0] != 9; }
        i += q[0];
    }
    ok(!e && i == n && n == tot && c[4] == 2 && eps == need && sets[0] == 1 && sets[1] == 2 && link == outs && cs == 30, "configuration: %d bytes, consistent (%d errors)", n, e);
    ok(ch == 2 && sub == 3 && bits == 24 && rate == 48000 && maxp >= 49 * 6 && maxp <= 1023, "%d channels, %d bit, %d Hz, packets up to %d bytes", ch, bits, rate, maxp);
    n = ctrl(0x80, 6, 0x302, 0x409, 255, v); char s[40]; for (i = 2; i < n; i += 2) s[i / 2 - 1] = (char)v[i]; s[n / 2 - 1] = 0; ok(n == v[0] && !strcmp(s, "OpenGE150 Audio") && ctrl(0x80, 6, 0x300, 0, 255, v) == 4, "name: %s", s);
    ok(ctrl(0x80, 6, 0x600, 0, 10, v) == -1 && ctrl(0x22, 1, 0x100, 0x81, 3, v) == -1 && ctrl(0xA1, 0x81, 0x100, 0x200, 2, v) == -1 && ctrl(0, 9, 2, 0, 0, v) == -1 && ctrl(1, 11, 2, 1, 0, v) == -1 && ctrl(0x80, 6, 0x100, 0, 8, v) == 8, "unknown requests are refused, short reads work");
}
static uint32_t gen; static float amp = 1.0f;
static int32_t val(uint32_t i) { return (int32_t)((i * 2654435761u) >> 9) - (1 << 22); }                   /* every frame recognisable */
static void audio(int blocks) { float l[32], r[32]; while (blocks--) { for (int i = 0; i < 32; i++, gen++) { l[i] = (float)val(gen) / 8388608.0f * amp; r[i] = -l[i]; } usbaudio_write(l, r, 32, 1.0f / amp); } }
/* sec seconds of recording; the computer's clock is off by ppm, audio blocks come up to two blocks late. Returns lost or repeated frames after the first 20 ms. */
static int record(double sec, double ppm, int *sizes, double *late)
{
    static uint8_t b[1024]; double t = 0, blk = 0; uint32_t next = 0; int have = 0, bad = 0, idle = 0; const double ms = 48.0 * (1 + ppm * 1e-6); double worst = 0;
    for (int k = 0; k < (int)(sec * 1000); k++) {
        t += ms; const double lag = (rand() % 1000) * 0.064; while (blk + 32 <= t - lag) { audio(1); blk += 32; }
        const int n = take(1, b); if (n < 0) { idle++; continue; }
        if (n % 6 || n < 47 * 6 || n > 49 * 6) { bad++; continue; } sizes[n / 6 - 47]++;
        for (int i = 0; i < n; i += 6) {
            const int32_t L = (int32_t)((uint32_t)b[i] << 8 | (uint32_t)b[i + 1] << 16 | (uint32_t)b[i + 2] << 24) >> 8, Q = (int32_t)((uint32_t)b[i + 3] << 8 | (uint32_t)b[i + 4] << 16 | (uint32_t)b[i + 5] << 24) >> 8;
            if (!have) { if (k > 20) { for (uint32_t j = gen - 512; j != gen; j++) if (val(j) == L) { have = 1; next = j; } if (!have) bad++; } if (!have) continue; }
            if (L != val(next) || Q != -L) { bad++; have = 0; continue; }
            next++; 
        }
        if (have) worst = fmax(worst, (gen - next) / 48.0);
    }
    *late = worst; return bad + idle;
}
int main(void)
{
    uint8_t b[512];
    dead = 1; usbaudio_init(); ok(!(REG(USBCMD) & 1u), "controller does not answer: given up, the pedal goes on"); dead = 0;
    usbaudio_init(); ok((REG(USBCMD) & 1u) && (REG(USBMODE) & 3u) == 2 && REG(PORTSC1) >> 24 & 1u && REG(EPLISTADDR) == 0x20000000u && !(REG(EPLISTADDR) & 2047u), "started as a device at full speed");
    audio(100); usbaudio_poll(); ok(s_w == 0 && !(REG(EPSTAT)), "without a cable nothing happens");
    ok(!plug(), "plugged in: reset, address, configuration"); descriptors();
    ok(!usbaudio_active() && take(1, b) == -1, "nothing is sent before a program records");
    const double ppm[] = { 0, 300, -300, 2000, -2000 };
    for (int i = 0; i < 5; i++) {
        ctrl(1, 11, 1, 1, 0, b); int z[3] = { 0, 0, 0 }; double late; const int e = record(40, ppm[i], z, &late); const int a = ctrl(0x81, 10, 0, 1, 1, b) == 1 && b[0] == 1;
        ctrl(1, 11, 0, 1, 0, b); ok(!e && a && late > 1 && late < 7 && !usbaudio_active() && take(1, b) == -1, "40 s, clocks %+5.0f ppm apart: %d frames lost or repeated; packets of 47/48/49: %d/%d/%d; at most %.1f ms behind", ppm[i], e, z[0], z[1], z[2], late);
    }
    /* MASTER down: the recording keeps its level; too loud is limited, not wrapped */
    amp = 0.0032f; ctrl(1, 11, 1, 1, 0, b); audio(8); uint32_t r0 = s_w - 1; int32_t v = s_ring[r0 & 511][0]; ok(labs((long)(v - val(gen - 1))) < 4, "MASTER at zero: recorded at full level (difference %ld)", labs((long)(v - val(gen - 1)))); amp = 1;
    { float l[32], r[32]; for (int i = 0; i < 32; i++) { l[i] = 3; r[i] = -3; } usbaudio_write(l, r, 32, 1); ok(s_ring[(s_w - 1) & 511][0] == 8388607 && s_ring[(s_w - 1) & 511][1] == -8388607, "overload is limited"); }
    /* the computer pauses for 5 s, then goes on */
    audio(7500); for (int i = 0; i < 20; i++) usbaudio_poll(); int z[3] = { 0 }; double late; int e = record(5, 0, z, &late); ok(!e, "after a pause of 5 s: %d frames lost or repeated", e);
    /* a completion gets lost */
    REG(EPSTAT) &= ~(1u << 17); audio(80); usbaudio_poll(); e = record(5, 0, z, &late); ok(!e, "lost completion: recovered by itself (%d)", e);
    /* cable out and in while recording */
    ok(!plug() && !usbaudio_active(), "cable out and in while recording: clean start"); ctrl(1, 11, 1, 1, 0, b); e = record(5, 0, z, &late); ok(!e, "and recording again (%d)", e);
    srand(5); for (int i = 0; i < 200000; i++) { switch (rand() % 6) { case 0: ctrl(rand() & 255, rand() % 16, rand() & 0xFFFF, rand() % 4, rand() % 300, b); break; case 1: irq(STS_URI); break; case 2: ctrl(1, 11, rand() % 3, 1, 0, b); break; case 3: ctrl(0, 9, 1, 0, 0, b); break; case 4: audio(rand() % 20); break; default: take(1, b); usbaudio_poll(); } }
    irq(STS_URI); ok(!plug() && !bad_access, "200000 random requests: still works, no transfer outside its memory (%d)", bad_access);
    puts(fails ? "FAILED" : "usbaudio: all ok"); return fails != 0;
}
