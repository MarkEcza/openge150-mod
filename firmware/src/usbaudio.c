/* Device side of the USB controller of the i.MX RT1052 (register addresses and bits checked against NXP's MIMXRT1052.h), written for one purpose only.
 * Endpoint 0: enumeration. Endpoint 1 IN, isochronous: one packet per millisecond from a ring that the audio fills.
 * No endless waiting anywhere: without a cable or with a broken computer the pedal plays on. */
#include <string.h>
#include "usbaudio.h"
#ifndef USB_TEST
#include "rt1052.h"
#define HOT __attribute__((section(".ramfunc")))
#define FAST __attribute__((section(".data")))                     /* the data cache is off, tables must not stay in flash */
#define rd(a) REG32(a)
#define wr(a, v) (REG32(a) = (v))
#define ADDR(p) ((uint32_t)(p))
#define BARRIER() __asm__ volatile("dsb")
#define LOCK() __asm__ volatile("cpsid i")
#define UNLOCK() __asm__ volatile("cpsie i")
static uint32_t cycles(void) { return REG32(DWT_CYCCNT); }
#endif

#define U 0x402E0000u
#define USBCMD (U + 0x140)
#define USBSTS (U + 0x144)
#define USBINTR (U + 0x148)
#define DEVICEADDR (U + 0x154)
#define EPLISTADDR (U + 0x158)
#define BURSTSIZE (U + 0x160)
#define PORTSC1 (U + 0x184)
#define USBMODE (U + 0x1A8)
#define EPSETUPSTAT (U + 0x1AC)
#define EPPRIME (U + 0x1B0)
#define EPFLUSH (U + 0x1B4)
#define EPSTAT (U + 0x1B8)
#define EPCOMPLETE (U + 0x1BC)
#define EPCTRL0 (U + 0x1C0)
#define EPCTRL1 (U + 0x1C4)
#define PHY 0x400D9000u
#define PHY_PWD (PHY + 0x00)
#define PHY_CTRL_SET (PHY + 0x34)
#define PHY_CTRL_CLR (PHY + 0x38)
#define REG_3P0 0x400D8120u
#define PLL_USB1_SET 0x400D8014u
#define IRQ_USB1 113
#define STS_UI 1u
#define STS_URI 64u
#define EP0_OUT 1u
#define EP0_IN (1u << 16)
#define EP1_IN (1u << 17)
#define ACTIVE 0x80u
#define IOC (1u << 15)

#define RING 512u                                                  /* frames */
#define TARGET 144u                                                /* 3 ms in the ring: the audio comes in blocks of 32 and up to two blocks late */
#define PKT_MAX 49u
#define FRAME 6u                                                   /* bytes: 2 x 24 bit */

typedef struct { uint32_t next, token, page[5], pad; } dtd_t;
typedef struct { uint32_t cfg, cur, next, token, page[5], rsv, setup[2], pad[4]; } qh_t;
static struct {                                                    /* everything the USB controller reads by itself */
    qh_t qh[4];                                                    /* 0 OUT, 0 IN, 1 OUT, 1 IN: the list must start on a multiple of 2 KB */
    dtd_t data, status, iso[2];
    uint8_t ctl[128], pkt[2][(PKT_MAX * FRAME + 3u) & ~3u];
} d __attribute__((aligned(2048)));

static uint8_t DEV[18] FAST = { 18, 1, 0x10, 0x01, 0, 0, 0, 64, 0x09, 0x12, 0x02, 0x00, 0x00, 0x01, 1, 2, 0, 1 };      /* 1209:0002, a test id of pid.codes like that of the MIDI port */
#define AC_LEN (9 + 12 + 9)
#define CFG_LEN (9 + 9 + AC_LEN + 9 + 9 + 7 + 11 + 9 + 7)
static uint8_t CFG[CFG_LEN] FAST = {
    9, 2, CFG_LEN, 0, 2, 1, 0, 0xC0, 50,                           /* self-powered, 2 interfaces */
    9, 4, 0, 0, 0, 1, 1, 0, 0,                                     /* interface 0: audio control */
    9, 0x24, 1, 0x00, 0x01, AC_LEN, 0, 1, 1,                       /*   class version 1.0, streaming interface 1 */
    12, 0x24, 2, 1, 0x03, 0x06, 0, 2, 0x03, 0x00, 0, 0,            /*   input 1: line connector, left + right */
    9, 0x24, 3, 2, 0x01, 0x01, 0, 1, 0,                            /*   output 2: to the computer, from 1 */
    9, 4, 1, 0, 0, 1, 2, 0, 0,                                     /* interface 1, setting 0: nothing is sent */
    9, 4, 1, 1, 1, 1, 2, 0, 0,                                     /*   setting 1: recording */
    7, 0x24, 1, 2, 1, 0x01, 0x00,                                  /*   PCM from output 2 */
    11, 0x24, 2, 1, 2, 3, 24, 1, 0x80, 0xBB, 0x00,                 /*   2 channels, 3 bytes, 24 bit, 48000 Hz */
    9, 5, 0x81, 0x05, PKT_MAX * FRAME & 255, PKT_MAX * FRAME >> 8, 1, 0, 0,      /* endpoint 1 IN, isochronous, asynchronous, every ms */
    7, 0x25, 1, 0, 0, 0, 0 };
static char MAKER[] FAST = "OpenGE150", PRODUCT[] FAST = "OpenGE150 Audio";

static int32_t s_ring[RING][2];
static volatile uint32_t s_w;                                      /* frames written; the reader never holds the writer up */
static uint32_t s_r, s_buf;
static volatile int s_on;
static volatile uint32_t s_sent, s_blocks;                         /* packets collected by the computer; audio blocks since the last one */
static uint8_t s_config, s_alt;

HOT int usbaudio_active(void) { return s_on; }

HOT void usbaudio_write(const float *l, const float *r, int n, float gain)
{
    if (!s_on) return;
    uint32_t w = s_w; const float g = gain * 8388608.0f;
    for (int i = 0; i < n; i++, w++) {
        float a = l[i] * g, b = r[i] * g;
        a = a > 8388607.0f ? 8388607.0f : a < -8388607.0f ? -8388607.0f : a;
        b = b > 8388607.0f ? 8388607.0f : b < -8388607.0f ? -8388607.0f : b;
        s_ring[w & (RING - 1)][0] = (int32_t)a; s_ring[w & (RING - 1)][1] = (int32_t)b;
    }
    s_w = w; s_blocks++;
}

HOT static void flush(uint32_t bits)
{
    for (int i = 0; i < 4; i++) {                                  /* a packet on the wire can keep one round from working */
        wr(EPFLUSH, bits);
        for (int k = 0; k < 1000 && (rd(EPFLUSH) & bits); k++) { }
        if (!(rd(EPSTAT) & bits)) return;
    }
}

HOT static void prime(qh_t *q, dtd_t *t, const uint8_t *p, uint32_t len, uint32_t flags, uint32_t bit)
{
    const uint32_t a = p ? ADDR(p) : 0;
    t->next = 1; t->token = len << 16 | flags | ACTIVE;
    t->page[0] = a; t->page[1] = (a & ~4095u) + 4096u; t->page[2] = t->page[3] = t->page[4] = 0;      /* at most 294 bytes: two pages are enough */
    q->next = ADDR(t); q->token = 0;
    BARRIER();
    wr(EPPRIME, bit);
}

/* next packet: the number of frames follows the fill level, so the computer runs at the pedal's speed */
HOT static void send(void)
{
    uint8_t *o = d.pkt[s_buf]; uint32_t fill = s_w - s_r, n = 48;
    if (fill < PKT_MAX || fill > RING - 64u) {                     /* just started, or the computer paused: a packet of silence, then 3 ms behind the audio again */
        memset(o, 0, n * FRAME); s_r = s_w - (TARGET - n);
    } else {
        if (fill > TARGET + 32u) n = 49; else if (fill < TARGET - 48u) n = 47;
        uint32_t r = s_r;
        for (uint32_t i = 0; i < n; i++, r++) for (int c = 0; c < 2; c++) { const int32_t v = s_ring[r & (RING - 1)][c]; *o++ = (uint8_t)v; *o++ = (uint8_t)(v >> 8); *o++ = (uint8_t)(v >> 16); }
        s_r = r;
    }
    prime(&d.qh[3], &d.iso[s_buf], d.pkt[s_buf], n * FRAME, IOC, EP1_IN);
    s_buf ^= 1u;
}

HOT static void stream(int alt)
{
    s_on = 0; s_alt = (uint8_t)alt;
    flush(EP1_IN); wr(EPCOMPLETE, EP1_IN);
    if (!alt) { wr(EPCTRL1, 0); return; }
    memset(&d.qh[3], 0, sizeof d.qh[3]);
    d.qh[3].cfg = 1u << 30 | (PKT_MAX * FRAME) << 16; d.qh[3].next = 1;
    wr(EPCTRL1, 1u << 23 | 1u << 22 | 1u << 18 | 2u << 2);         /* IN on, data toggle reset, isochronous; the unused OUT half must not stay "control" */
    s_r = s_w; s_blocks = 0; s_on = 1;
    send();
}

HOT static void stall(void) { wr(EPCTRL0, rd(EPCTRL0) | 1u << 16 | 1u); }
HOT static void reply(const void *p, uint32_t len, uint32_t want)
{
    if (len > want) len = want;
    if (len > sizeof d.ctl) len = sizeof d.ctl;
    memcpy(d.ctl, p, len);
    prime(&d.qh[1], &d.data, d.ctl, len, 0, EP0_IN);
    prime(&d.qh[0], &d.status, 0, 0, 0, EP0_OUT);
}
HOT static void done(void) { prime(&d.qh[1], &d.status, 0, 0, 0, EP0_IN); }
HOT static void text(const char *s, uint32_t want)
{
    uint8_t b[64]; uint32_t n = 2;
    while (*s && n < sizeof b - 1) { b[n++] = (uint8_t)*s++; b[n++] = 0; }
    b[0] = (uint8_t)n; b[1] = 3; reply(b, n, want);
}

HOT static void setup(uint32_t s0, uint32_t s1)
{
    const uint32_t type = s0 & 255u, req = s0 >> 8 & 255u, val = s0 >> 16, idx = s1 & 0xFFFFu, len = s1 >> 16; uint8_t z[2] = { 0, 0 };
    if (type == 0x80 && req == 6) {                                /* GET_DESCRIPTOR */
        const uint32_t k = val >> 8, i = val & 255u;
        if (k == 1) { reply(DEV, sizeof DEV, len); return; }
        if (k == 2 && i == 0) { reply(CFG, sizeof CFG, len); return; }
        if (k == 3 && i == 0) { uint8_t l[4]; l[0] = 4; l[1] = 3; l[2] = 9; l[3] = 4; reply(l, 4, len); return; }
        if (k == 3 && i == 1) { text(MAKER, len); return; }
        if (k == 3 && i == 2) { text(PRODUCT, len); return; }
    } else if (type == 0 && req == 5) { wr(DEVICEADDR, (val & 127u) << 25 | 1u << 24); done(); return; }      /* takes effect after the status packet */
    else if (type == 0 && req == 9 && (val & 255u) <= 1) { stream(0); s_config = (uint8_t)val; done(); return; }
    else if (type == 0x80 && req == 8) { reply(&s_config, 1, len); return; }
    else if (type == 1 && req == 11 && s_config) {                 /* SET_INTERFACE */
        if (idx == 1 && val <= 1) { stream((int)val); done(); return; }
        if (idx == 0 && val == 0) { done(); return; }
    } else if (type == 0x81 && req == 10 && s_config && idx <= 1) { z[0] = idx ? s_alt : 0; reply(z, 1, len); return; }
    else if (type == 0x80 && req == 0) { z[0] = 1; reply(z, 2, len); return; }                                /* self-powered */
    else if ((type == 0x81 || type == 0x82) && req == 0) { reply(z, 2, len); return; }
    else if (type == 2 && req == 1 && val == 0) { done(); return; }                                           /* CLEAR_FEATURE halt: isochronous never halts */
    stall();                                                       /* also everything with data from the computer: nothing here can be set */
}

HOT void USB1_IRQHandler(void)
{
    const uint32_t sts = rd(USBSTS); wr(USBSTS, sts);
    if (sts & STS_URI) {                                           /* bus reset */
        wr(EPSETUPSTAT, rd(EPSETUPSTAT)); wr(EPCOMPLETE, rd(EPCOMPLETE));
        for (int k = 0; k < 1000 && rd(EPPRIME); k++) { }
        flush(0xFFFFFFFFu);
        stream(0); s_config = 0; wr(DEVICEADDR, 0);
    }
    for (int k = 0; k < 4 && (rd(EPSETUPSTAT) & 1u); k++) {
        uint32_t a, b; int i = 0;
        wr(EPSETUPSTAT, 1u);
        do { wr(USBCMD, rd(USBCMD) | 1u << 13); a = ((volatile uint32_t *)d.qh[0].setup)[0]; b = ((volatile uint32_t *)d.qh[0].setup)[1]; } while (!(rd(USBCMD) & 1u << 13) && ++i < 100);
        wr(USBCMD, rd(USBCMD) & ~(1u << 13));
        flush(EP0_IN | EP0_OUT);
        setup(a, b);
    }
    const uint32_t c = rd(EPCOMPLETE); wr(EPCOMPLETE, c);
    if ((c & EP1_IN) && s_on) { s_sent++; s_blocks = 0; send(); }
#ifndef USB_TEST
    BARRIER();
#endif
}

/* A packet the computer did not collect stays ready, so a pause needs no help. Only a lost completion does: nothing is ready, and nothing was sent for 50 ms. */
void usbaudio_poll(void)
{
    if (!s_on || s_blocks < 75u) return;
    LOCK();
    if (s_on && s_blocks >= 75u && !((rd(EPSTAT) | rd(EPPRIME)) & EP1_IN)) { s_blocks = 0; send(); }
    UNLOCK();
}

void usbaudio_init(void)
{
    uint32_t t;
    wr(REG_3P0, 0x0Fu << 8 | 6u << 4 | 1u);                        /* 3.0 V for the USB transceiver, from the socket */
    wr(PLL_USB1_SET, 1u << 13 | 1u << 12 | 1u << 6);               /* PLL3 runs already (UART); only its USB output is new */
    wr(PHY_CTRL_SET, 1u << 31);                                    /* reset controller and transceiver: whatever ran before us may have used them */
    wr(USBCMD, rd(USBCMD) & ~1u); wr(USBCMD, rd(USBCMD) | 2u);
    for (t = cycles(); rd(USBCMD) & 2u; ) if (cycles() - t > 6000000u) return;              /* 10 ms: no USB, but a playing pedal */
    wr(PHY_CTRL_CLR, 1u << 31);
    for (t = cycles(); cycles() - t < 15000000u; ) { }             /* 25 ms */
    wr(PHY_CTRL_CLR, 1u << 30); wr(PHY_PWD, 0);
    wr(BURSTSIZE, 0x0404u);
    wr(USBMODE, 2u | 1u << 3);                                     /* device, setup packets are not locked out */
    memset(&d, 0, sizeof d);
    d.qh[0].cfg = 64u << 16 | IOC; d.qh[1].cfg = 64u << 16;
    for (int i = 0; i < 4; i++) d.qh[i].next = 1;
    BARRIER();
    wr(EPLISTADDR, ADDR(d.qh));
    wr(PORTSC1, rd(PORTSC1) | 1u << 24);                           /* full speed: 1 ms packets are plenty and need less of everything */
    wr(USBSTS, rd(USBSTS));
    wr(USBINTR, STS_UI | 2u | STS_URI);
#ifndef USB_TEST
    REG8(NVIC_IPR(IRQ_USB1)) = 0x60;                               /* below the converters and the UI link, above the audio calculation */
    REG32(NVIC_ISER(IRQ_USB1 / 32)) = 1u << (IRQ_USB1 % 32);
#endif
    wr(USBCMD, rd(USBCMD) | 1u);
}
