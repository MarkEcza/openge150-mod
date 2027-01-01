/* Pin finder: what the pedal sends on every free pin and how the ESP32 reads it. Used by firmware/src/pinfind.c and by the
 * sketch in tools/pinfinder/pinfinder (same file there; tests/run_host_tests.py pinfind checks that both are equal).
 * 600 baud, 8N1, idle high: A5, pin number 1..21, mask of the free pins (3 x 7 bits, low first), checksum; then 12 bits of rest. */
#pragma once
#include <stdint.h>
#define PF_PINS 21
#define PF_BAUD 600u
#define PF_SYNC 0xA5u
#define PF_LEN 6u                                                   /* bytes of a message */
#define PF_TICKS (PF_LEN * 10u + 12u)                               /* bit times of a message with its rest */

typedef struct { const char *pad, *use; } PfName;
static const PfName pf_name[PF_PINS + 1] = {
    {"?", "?"},
    {"AD_B0_12", "serial port 1 TX (goes to RX of the ESP32)"}, {"AD_B0_13", "serial port 1 RX (goes to TX of the ESP32)"},
    {"AD_B0_02", "serial port 6 TX (goes to RX of the ESP32)"}, {"AD_B0_03", "serial port 6 RX (goes to TX of the ESP32)"},
    {"AD_B1_02", "serial port 2 TX (goes to RX of the ESP32)"}, {"AD_B1_03", "serial port 2 RX (goes to TX of the ESP32)"},
    {"AD_B1_06", "serial port 3 TX (goes to RX of the ESP32)"}, {"AD_B1_07", "serial port 3 RX (goes to TX of the ESP32)"},
    {"AD_B1_10", "serial port 8 TX (goes to RX of the ESP32)"}, {"AD_B1_11", "serial port 8 RX (goes to TX of the ESP32)"},
    {"SD_B0_04", "serial port 8b TX (goes to RX of the ESP32)"}, {"SD_B0_05", "serial port 8b RX (goes to TX of the ESP32)"},
    {"SD_B0_00", "memory card CMD"}, {"SD_B0_01", "memory card CLK"}, {"SD_B0_02", "memory card D0"}, {"SD_B0_03", "memory card D1"},
    {"AD_B0_05", "second audio port: bit clock"}, {"AD_B0_04", "second audio port: left/right clock"},
    {"AD_B0_08", "second audio port: sound INTO the pedal"}, {"AD_B0_09", "second audio port: sound OUT of the pedal"}, {"AD_B0_10", "second audio port: master clock"},
};

static inline uint8_t pf_sum(const uint8_t *m) { return (uint8_t)((m[1] * 7u + m[2] * 5u + m[3] * 3u + m[4] + 0x35u) & 0xFFu); }
static inline void pf_make(uint8_t *m, uint32_t pin, uint32_t mask) {
    m[0] = PF_SYNC; m[1] = (uint8_t)pin; m[2] = mask & 127u; m[3] = mask >> 7 & 127u; m[4] = mask >> 14 & 127u; m[5] = pf_sum(m);
}
/* Level of bit time t (0 .. PF_TICKS - 1) of a message */
static inline uint32_t pf_level(const uint8_t *m, uint32_t t) {
    if (t >= PF_LEN * 10u) return 1;
    const uint32_t b = t % 10u;
    return b == 0 ? 0u : b == 9u ? 1u : (uint32_t)m[t / 10u] >> (b - 1u) & 1u;
}

/* Receiver: call pf_read() as often as possible with the level of the probe and a microsecond clock. */
typedef struct { uint32_t t0, mask, last_mask; uint8_t busy, bit, byte, n, wait, pin, last, m[PF_LEN]; } PfRx;
/* 1 = the same pin was read twice in a row: r->pin, r->mask */
static inline int pf_read(PfRx *r, uint32_t level, uint32_t us) {
    const uint32_t T = 1000000u / PF_BAUD;
    if (r->wait) { if (level) r->wait = 0; return 0; }               /* after an error: first back to rest */
    if (!r->busy) { if (!level) { r->busy = 1; r->bit = 0; r->byte = 0; r->t0 = us; } return 0; }
    const uint32_t due = r->bit * T + T / 2u, t = us - r->t0;        /* middle of the bit */
    if (t < due) return 0;
    if (t > due + T * 2u / 5u) { r->busy = 0; r->n = 0; r->wait = 1; return 0; }      /* looked too late: the bit is not certain */
    const uint32_t b = r->bit++;
    if (b == 0) { if (level) { r->busy = 0; r->n = 0; } return 0; }  /* only a short spike */
    if (b <= 8u) { r->byte = (uint8_t)(r->byte | level << (b - 1u)); return 0; }
    r->busy = 0;
    if (!level) { r->n = 0; r->wait = 1; return 0; }
    if (r->n == 0 && r->byte != PF_SYNC) return 0;
    r->m[r->n++] = r->byte;
    if (r->n < PF_LEN) return 0;
    r->n = 0;
    const uint32_t pin = r->m[1], mask = r->m[2] | (uint32_t)r->m[3] << 7 | (uint32_t)r->m[4] << 14;
    if (r->m[5] != pf_sum(r->m) || pin < 1u || pin > PF_PINS || ((r->m[2] | r->m[3] | r->m[4]) & 128u) || !(mask >> (pin - 1u) & 1u)) { r->last = 0; return 0; }
    const int same = r->last == pin && r->last_mask == mask;
    r->last = (uint8_t)pin; r->last_mask = mask;
    if (same) { r->pin = (uint8_t)pin; r->mask = mask; }
    return same;
}
