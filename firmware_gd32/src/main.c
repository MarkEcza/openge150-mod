/* OpenGE150 GD32 v0.x: UI and USB-MIDI bridge to the RT1052 (Mooer protocol on USART1). Display: ST7789, bit-banged.
 *
 * Controls
 *   Main view    top knob: value of the selected field, press: list of models/IRs or effect editor
 *                bottom knob: select a field, press: that block on/off
 *   Footswitches left: preset down, hold: tuner; right: preset up, hold: looper (both act on release)
 *   RHYTHM       drums, again: looper, again: back           TAP     tap tempo: delay time, and drums while they play
 *   PLAY         gate on/off                                 EXP     big view (number and name)
 *   SAVE         name and store the preset                   SYSTEM  settings
 *   Effects      top: value, press: on/off; bottom: next field, press: back; footswitches change presets
 *   Drums        top: value, press: start/stop; bottom: field, press: back; left foot: tap tempo, right foot: start/stop
 *   Looper       right foot: record/play/overdub; left foot: stop, hold: undo/redo, hold while stopped: clear;
 *                left held + right: leave. Top knob: level, press or PLAY: like right; TAP: undo/redo; bottom press: back
 * The screens are in ui.h, drawing is in draw.h, the full table is in docs/PEDAL_CONTROLS.md. */
#include "font8x16.h"
#include "boot_frames.h"
#include "gd32f103.h"
#include "usb.h"

volatile uint32_t g_heartbeat;

/* ---- SysTick: Millisekunden (Takt 72 MHz nach clock_init) ---- */
#define SYST_CSR REG32(0xE000E010u)
#define SYST_RVR REG32(0xE000E014u)
#define SYST_CVR REG32(0xE000E018u)
#define FLASH_ACR REG32(0x40022000u)
static volatile uint32_t g_ms;
static void enc_poll(void);
void SysTick_Handler(void) {
    g_ms++;
    enc_poll();                         /* Encoder im 1-kHz-Takt abtasten, unabhaengig von der (langsamen) Hauptschleife */
}

static void delay_ms(uint32_t ms) {
    uint32_t t = g_ms;
    while (g_ms - t < ms) {
    }
}

/* Takt deterministisch setzen, egal was der Bootloader hinterlaesst: erst auf HSI, PLL aus, dann
 * HSE 8 MHz -> PLL x9 = 72 MHz, APB1 /2, ADC /6, USB /1,5 (48 MHz), Flash 2 Waitstates + Prefetch. */
static void clock_init(void) {
    RCC_CR |= 1u;                      /* HSION */
    while (!(RCC_CR & 2u)) {
    }
    RCC_CFGR &= ~3u;                   /* SW = HSI */
    while (RCC_CFGR & 0xCu) {
    }
    RCC_CR &= ~(1u << 24);             /* PLL aus */
    RCC_CR |= 1u << 16;                /* HSEON */
    for (uint32_t i = 0; i < 200000 && !(RCC_CR & (1u << 17)); i++) {
    }
    if (!(RCC_CR & (1u << 17))) {
        return;                        /* HSE faellt aus: auf HSI weiterlaufen */
    }
    FLASH_ACR = 0x12u;                 /* PRFTBE | LATENCY = 2 */
    RCC_CFGR = (4u << 8) | (2u << 14) | (1u << 16) | (7u << 18); /* PPRE1 /2, ADCPRE /6, PLLSRC HSE, x9 */
    RCC_CR |= 1u << 24;
    while (!(RCC_CR & (1u << 25))) {
    }
    RCC_CFGR |= 2u;                    /* SW = PLL */
    while ((RCC_CFGR & 0xCu) != 0x8u) {
    }
}

#define PB_RESET (1u << 0)
#define PB_CS    (1u << 1)
#define PC_DC    (1u << 13)
#define PC_WR    (1u << 14)
#define PC_RD    (1u << 15)

static inline void write_byte(uint8_t b) {
    GPIO_BSRR(GPIOB_BASE) = ((uint32_t)b << 2) | ((uint32_t)(uint8_t)~b << 18);
    GPIO_BRR(GPIOC_BASE) = PC_WR;
    GPIO_BSRR(GPIOC_BASE) = PC_WR;
}

static void cmd(uint8_t c) {
    GPIO_BRR(GPIOC_BASE) = PC_DC;
    write_byte(c);
    GPIO_BSRR(GPIOC_BASE) = PC_DC;
}

static void data(uint8_t d) {
    write_byte(d);
}

static void cmd_args(uint8_t c, const uint8_t *args, uint32_t n) {
    cmd(c);
    for (uint32_t i = 0; i < n; i++) {
        data(args[i]);
    }
}

static void lcd_init(void) {
    GPIO_BSRR(GPIOB_BASE) = PB_RESET | PB_CS;
    GPIO_BSRR(GPIOC_BASE) = PC_RD | PC_WR | PC_DC;
    delay_ms(10);
    GPIO_BRR(GPIOB_BASE) = PB_RESET;
    delay_ms(20);
    GPIO_BSRR(GPIOB_BASE) = PB_RESET;
    delay_ms(150);
    GPIO_BRR(GPIOB_BASE) = PB_CS;

    cmd(0x11);
    delay_ms(120);
    static const uint8_t b2[] = {0x0C, 0x0C, 0x00, 0x33, 0x33};
    static const uint8_t b7[] = {0x35};
    static const uint8_t m3a[] = {0x05};
    static const uint8_t m36[] = {0xB0};
    static const uint8_t bb[] = {0x1C};
    static const uint8_t c2[] = {0x01};
    static const uint8_t c3[] = {0x12};
    static const uint8_t c4[] = {0x20};
    static const uint8_t c6[] = {0x0F};
    static const uint8_t d0[] = {0xA4, 0xA2};
    static const uint8_t e0[] = {0xD0, 0x00, 0x05, 0x0D, 0x0F, 0x2B, 0x3B, 0x44, 0x4A, 0x18, 0x0F, 0x0B, 0x1F, 0x22};
    static const uint8_t e1[] = {0xD0, 0x00, 0x05, 0x0D, 0x10, 0x2B, 0x3D, 0x54, 0x50, 0x2F, 0x1F, 0x1F, 0x1F, 0x23};
    cmd_args(0xB2, b2, sizeof b2);
    cmd_args(0xB7, b7, sizeof b7);
    cmd_args(0x3A, m3a, sizeof m3a);
    cmd_args(0x36, m36, sizeof m36);
    cmd_args(0xBB, bb, sizeof bb);
    cmd_args(0xC2, c2, sizeof c2);
    cmd_args(0xC3, c3, sizeof c3);
    cmd_args(0xC4, c4, sizeof c4);
    cmd_args(0xC6, c6, sizeof c6);
    cmd_args(0xD0, d0, sizeof d0);
    cmd_args(0xE0, e0, sizeof e0);
    cmd_args(0xE1, e1, sizeof e1);
    cmd(0x29);
    delay_ms(20);
}

static void set_window(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    uint32_t x1 = x + w - 1, y1 = y + h - 1;
    cmd(0x2A);
    data(x >> 8); data(x); data(x1 >> 8); data(x1);
    cmd(0x2B);
    data(y >> 8); data(y); data(y1 >> 8); data(y1);
    cmd(0x2C);
}

static void fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) {
    set_window(x, y, w, h);
    for (uint32_t i = 0; i < w * h; i++) {
        data(c >> 8);
        data(c);
    }
}

#include "draw.h"

/* Dezimal mit fester Breite, links mit '0' aufgefuellt */
static void fmt_dec(char *o, uint32_t v, uint32_t digits) {
    for (uint32_t i = digits; i-- > 0;) {
        o[i] = '0' + (v % 10);
        v /= 10;
    }
}

typedef struct {
    uint32_t base;
    uint8_t pin;
} Pin;

static void cfg_mode(const Pin *p, uint32_t mode) {
    uint32_t sh = (p->pin & 7u) * 4u;
    if (p->pin < 8) {
        GPIO_CRL(p->base) = (GPIO_CRL(p->base) & ~(0xFu << sh)) | (mode << sh);
    } else {
        GPIO_CRH(p->base) = (GPIO_CRH(p->base) & ~(0xFu << sh)) | (mode << sh);
    }
}

static void cfg_in_pullup(uint32_t base, uint32_t pin) {
    Pin p = {base, (uint8_t)pin};
    cfg_mode(&p, 0x8u);
    GPIO_BSRR(base) = 1u << pin;
}

static void cfg_out(uint32_t base, uint32_t pin) {
    Pin p = {base, (uint8_t)pin};
    cfg_mode(&p, 0x3u);
}

static inline uint32_t rd(uint32_t base, uint32_t pin) {
    return (GPIO_IDR(base) >> pin) & 1u;
}

/* Quadratur-Decoder fuer beide Encoder (oben PA0/PA1, unten PC7/PC8). Ungueltige Uebergaenge zaehlen nicht (Prellen).
 * Vier Viertelschritte = eine Raste. Positiv = "hoch/naechster" (entspricht der bisherigen Richtung). */
static volatile int32_t enc_u, enc_l;
static void enc_poll(void) {
    static const int8_t q[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
    static uint8_t su = 3, sl = 3;
    const uint8_t nu = (uint8_t)((rd(GPIOA_BASE, 0) << 1) | rd(GPIOA_BASE, 1));
    const uint8_t nl = (uint8_t)((rd(GPIOC_BASE, 7) << 1) | rd(GPIOC_BASE, 8));
    enc_u -= q[(su << 2) | nu]; su = nu;
    enc_l -= q[(sl << 2) | nl]; sl = nl;
}
/* ganze Rasten abholen (Rest bleibt stehen) */
static int32_t enc_take(volatile int32_t *acc) {
    __asm__ volatile("cpsid i");
    const int32_t a = *acc, st = a / 4;
    *acc = a - st * 4;
    __asm__ volatile("cpsie i");
    return st;
}

/* ---- USART1 (PA9 TX, PA10 RX), 115200 8N1 @ HSI 8 MHz ---- */
#define RXBUF 512u
static volatile uint8_t rxbuf[RXBUF];
static volatile uint32_t rxw, rxr;

static volatile uint32_t rx_bytes, rx_ore, rx_fe, rx_ne;   /* Diagnose: empfangene Bytes, Ueberlauf-/Rahmen-/Rauschfehler */
static uint32_t rx_e5, rx_rehs;                          /* Pegelrahmen, automatische neue Handshakes */

void USART1_IRQHandler(void) {
    uint32_t sr = USART1_SR;
    if (sr & ((1u << 5) | (1u << 3) | (1u << 2) | (1u << 1))) {      /* RXNE, ORE, NE, FE: DR lesen loescht die Flags */
        uint8_t b = (uint8_t)USART1_DR;
        if (sr & (1u << 3)) rx_ore++;
        if (sr & (1u << 2)) rx_ne++;
        if (sr & (1u << 1)) rx_fe++;
        if (sr & ((1u << 5) | (1u << 3))) {
            rxbuf[rxw++ & (RXBUF - 1)] = b;
            rx_bytes++;
        }
    }
}

static void uart_init(void) {
    RCC_APB2ENR |= (1u << 14);
    GPIO_CRH(GPIOA_BASE) = (GPIO_CRH(GPIOA_BASE) & ~(0xFFu << 4)) | (0x8Bu << 4); /* PA9 AF-PP 50 MHz, PA10 Pull-up-Eingang */
    GPIO_BSRR(GPIOA_BASE) = 1u << 10;
    USART1_BRR = 0x271; /* 72 MHz / 115200 = 625 */
    USART1_CR1 = (1u << 13) | (1u << 5) | (1u << 3) | (1u << 2);
    NVIC_ISER1 = 1u << (37 - 32);
}

static void uart_tx(uint8_t b) {
    while (!(USART1_SR & (1u << 7))) {
    }
    USART1_DR = b;
}

static uint32_t tx_frames;

static void send_frame(uint8_t blk, uint8_t par, uint32_t val) {
    uart_tx(blk);
    uart_tx(par);
    uart_tx((uint8_t)((val >> 14) & 3u));
    uart_tx((uint8_t)((val >> 7) & 0x7Fu));
    uart_tx((uint8_t)(val & 0x7Fu));
    tx_frames++;
}

/* ---- Preset ---- */
enum { B_FX, B_DS, B_AMP, B_CAB, B_NS, B_EQ, B_MOD, B_DLY, B_REV, NB };
static const uint8_t blk_code[NB] = {0xF0, 0xF1, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9};
/* Namen der Modelle/IRs aus dem Profilpaket im RT (Befehl 02 NAME), Zaehler aus INFO */
#define MAX_PROF 16
static char nm_amp[MAX_PROF][24], nm_cab[MAX_PROF][24];
static uint32_t n_amp, n_cab;
static uint32_t names_dirty = 1;

typedef struct {
    uint8_t on;
    uint8_t type;
    uint16_t p[9];
} Blk;
/* Startwerte, bis das erste Preset geladen ist */
static Blk blk[NB] = {
    [B_FX] = {0, 0, {50, 50, 50}},           /* effect blocks: defaults of docs/EFFECTS_LOOPER.md */
    [B_DS] = {0, 0, {40, 50, 50}},
    [B_AMP] = {1, 0, {50, 50, 50, 50, 50, 80}},   /* Gain Bass Mid Treble Presence Master */
    [B_CAB] = {1, 0, {4, 4, 8, 31}},
    [B_NS] = {0, 0, {40, 35, 60}},           /* Gate: Schwelle -56 dBFS, Release ~190 ms, Tiefe ~52 dB */
    [B_EQ] = {1, 0, {16, 16, 16, 16, 16, 16, 100, 600, 1250}},   /* EQ-Schalter: Bass/Mid/Treble/Presence an */
    [B_MOD] = {0, 0, {30, 50, 50}},
    [B_DLY] = {0, 0, {400, 30, 30}},
    [B_REV] = {0, 0, {40, 50, 25}},
};

static uint32_t type_known(uint32_t i);
static uint32_t fx_only(void);
static uint32_t blk_on(uint32_t i) { return blk[i].on && !((i == B_AMP || i == B_CAB) && fx_only()); }       /* what is heard: "FX only" silences amp and cab, blk[] keeps the preset */
static void send_type(uint32_t i) {                                  /* an effect the DSP firmware does not have yet stays off */
    send_frame(blk_code[i], 0x81, blk_on(i) && type_known(i) ? (uint32_t)blk[i].type + 1u : 0u);
}

static uint32_t ped_tgt;             /* je Preset: 0 = Pedal regelt den Ausgang, 1 = den Eingang */
static uint32_t cab_r;              /* je Preset: 0 = rechte IR wie links, sonst Index+1 der rechten IR */
static void send_cab_r(void);
static void send_par(uint32_t i, uint32_t j) {
    send_frame(blk_code[i], (uint8_t)(0x82 + j), blk[i].p[j]);
}
#define IN_TRIM_MAX 20
static int32_t in_trim;               /* globaler Eingangspegel -20..+20 dB (Einstellung, nicht im Preset) */
static void send_in_trim(void) { send_frame(0xFB, 0x89, (uint32_t)(in_trim + IN_TRIM_MAX)); }
static void send_cab_r(void) { send_frame(blk_code[B_CAB], 0x8B, cab_r); }
#define HISS_THR 9
static uint32_t hiss_st = 50; static int32_t hiss_thr;       /* hiss filter for all presets: strength (0 = off), threshold in dB */
static void hiss_send(void) { send_frame(0xFB, 0x90, hiss_st); send_frame(0xFB, 0x91, (uint32_t)(hiss_thr + HISS_THR)); }

/* ---- Effects, drums, looper (docs/EFFECTS_LOOPER.md, docs/DRUMS.md) ---- */
#define N_FX 5u
static const uint8_t fx_blk[N_FX] = {B_FX, B_DS, B_MOD, B_DLY, B_REV};     /* protocol order -> block */
static const uint8_t fx_ntype[N_FX] = {18, 5, 11, 6, 6}, fx_ntype11[N_FX] = {12, 3, 7, 4, 4}, fx_ntype5[N_FX] = {5, 3, 4, 3, 3};      /* all, those of DSP firmware v0.11 .. v0.14, and of v0.5 .. v0.10 */
static uint32_t dsp_old(void), dsp_new(void);
static uint32_t fx_types(uint32_t e) { return dsp_old() ? fx_ntype5[e] : dsp_new() ? fx_ntype[e] : fx_ntype11[e]; }
static uint32_t type_known(uint32_t i) { for (uint32_t e = 0; e < N_FX; e++) if (fx_blk[e] == i) return blk[i].type < fx_types(e); return 1; }
/* Foot wah and whammy: the expression pedal belongs to the effect, also in presets where it is off, and does not change the volume. 0 = neither, 1 wah, 2 whammy */
static uint32_t ped_fx(void) { return blk[B_FX].on && (blk[B_FX].type == 3u || blk[B_FX].type == 4u) ? blk[B_FX].type - 2u : 0u; }
static void fx_send(uint32_t b) { for (uint32_t j = 0; j < 3; j++) send_par(b, j); send_type(b); }

#define N_PATTERNS 8u
#define BPM_MIN 40u
#define BPM_MAX 240u
static uint32_t dr_on, dr_pat = 1, dr_bpm = 100, dr_lvl = 60, dr_phase;    /* dr_phase: ms * BPM since beat 1, for the lamps only */
static uint32_t lp_state, lp_flags, lp_pos, lp_len, lp_lvl = 80, lp_t0;     /* as reported by the DSP; lp_t0 = start of the recording */
static void drum_send_vals(void) { send_frame(0xFB, 0x8B, dr_pat); send_frame(0xFB, 0x8C, dr_bpm); send_frame(0xFB, 0x8D, dr_lvl); }

static void send_all(void) {
    delay_ms(1000); /* Original: HAL_Delay(1000) nach dem Handshake */
    delay_ms(5);
    for (uint32_t i = 0; i < N_BOOT_FRAMES; i++) {
        const uint8_t bc = boot_frames[i][0];
        if (bc == 0xF0 || bc == 0xF1 || bc >= 0xF7) {               /* effect blocks: Mooer's values mean something else here ... */
            if (bc != 0xFB) continue;                               /* ... FB frames are the global settings and stay */
        }
        for (uint32_t k = 0; k < 5; k++) {
            uart_tx(boot_frames[i][k]);
        }
        tx_frames++;
        delay_ms(2);
    }
    /* Original: FB 80 = Master-Pegel aus dem Pedal-IR-Sensor (12 Bit, Index = Wert>>5); die Boot-Sequenz
     * endet mit 0 = stumm, bis das Pedal einen Wert liefert. Ohne Pedal: volle Lautstaerke. */
    send_frame(0xFB, 0x80, 4095);
    /* AMP/CAB auf den UI-Zustand setzen (die Original-Sequenz hat eigene Werte geschickt) */
    send_type(B_AMP); delay_ms(2);
    for (uint32_t j = 0; j < 6; j++) { send_par(B_AMP, j); delay_ms(2); }
    send_type(B_CAB); delay_ms(2);
    send_type(B_NS); delay_ms(2);
    send_type(B_EQ); delay_ms(2);
    send_frame(0xFB, 0x87, ped_tgt); delay_ms(2);
    send_cab_r(); delay_ms(2);
    send_in_trim(); delay_ms(2);
    hiss_send(); delay_ms(2);
    for (uint32_t j = 0; j < 3; j++) { send_par(B_NS, j); delay_ms(2); }
    send_frame(0xFB, 0x8F, lp_lvl); delay_ms(2);                    /* first: tells the DSP that the effect values are ours */
    for (uint32_t e = 0; e < N_FX; e++) { fx_send(fx_blk[e]); delay_ms(2); }
    drum_send_vals(); send_frame(0xFB, 0x8A, dr_on); delay_ms(2);
    dr_phase = 0;
}

/* ---- LEDs ---- */
static void sr_send(uint8_t v) {
    GPIO_BRR(GPIOA_BASE) = 1u << 2;
    for (int b = 7; b >= 0; b--) {
        if ((v >> b) & 1u) {
            GPIO_BSRR(GPIOB_BASE) = 1u << 15;
        } else {
            GPIO_BRR(GPIOB_BASE) = 1u << 15;
        }
        GPIO_BSRR(GPIOB_BASE) = 1u << 13;
        GPIO_BRR(GPIOB_BASE) = 1u << 13;
    }
    GPIO_BSRR(GPIOA_BASE) = 1u << 2;
}

static void leds_update(void) {
    uint8_t b = 0;
    for (uint32_t i = 0; i < 8; i++) {
        if (blk_on(i)) {
            b |= (uint8_t)(1u << (7 - i));
        }
    }
    sr_send(b);
    if (blk[B_REV].on) {
        GPIO_BSRR(GPIOA_BASE) = 1u << 5;
    } else {
        GPIO_BRR(GPIOA_BASE) = 1u << 5;
    }
}

/* ---- ADC (Master-Poti PC2 = ch12) ---- */
#define ADC1_BASE 0x40012400u
#define ADC_SR    REG32(ADC1_BASE + 0x00)
#define ADC_CR2   REG32(ADC1_BASE + 0x08)
#define ADC_SMPR1 REG32(ADC1_BASE + 0x0C)
#define ADC_SMPR2 REG32(ADC1_BASE + 0x10)
#define ADC_SQR1  REG32(ADC1_BASE + 0x2C)
#define ADC_SQR3  REG32(ADC1_BASE + 0x34)
#define ADC_DR    REG32(ADC1_BASE + 0x4C)

static void adc_init(void) {
    RCC_APB2ENR |= (1u << 9);
    ADC_SMPR1 = 0x00FFFFFFu;
    ADC_SMPR2 = 0x3FFFFFFFu;
    ADC_SQR1 = 0;
    ADC_CR2 = 1u;
    delay_ms(2);
    ADC_CR2 |= (1u << 3);
    while (ADC_CR2 & (1u << 3)) {
    }
    ADC_CR2 |= (1u << 2);
    while (ADC_CR2 & (1u << 2)) {
    }
    ADC_CR2 = 1u | (7u << 17) | (1u << 20);
}

static uint32_t adc_once(void) {
    ADC_CR2 |= (1u << 22);
    while (!(ADC_SR & (1u << 1))) {
    }
    return ADC_DR & 0xFFFu;
}
/* Kanal wechseln, erste Wandlung verwerfen (Restladung des vorigen Kanals), dann vier mitteln */
static uint32_t adc_read(uint32_t ch) {
    ADC_SQR3 = ch;
    (void)adc_once();
    uint32_t sum = 0;
    for (uint32_t i = 0; i < 4; i++) sum += adc_once();
    return sum / 4u;
}

/* ---- Text-Helfer ---- */
static char *ap(char *o, const char *s) {
    while (*s) {
        *o++ = *s++;
    }
    return o;
}
static char *apn(char *o, uint32_t v, uint32_t d) {
    fmt_dec(o, v, d);
    return o + d;
}
static char *apl(char *o, uint32_t v) {                            /* Dezimal ohne fuehrende Nullen (mind. 1 Ziffer) */
    char t[10]; uint32_t n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < sizeof t);
    while (n) *o++ = t[--n];
    return o;
}
static uint32_t master_val = 100;
static uint32_t rt_ok;
static uint32_t hs_tries;
static uint32_t mat_busy_until, master_raw;   /* Poti/Pedal einfrieren, solange eine Matrix-Taste gedrueckt ist */
static uint32_t ped_mode;            /* je Preset (rsv[0] Bit 2): Pedal an */
static uint32_t ped_min = 4095, ped_max, ped_val = 4095, ped_raw;     /* Kalibrierung min/max ist global und wird gespeichert */
static uint32_t ped_cal_ms, ped_edit;                                 /* Zeitpunkt der letzten ungespeicherten Kalibrieraenderung; Pedal im Menue geaendert */
static uint8_t m_in, m_out, m_fl, m_load = 255;
static uint8_t rt_vmaj, rt_vmin, rt_ver_ok;   /* RT-Firmware-Version (Rahmen E8) */
/* Pegel vom RT: 0..127 = -60..0 dBFS; flags 1 Gate offen, 2 Clip, 4 Modell, 8 Paket */
static uint32_t m_ms;                /* Zeitpunkt des letzten Pegelrahmens */
/* Effects, drums and looper need DSP firmware v0.5. The one place that decides it: SGET pattern count, FXGET avail and the screens. */
static uint32_t dsp_ok(void) { return rt_ver_ok && (rt_vmaj > 0 || rt_vmin >= 5); }
static uint32_t dsp_old(void) { return rt_ver_ok && rt_vmaj == 0 && rt_vmin < 11; }      /* without the synth and the other effects of v0.11 */
static uint32_t dsp_new(void) { return !rt_ver_ok || rt_vmaj > 0 || rt_vmin >= 15; }     /* harmony and the other effects of v0.15, hiss filter settings, listening */


#define N_OLD 32u                     /* slots in the two old pages, as every version since v0.10 stores them */
#define N_PRESETS 96u                 /* slots since v0.31; the others are in the bank (PBank) */
#define N_GROUPS 16u
#define NO_GRP 0xFFu                  /* free slot */
typedef struct { char name[16]; uint8_t amp_on, model, cab_on, ir, ns_on, a[6], g[3], rsv[2]; } Preset;
typedef struct { uint32_t magic, seq, crc; uint8_t cur, midi_ch, flags; int8_t in_trim; } PStoreHdr;   /* in_trim: dB, vor v0.24 immer 0 */
typedef struct { uint32_t magic; uint16_t min, max; uint32_t crc; } PCal;   /* hinter den Presets; fehlt in Staenden vor v0.23 */
/* Since v0.25, behind the calibration: effects of all presets, drums, looper level. Missing or damaged = defaults; the presets do not depend on it.
 * One effect block = on << 31 | type << 24 | p0 << 14 | p1 << 7 | p2 */
typedef struct { uint32_t magic; uint8_t ver, pattern, bpm, level, loop_level, rsv[3]; uint32_t fx[N_OLD][5]; uint32_t crc; } PExt;
/* Since v0.31, in pages of its own (two copies of two pages): group names, the group of every slot, and the slots from N_OLD on.
 * magic is written first and crc last, so a copy that was cut off is recognised as ours and as incomplete. */
typedef struct { uint32_t magic, seq; uint8_t ver, n_old, n_presets, n_groups; uint32_t rsv; char name[N_GROUPS][16]; uint8_t grp[N_PRESETS]; Preset p[N_PRESETS - N_OLD]; uint32_t fx[N_PRESETS - N_OLD][5]; uint32_t crc; } PBank;
typedef struct { uint8_t on, type, p1, p2; uint16_t p0; } Fx;
_Static_assert(sizeof(PExt) == 656, "extra block is 656 bytes");
_Static_assert(sizeof(Preset) == 32, "Preset is 32 bytes");
_Static_assert(sizeof(PStoreHdr) == 16, "Header is 16 bytes");

static Preset presets[N_PRESETS];
static Fx preset_fx[N_PRESETS][N_FX];          /* belongs to presets[] */
static char grp_name[N_GROUPS][16];            /* all blank = this group does not exist */
static uint8_t preset_grp[N_PRESETS];          /* group of each slot, NO_GRP = free slot */
static uint32_t n_slots = N_OLD;               /* N_PRESETS if the bank can be used */
static uint32_t cur_preset, preset_dirty, midi_ch;
#define FW_VMAJOR 0u                  /* GD32-Firmware-Version: einzige Stelle (Splash, Menue, Ping, SysEx) */
#define FW_VMINOR 31u
#define SF_NO_SEND 1u                 /* set_flags: Bit gesetzt = Funktion AUS (Standard 0 = alles an) */
#define SF_NO_RECV 2u
#define SF_NO_CC   4u
#define SF_NO_CAB  8u                 /* Cab-Simulation global aus (gilt fuer alle Presets) */
#define SF_BIG     16u                /* grosser Anzeigemodus: nur Presetnummer + Name */
#define SF_FXONLY  32u                /* amp and cab off for every preset, without changing the presets */
#define SF_ALL     63u
static uint32_t set_flags, set_changed;
static uint32_t fx_only(void) { return set_flags & SF_FXONLY; }
static uint32_t edit_until;                                         /* != 0: Edit-Ansicht kurzzeitig statt Grossanzeige (bis g_ms == edit_until) */
#define BIG_ON() ((set_flags & SF_BIG) && !edit_until)
#define REST() (!(set_flags & SF_BIG) && !edit_until)               /* main view untouched for EDIT_MS: number and name large, no amp and cab names */
#define EDIT_MS 4000u
static void cab_sync(void) {                                       /* blk[B_CAB].on ist global: in die Einstellungen uebernehmen */
    if (blk[B_CAB].on) set_flags &= ~SF_NO_CAB; else set_flags |= SF_NO_CAB;
    set_changed = 1;
}
static uint32_t store_base, store_seq;
static uint8_t hiss_set(uint32_t which, uint32_t v) {               /* 0 strength, 1 threshold + HISS_THR; 1 = refused */
    if (!rt_ver_ok || !dsp_new() || v > (which ? 2u * HISS_THR : 100u)) return 1;
    if (which) hiss_thr = (int32_t)v - HISS_THR; else hiss_st = v;
    hiss_send(); set_changed = 1;
    return 0;
}

#include "ui.h"
static void draw_usb(void) {
    static uint32_t last = 0xFFu;
    if (last != g_usb.configured) { last = g_usb.configured; draw_status(); }
}

/* ---- SysEx <-> RT1052-Upload-Protokoll (Rahmen FD ..., siehe firmware/src/ota.h) ----
 * SysEx: F0 7D 'O' 'G' <cmd> <daten 7-Bit-kodiert> F7
 *   01 PING -> 41 ver_major ver_minor
 *   20 RT   -> 21: Nutzdaten ist ein kompletter FD-Rahmen (7-Bit-kodiert), Antwort ebenso (oder 7F bei Timeout) */
static uint32_t enc7(const uint8_t *s, uint32_t n, uint8_t *d) {      /* 7 Byte -> 8 Byte (MSBs vorweg) */
    uint32_t o = 0;
    for (uint32_t i = 0; i < n; i += 7) {
        uint32_t k = n - i < 7 ? n - i : 7;
        uint8_t msb = 0;
        for (uint32_t j = 0; j < k; j++) {
            msb |= (uint8_t)((s[i + j] >> 7) << j);
        }
        d[o++] = msb;
        for (uint32_t j = 0; j < k; j++) {
            d[o++] = s[i + j] & 0x7F;
        }
    }
    return o;
}

static uint32_t dec7(const uint8_t *s, uint32_t n, uint8_t *d) {
    uint32_t o = 0;
    for (uint32_t i = 0; i < n; i += 8) {
        uint32_t k = n - i < 8 ? n - i : 8;
        uint8_t msb = s[i];
        for (uint32_t j = 1; j < k; j++) {
            d[o++] = (uint8_t)(s[i + j] | (((msb >> (j - 1)) & 1u) << 7));
        }
    }
    return o;
}

/* Rahmen an den RT senden und die FD-Antwort einsammeln. Rueckgabe: Laenge der Antwort, 0 bei Timeout */
static uint32_t rt_transact(const uint8_t *req, uint32_t n, uint8_t *rep, uint32_t max, uint32_t timeout_ms) {
    rxr = rxw;                              /* alte Bytes verwerfen */
    for (uint32_t i = 0; i < n; i++) {
        uart_tx(req[i]);
    }
    uint32_t t0 = g_ms, have = 0, need = 0;
    while ((uint32_t)(g_ms - t0) < timeout_ms) {
        while (rxr != rxw) {
            uint8_t b = rxbuf[rxr++ & (RXBUF - 1)];
            if (have == 0 && b != 0xFD) {
                continue;
            }
            if (have < max) {
                rep[have++] = b;
            }
            if (have == 4) {
                need = 6u + (rep[2] | ((uint32_t)rep[3] << 8));
                if (need > max) {
                    return 0;
                }
            }
            if (have >= 4 && have >= need) {
                return have;
            }
        }
    }
    return 0;
}

/* ---- Presets: 32 Stueck im Flash der GD32 (letzte 4 KB, zwei Seiten A/B mit Folgenummer und CRC32) ----
 * Die Seiten liegen weit hinter der App und werden nur beim Speichern beschrieben. Ein GD32-Update kann sie loeschen
 * (der Editor sichert/laedt Presets als Datei). */

#define FMC_KEYR REG32(0x40022004u)
#define FMC_SR   REG32(0x4002200Cu)
#define FMC_CR   REG32(0x40022010u)
#define FMC_AR   REG32(0x40022014u)
#define PSTORE_MAGIC 0x5350474Fu /* 'OGPS' */
#define PCAL_MAGIC 0x4C414350u   /* 'PCAL' */
#define PEXT_MAGIC 0x54584550u   /* 'PEXT' */
#define PED_SPAN 400u            /* kleinster gueltiger Regelweg (ADC-Schritte) */
#define PAGE_SZ 2048u
#define OLD_SZ (N_OLD * sizeof(Preset))
#define PBANK_MAGIC 0x4250474Fu  /* 'OGPB' */
#define PBANK_BASE 0x0807C000u   /* right behind the staging area of the self-update, 4 pages; only on chips with 512 KB */
#define PBANK_SZ (2u * PAGE_SZ)
_Static_assert(sizeof(PBank) == 3700 && sizeof(PBank) <= PBANK_SZ, "bank fits two pages");
_Static_assert(sizeof(PStoreHdr) + N_OLD * sizeof(Preset) + sizeof(PCal) + sizeof(PExt) <= PAGE_SZ, "store fits one page");

static uint32_t crc32_buf(const uint8_t *p, uint32_t n) {
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) {
            c = (c >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(c & 1u));
        }
    }
    return ~c;
}

static int fl_wait(void) {
    while (FMC_SR & 1u) {
    }
    uint32_t e = FMC_SR & 0x14u;
    FMC_SR = 0x34u;
    return e ? -1 : 0;
}
static void fl_unlock(void) {
    if (FMC_CR & 0x80u) {
        FMC_KEYR = 0x45670123u;
        FMC_KEYR = 0xCDEF89ABu;
    }
}
static int fl_erase(uint32_t a) {
    fl_unlock();
    FMC_CR = 2u;
    FMC_AR = a;
    FMC_CR = 2u | 0x40u;
    int r = fl_wait();
    FMC_CR = 0x80u;
    return r;
}
static int fl_prog(uint32_t a, const uint8_t *d, uint32_t n) {
    fl_unlock();
    FMC_CR = 1u;
    int r = 0;
    for (uint32_t i = 0; i < n && !r; i += 2) {
        *(volatile uint16_t *)(a + i) = (uint16_t)(d[i] | (d[i + 1] << 8));
        r = fl_wait();
    }
    FMC_CR = 0x80u;
    return r;
}

static void preset_defaults(uint32_t i, Preset *p) {
    for (uint32_t k = 0; k < 16; k++) p->name[k] = ' ';           /* ohne Namen zeigt der Titel nur die Nummer */
    if (i == 0) { const char *t = "NAM A2-Lite Demo"; for (uint32_t k = 0; t[k]; k++) p->name[k] = t[k]; }
    p->amp_on = 1; p->model = 0; p->cab_on = 1; p->ir = 0; p->ns_on = 0;
    static const uint8_t a[6] = {50, 50, 50, 50, 50, 80}, g[3] = {40, 35, 60};
    for (uint32_t k = 0; k < 6; k++) p->a[k] = a[k];
    for (uint32_t k = 0; k < 3; k++) p->g[k] = g[k];
    p->rsv[0] = p->rsv[1] = 0;
}

static const uint16_t fx_def[N_FX][3] = {{50, 50, 50}, {40, 50, 50}, {30, 50, 50}, {400, 30, 30}, {40, 50, 25}};
static int fx_valid(uint32_t e, const Fx *f) {
    const uint32_t lo = e == 3 ? 20u : 0u, hi = e == 3 ? 1000u : 100u;
    return f->on <= 1 && f->type < fx_ntype[e] && f->p0 >= lo && f->p0 <= hi && f->p1 <= 100 && f->p2 <= 100;
}
static void fx_defaults(uint32_t e, Fx *f) { f->on = 0; f->type = 0; f->p0 = fx_def[e][0]; f->p1 = (uint8_t)fx_def[e][1]; f->p2 = (uint8_t)fx_def[e][2]; }
static uint32_t fx_pack(const Fx *f) { return (uint32_t)f->on << 31 | (uint32_t)f->type << 24 | (uint32_t)f->p0 << 14 | (uint32_t)f->p1 << 7 | f->p2; }
static void fx_unpack(uint32_t e, uint32_t v, Fx *f) {
    f->on = (uint8_t)(v >> 31); f->type = (uint8_t)(v >> 24 & 127u); f->p0 = (uint16_t)(v >> 14 & 1023u); f->p1 = (uint8_t)(v >> 7 & 127u); f->p2 = (uint8_t)(v & 127u);
    if (!fx_valid(e, f)) fx_defaults(e, f);
}

static const PStoreHdr *pstore_page(uint32_t k) { return (const PStoreHdr *)(store_base + k * PAGE_SZ); }
static int pstore_valid(uint32_t k) {
    const PStoreHdr *h = pstore_page(k);
    return h->magic == PSTORE_MAGIC && h->crc == crc32_buf((const uint8_t *)(h + 1), OLD_SZ);
}

static const PCal *pcal_page(uint32_t k) { return (const PCal *)(store_base + k * PAGE_SZ + sizeof(PStoreHdr) + OLD_SZ); }
static int pcal_ok(const PCal *c) { return c->magic == PCAL_MAGIC && c->crc == crc32_buf((const uint8_t *)c, 8) && c->max <= 4095u && c->max >= c->min + PED_SPAN; }

static const PExt *pext_page(uint32_t k) { return (const PExt *)(pcal_page(k) + 1); }
static int pext_ok(const PExt *x) { return x->magic == PEXT_MAGIC && x->ver == 1 && x->crc == crc32_buf((const uint8_t *)x, sizeof *x - 4u); }
static void pext_load(const PExt *x) {                               /* x = 0: defaults */
    for (uint32_t i = 0; i < N_PRESETS; i++) {
        for (uint32_t e = 0; e < N_FX; e++) { if (x && i < N_OLD) fx_unpack(e, x->fx[i][e], &preset_fx[i][e]); else fx_defaults(e, &preset_fx[i][e]); }
    }
    dr_pat = x && x->pattern < N_PATTERNS ? x->pattern : 1u;
    dr_bpm = x && x->bpm >= BPM_MIN && x->bpm <= BPM_MAX ? x->bpm : 100u;
    dr_lvl = x && x->level <= 100 ? x->level : 60u;
    lp_lvl = x && x->loop_level <= 100 ? x->loop_level : 80u;
    hiss_st = x && x->rsv[0] && x->rsv[0] <= 101 ? x->rsv[0] - 1u : 50u;            /* 0 in pages written before v0.30 */
    hiss_thr = x && x->rsv[1] && x->rsv[1] <= 2 * HISS_THR + 1 ? (int32_t)x->rsv[1] - 1 - HISS_THR : 0;
    dr_on = 0;
}

/* ---- groups and the bank ---- */
static uint32_t grp_used(uint32_t g) { if (g >= N_GROUPS) return 0; for (uint32_t k = 0; k < 16; k++) if (grp_name[g][k] != ' ') return 1; return 0; }
static void grp_set_name(uint32_t g, const char *s) {               /* s: 16 characters, or shorter with a 0 at the end */
    uint32_t end = 0;
    for (uint32_t k = 0; k < 16; k++) { if (!end && !s[k]) end = 1; grp_name[g][k] = end || s[k] < 32 || s[k] > 126 ? ' ' : s[k]; }
}
static uint32_t grp_step(uint32_t i, int32_t d) {                   /* next used slot in the same group, round and round; from a free slot: the next used one */
    const uint32_t g = preset_grp[i];
    uint32_t k = i;
    for (uint32_t n = 0; n < n_slots; n++) {
        k = d > 0 ? (k + 1u) % n_slots : (k ? k : n_slots) - 1u;
        if (preset_grp[k] != NO_GRP && (g == NO_GRP || preset_grp[k] == g)) return k;
    }
    return i;
}
static uint32_t grp_find(uint32_t g, uint32_t nth) { for (uint32_t i = 0; i < n_slots; i++) if (preset_grp[i] == g && !nth--) return i; return NO_GRP; }   /* NO_GRP: none. g = NO_GRP finds free slots */
static uint32_t grp_count(uint32_t g, uint32_t upto) { uint32_t n = 0; for (uint32_t i = 0; i < upto; i++) n += preset_grp[i] == g; return n; }
static const PBank *pbank_at(uint32_t k) { return (const PBank *)(PBANK_BASE + k * PBANK_SZ); }
static uint32_t bank_seq;
static int pbank_valid(uint32_t k) {
    const PBank *b = pbank_at(k);
    return b->magic == PBANK_MAGIC && b->ver == 1 && b->n_old == N_OLD && b->n_presets == N_PRESETS && b->n_groups == N_GROUPS && b->crc == crc32_buf((const uint8_t *)b, sizeof *b - 4u);
}
static uint32_t pbank_free(uint32_t k) {                            /* ours or blank. Anything else there is not ours: hands off */
    if (pbank_at(k)->magic == PBANK_MAGIC) return 1;
    for (uint32_t a = 0; a < PBANK_SZ; a += 4) if (*(const volatile uint32_t *)(PBANK_BASE + k * PBANK_SZ + a) != 0xFFFFFFFFu) return 0;
    return 1;
}
static void bank_init(void) {
    n_slots = store_base == PBANK_BASE + 2u * PBANK_SZ + 2u * PAGE_SZ && pbank_free(0) && pbank_free(1) ? N_PRESETS : N_OLD;
    for (uint32_t i = 0; i < N_PRESETS; i++) preset_grp[i] = i < N_OLD ? 0 : NO_GRP;
    for (uint32_t g = 0; g < N_GROUPS; g++) grp_set_name(g, g ? "" : "My presets");
    for (uint32_t i = N_OLD; i < N_PRESETS; i++) preset_defaults(i, &presets[i]);
    bank_seq = 0;
    if (n_slots == N_OLD) return;
    int best = -1;
    for (uint32_t k = 0; k < 2; k++) if (pbank_valid(k) && (best < 0 || pbank_at(k)->seq > pbank_at((uint32_t)best)->seq)) best = (int)k;
    if (best < 0) return;
    const PBank *b = pbank_at((uint32_t)best);
    bank_seq = b->seq;
    for (uint32_t g = 0; g < N_GROUPS; g++) grp_set_name(g, b->name[g]);
    if (!grp_used(0) && grp_find(0, 0) != NO_GRP) grp_set_name(0, "My presets");
    for (uint32_t i = 0; i < N_PRESETS; i++) preset_grp[i] = b->grp[i] < N_GROUPS && grp_used(b->grp[i]) ? b->grp[i] : NO_GRP;
    for (uint32_t i = N_OLD; i < N_PRESETS; i++) {
        presets[i] = b->p[i - N_OLD];
        for (uint32_t e = 0; e < N_FX; e++) fx_unpack(e, b->fx[i - N_OLD][e], &preset_fx[i][e]);
    }
}
static int bank_write(void) {                                       /* only if something in it changed. 0 = ok */
    static PBank b;
    if (n_slots == N_OLD) return 0;
    const uint32_t old = bank_seq & 1u, k = old ^ 1u;
    b.magic = PBANK_MAGIC; b.seq = bank_seq; b.ver = 1; b.n_old = N_OLD; b.n_presets = N_PRESETS; b.n_groups = N_GROUPS; b.rsv = 0;
    for (uint32_t g = 0; g < N_GROUPS; g++) for (uint32_t c = 0; c < 16; c++) b.name[g][c] = grp_name[g][c];
    for (uint32_t i = 0; i < N_PRESETS; i++) b.grp[i] = preset_grp[i];
    for (uint32_t i = N_OLD; i < N_PRESETS; i++) { b.p[i - N_OLD] = presets[i]; for (uint32_t e = 0; e < N_FX; e++) b.fx[i - N_OLD][e] = fx_pack(&preset_fx[i][e]); }
    b.crc = crc32_buf((const uint8_t *)&b, sizeof b - 4u);
    if (pbank_valid(old) && pbank_at(old)->seq == bank_seq && pbank_at(old)->crc == b.crc) return 0;
    b.seq = bank_seq + 1u;
    b.crc = crc32_buf((const uint8_t *)&b, sizeof b - 4u);
    const uint32_t a = PBANK_BASE + k * PBANK_SZ;
    if (fl_erase(a + PAGE_SZ) || fl_erase(a) || fl_prog(a, (const uint8_t *)&b, sizeof b)) return 2;
    if (!pbank_valid(k) || pbank_at(k)->seq != b.seq) return 2;
    bank_seq = b.seq;
    return 0;
}

static void presets_init(void) {
    uint32_t kb = *(volatile uint16_t *)0x1FFFF7E0u;          /* Flashgroesse in KB */
    store_base = (kb >= 256 && kb <= 1024) ? 0x08000000u + kb * 1024u - 2u * PAGE_SZ : 0;
    int best = -1;
    if (store_base) {
        for (uint32_t k = 0; k < 2; k++) {
            if (pstore_valid(k) && (best < 0 || pstore_page(k)->seq > pstore_page((uint32_t)best)->seq)) best = (int)k;
        }
    }
    if (best >= 0) {
        const PStoreHdr *h = pstore_page((uint32_t)best);
        const Preset *src = (const Preset *)(h + 1);
        for (uint32_t i = 0; i < N_OLD; i++) presets[i] = src[i];
        cur_preset = h->cur;
        midi_ch = h->midi_ch <= 16 ? h->midi_ch : 0;      /* 0..15 = Kanal 1..16, 16 = Omni */
        set_flags = h->flags & SF_ALL;
        in_trim = (h->in_trim >= -IN_TRIM_MAX && h->in_trim <= IN_TRIM_MAX) ? h->in_trim : 0;
        store_seq = h->seq;
        const PCal *c = pcal_page((uint32_t)best);
        if (pcal_ok(c)) { ped_min = c->min; ped_max = c->max; }
        const PExt *x = pext_page((uint32_t)best);
        pext_load(pext_ok(x) ? x : 0);
    } else {
        for (uint32_t i = 0; i < N_OLD; i++) preset_defaults(i, &presets[i]);
        cur_preset = 0; midi_ch = 0; set_flags = 0; in_trim = 0; store_seq = 0;
        pext_load(0);
    }
    bank_init();
    if (cur_preset >= n_slots) cur_preset = 0;
}

/* cal_only: nur die Pedal-Kalibrierung erneuern; Presets und Einstellungen bleiben, wie sie im Flash stehen (nichts Ungespeichertes mitnehmen).
 * 0 = ok, 1 = kein Flash fuer Presets, 2 = Schreibfehler */
static int store_write(uint32_t cal_only) {
    if (!store_base) return 1;
    static uint8_t buf[sizeof(PStoreHdr) + OLD_SZ + sizeof(PCal) + sizeof(PExt)] __attribute__((aligned(4)));
    PStoreHdr *h = (PStoreHdr *)buf;
    Preset *dst = (Preset *)(h + 1);
    PCal *cal = (PCal *)(dst + N_OLD);
    PExt *ext = (PExt *)(cal + 1);
    if (!cal_only && bank_write()) return 2;
    const uint32_t old = store_seq & 1u;
    if (cal_only && pstore_valid(old) && pstore_page(old)->seq == store_seq) {
        const uint8_t *src = (const uint8_t *)pstore_page(old);
        for (uint32_t i = 0; i < sizeof buf; i++) buf[i] = src[i];    /* the extra block too, exactly as it stands */
    } else {
        for (uint32_t i = 0; i < N_OLD; i++) dst[i] = presets[i];
        h->magic = PSTORE_MAGIC; h->cur = (uint8_t)cur_preset; h->midi_ch = (uint8_t)midi_ch; h->flags = (uint8_t)set_flags; h->in_trim = (int8_t)in_trim;
        ext->magic = PEXT_MAGIC; ext->ver = 1; ext->pattern = (uint8_t)dr_pat; ext->bpm = (uint8_t)dr_bpm; ext->level = (uint8_t)dr_lvl;
        ext->loop_level = (uint8_t)lp_lvl; ext->rsv[0] = (uint8_t)(hiss_st + 1u); ext->rsv[1] = (uint8_t)(hiss_thr + HISS_THR + 1); ext->rsv[2] = 0;
        for (uint32_t i = 0; i < N_OLD; i++) for (uint32_t e = 0; e < N_FX; e++) ext->fx[i][e] = fx_pack(&preset_fx[i][e]);
        ext->crc = crc32_buf((const uint8_t *)ext, sizeof *ext - 4u);
    }
    h->seq = store_seq + 1;
    h->crc = crc32_buf((const uint8_t *)dst, OLD_SZ);
    const uint32_t cok = ped_max >= ped_min + PED_SPAN;
    cal->magic = cok ? PCAL_MAGIC : 0xFFFFFFFFu; cal->min = (uint16_t)ped_min; cal->max = (uint16_t)ped_max;
    cal->crc = crc32_buf((const uint8_t *)cal, 8);
    const uint32_t k = h->seq & 1u, a = store_base + k * PAGE_SZ;
    if (fl_erase(a) || fl_prog(a, buf, sizeof buf)) return 2;
    if (!pstore_valid(k) || pstore_page(k)->seq != h->seq) return 2;
    store_seq = h->seq;
    ped_cal_ms = 0;
    if (!cal_only) set_changed = dr_changed = 0;
    return 0;
}
static int presets_commit(void) { return store_write(0); }

/* Pedalwert 0..4095 aus dem ADC-Rohwert; ohne gueltige Kalibrierung voll offen */
static uint32_t ped_calc(void) {
    if (!ped_mode && !ped_fx()) return 4095u;
    if (ped_max < ped_min + PED_SPAN) return ped_fx() == 2u ? 0u : 4095u;      /* range not learned yet: whammy stays in tune */
    const uint32_t v = ped_raw < ped_min ? ped_min : (ped_raw > ped_max ? ped_max : ped_raw);
    return (v - ped_min) * 4095u / (ped_max - ped_min);
}
static void ped_sync(void) { ped_val = ped_calc(); send_frame(0xFB, 0x80, ped_val); }   /* nach Preset-Wechsel, Ein/Aus, RT-Neustart */

static void preset_to_blk(uint32_t n) {
    const Preset *p = &presets[n];
    blk[B_AMP].on = p->amp_on ? 1 : 0; blk[B_AMP].type = p->model;
    for (uint32_t j = 0; j < 6; j++) blk[B_AMP].p[j] = p->a[j] > 100 ? 100 : p->a[j];
    blk[B_CAB].on = (set_flags & SF_NO_CAB) ? 0 : 1; blk[B_CAB].type = p->ir;   /* Cab an/aus ist global */
    blk[B_NS].on = p->ns_on ? 1 : 0;
    ped_tgt = (p->rsv[0] >> 1) & 1u;
    ped_mode = (p->rsv[0] >> 2) & 1u;
    cab_r = p->rsv[1];
    blk[B_EQ].on = (p->rsv[0] & 1u) ? 0 : 1;                    /* rsv[0] = EQ aus (0 = an, auch fuer aeltere Speicherstaende) */
    for (uint32_t j = 0; j < 3; j++) blk[B_NS].p[j] = p->g[j] > 100 ? 100 : p->g[j];
    for (uint32_t e = 0; e < N_FX; e++) {
        const Fx *f = &preset_fx[n][e]; Blk *k = &blk[fx_blk[e]];
        k->on = f->on; k->type = f->type; k->p[0] = f->p0; k->p[1] = f->p1; k->p[2] = f->p2;
    }
}
static void fx_live(uint32_t e, Fx *f) {                            /* the block as it sounds now */
    const Blk *k = &blk[fx_blk[e]];
    f->on = k->on; f->type = k->type; f->p0 = k->p[0]; f->p1 = (uint8_t)k->p[1]; f->p2 = (uint8_t)k->p[2];
}
static void blk_to_preset(uint32_t n) {
    Preset *p = &presets[n];
    for (uint32_t e = 0; e < N_FX; e++) fx_live(e, &preset_fx[n][e]);
    p->amp_on = blk[B_AMP].on; p->model = blk[B_AMP].type;
    for (uint32_t j = 0; j < 6; j++) p->a[j] = (uint8_t)blk[B_AMP].p[j];
    p->cab_on = blk[B_CAB].on; p->ir = blk[B_CAB].type;
    p->ns_on = blk[B_NS].on;
    p->rsv[0] = (uint8_t)((blk[B_EQ].on ? 0u : 1u) | (ped_tgt << 1) | (ped_mode << 2));
    p->rsv[1] = (uint8_t)cab_r;
    for (uint32_t j = 0; j < 3; j++) p->g[j] = (uint8_t)blk[B_NS].p[j];
}

static void mark_dirty(void) { preset_dirty = 1; draw_preset(); }

static void preset_send_all(void) {
    fx_send(B_FX);                                                  /* first: decides what the pedal does */
    ped_sync();                                                     /* vor dem Amp: sonst waere der neue Patch kurz zu laut */
    send_frame(0xFB, 0x87, ped_tgt);
    send_cab_r();
    send_type(B_AMP);
    for (uint32_t j = 0; j < 6; j++) send_par(B_AMP, j);
    send_type(B_CAB);
    send_type(B_NS);
    send_type(B_EQ);
    for (uint32_t j = 0; j < 3; j++) send_par(B_NS, j);
    for (uint32_t e = 1; e < N_FX; e++) fx_send(fx_blk[e]);
}

static void show_preset(void) {                                     /* preset changed while the effects screen is open */
    static char b[32]; char *o = b, nm[17];
    (void)name_get(nm);
    o = ap(o, "Preset "); o = apl(o, cur_preset + 1); *o++ = ' '; *o++ = ' '; o = ap(o, nm); *o = 0;
    show_msg(b, WHITE);
}
static void preset_select(uint32_t i) {
    cur_preset = i < n_slots ? i : 0;
    preset_to_blk(cur_preset);
    if (n_amp && blk[B_AMP].type >= n_amp) blk[B_AMP].type = 0;
    if (n_cab && blk[B_CAB].type >= n_cab) blk[B_CAB].type = 0;
    if (cab_r > n_cab) cab_r = 0;
    preset_dirty = 0;
    if (rt_ok) preset_send_all();
    draw_preset(); draw_amp(); draw_amp_params(); draw_cab(); draw_fx();
    if (scr == SCR_FX && !(dbg || stm || brw || ned)) { fx_draw(); show_preset(); }
    else if (scr_shows(SCR_GRP)) gr_draw();
    leds_update();
}
static void fx_only_set(uint32_t on) {
    if (on) set_flags |= SF_FXONLY; else set_flags &= ~SF_FXONLY;
    set_changed = 1;
    send_type(B_AMP); send_type(B_CAB); leds_update();
    draw_preset(); draw_amp(); draw_cab(); draw_amp_params();
    if (scr_shows(SCR_MAIN)) show_msg(on ? "FX only: amp and cab off" : "Amp and cab as in the preset", on ? C_FX : C_AMP);
}

static void show_msg(const char *m, uint16_t col) {
    msg_txt = m; msg_col = col;
    msg_until = g_ms + 2000u;
    if (!msg_until) msg_until = 1;
    draw_status();
}

/* ---- Effects, drums, looper: the one place each value is changed, for the knobs and for the editor. 0 = ok, 1 = refused, nothing changed ---- */
static uint8_t fx_set(uint32_t e, uint32_t par, uint32_t v) {      /* par 0 on, 1 type, 2..4 values */
    if (!dsp_ok() || e >= N_FX || par > 4) return 1;
    Blk *k = &blk[fx_blk[e]];
    const uint32_t pf = ped_fx();
    if (par == 0) { if (v > 1) return 1; k->on = (uint8_t)v; send_type(fx_blk[e]); leds_update(); }
    else if (par == 1) { if (v >= fx_types(e)) return 1; k->type = (uint8_t)v; send_type(fx_blk[e]); }
    else {
        if (v < fx_min(e, par - 2) || v > fx_max(e, par - 2)) return 1;
        k->p[par - 2] = (uint16_t)v; send_par(fx_blk[e], par - 2);
    }
    if (ped_fx() != pf) {
        ped_sync();
        if (ovl_until && ovl_ped) { ovl_until = 0; draw_status(); }     /* the bar still names the old use of the pedal */
        if (ped_fx() && ped_max < ped_min + PED_SPAN) show_msg("Move the pedal once from heel to toe", AMBER);
    }
    if (scr == SCR_FX && !(dbg || stm || brw || ned)) {
        if (par == 0) fx_strip();
        if (e == fx_f / 4u) { if (par < 2) { for (uint32_t j = 0; j < 4; j++) fx_field(j); } else fx_field(par - 1); }
    }
    mark_dirty(); draw_field(F_FX + e);
    return 0;
}
static void fx_try(uint32_t e, uint32_t par, uint32_t v) { if (fx_set(e, par, v) && !dsp_ok()) show_msg(MSG_DSP, AMBER); }
static void fx_turn(uint32_t e, uint32_t j, int su) {              /* knob; j 0 type, 1..3 values */
    const Blk *k = &blk[fx_blk[e]];
    if (j == 0) {
        const int32_t n = (int32_t)fx_types(e); int32_t t = ((int32_t)k->type + su) % n;
        fx_try(e, 1, (uint32_t)(t < 0 ? t + n : t));
        return;
    }
    const int32_t as = su < 0 ? -su : su, lo = (int32_t)fx_min(e, j - 1), hi = (int32_t)fx_max(e, j - 1);
    const uint32_t steps = fx_stepped(e, j - 1);
    const int32_t at = steps ? (int32_t)fx_idx(k->p[j - 1], steps) + (su < 0 ? -1 : 1) : 0;      /* one interval, pattern or note length per step */
    int32_t v = steps ? (at < 0 ? 0 : at >= (int32_t)steps ? 100 : (int32_t)fx_at((uint32_t)at, steps)) : (int32_t)k->p[j - 1] + su * (hi > 100 ? (as >= 4 ? 25 : (as >= 2 ? 10 : 5)) : (as >= 4 ? 4 : (as >= 2 ? 2 : 1)));
    v = v < lo ? lo : (v > hi ? hi : v);
    if (v != (int32_t)k->p[j - 1]) fx_try(e, j + 1, (uint32_t)v);
}

static uint32_t scr_shows(uint32_t w) { return scr == w && !(dbg || stm || brw || ned); }
static uint8_t drum_set(uint32_t id, uint32_t v) {                 /* id as in SSET: 12 on, 13 pattern, 14 tempo, 15 level */
    if (!dsp_ok()) return 1;
    if (id == 12) { if (v > 1) return 1; if (v != dr_on) dr_phase = 0; dr_on = v; }
    else if (id == 13) { if (v >= N_PATTERNS) return 1; if (v != dr_pat) dr_changed = 1; dr_pat = v; }
    else if (id == 14) { if (v < BPM_MIN || v > BPM_MAX) return 1; if (v != dr_bpm) dr_changed = 1; dr_bpm = v; }
    else { if (v > 100) return 1; if (v != dr_lvl) dr_changed = 1; dr_lvl = v; }
    send_frame(0xFB, (uint8_t)(0x8A + id - 12), v);
    if (scr_shows(SCR_DRUM)) { if (id == 12) drum_state(); else drum_field(id == 13 ? 1 : (id == 14 ? 0 : 2)); }
    if (id == 12) draw_preset();
    return 0;
}
static void drum_try(uint32_t id, uint32_t v) { if (drum_set(id, v) && !dsp_ok()) show_msg(MSG_DSP, AMBER); }

static uint8_t loop_act(uint32_t a) {                              /* 1 main, 2 stop, 3 undo/redo, 4 clear */
    if (!dsp_ok() || !lp_state || a < 1 || a > 4) return 1;
    if (a != 1 && lp_state == 1) return 0;                          /* nothing recorded: nothing to do */
    if (a == 3 && !lp_flags) return 0;
    send_frame(0xFB, 0x8E, a);
    return 0;
}
static uint8_t loop_set_level(uint32_t v) {
    if (!dsp_ok() || !lp_state || v > 100) return 1;
    if (v != lp_lvl) dr_changed = 1;
    lp_lvl = v; send_frame(0xFB, 0x8F, v);
    if (scr_shows(SCR_LOOP)) loop_level();
    return 0;
}
static void loop_try(uint32_t a) { if (loop_act(a)) show_msg(dsp_ok() ? "Looper memory not available" : MSG_DSP, AMBER); }

/* Tap tempo. Returns the time of one beat in ms once two taps are known, otherwise 0. A tap that does not fit starts again. */
static uint32_t tap_ms(void) {
    static uint32_t last, sum, cnt;
    const uint32_t d = g_ms - last;
    last = g_ms;
    if (d < 150u) return 0;
    if (d > 2000u) { sum = cnt = 0; return 0; }
    if (cnt) { const uint32_t avg = sum / cnt; if (d > avg + avg / 3u || d + avg / 3u < avg) sum = cnt = 0; }
    if (cnt == 4) { sum -= sum / 4u; cnt = 3; }
    sum += d; cnt++;
    return sum / cnt;
}
static void tap_drums(uint32_t ms) {
    uint32_t b = (60000u + ms / 2u) / ms;
    drum_try(14, b < BPM_MIN ? BPM_MIN : (b > BPM_MAX ? BPM_MAX : b));
}
static void tap_press(void) {                                      /* main view and effects: delay time, and the drums while they play */
    const uint32_t dly = blk[B_DLY].on || (scr == SCR_FX && fx_f / 4u == 3u);
    if (!dsp_ok()) { show_msg(MSG_DSP, AMBER); return; }
    if (!dly && !dr_on) { show_msg("TAP needs the DELAY or the drums on", AMBER); return; }
    const uint32_t ms = tap_ms();
    if (!ms) { show_msg("TAP ...", dly ? C_DELAY : C_DRUM); return; }
    if (dly) { uint32_t t = ms; while (t > 1000u) t /= 2u; fx_try(3, 2, t); }
    if (dr_on) tap_drums(ms);
    static char b[32]; char *o = b;
    if (dly) { o = ap(o, "Delay "); o = apl(o, blk[B_DLY].p[0]); o = ap(o, " ms   "); }
    o = apl(o, (60000u + ms / 2u) / ms); o = ap(o, " BPM"); *o = 0;
    show_msg(b, dly ? C_DELAY : C_DRUM);
}

static void preset_save_current(void) {
    if (preset_grp[cur_preset] == NO_GRP) { uint32_t g = 0; while (g < N_GROUPS - 1u && !grp_used(g)) g++; if (!grp_used(g)) grp_set_name(g = 0, "My presets"); preset_grp[cur_preset] = (uint8_t)g; }
    blk_to_preset(cur_preset);
    int r = presets_commit();
    if (r == 0) { preset_dirty = 0; show_msg("Preset saved", GREEN); }
    else show_msg(r == 1 ? "No flash for presets" : "Save failed", RED);
    draw_preset();
}

/* ---- RT-Befehle (FD-Rahmen) vom GD32 aus ---- */
static uint16_t crc16_ccitt(const uint8_t *p, uint32_t n) {
    uint16_t c = 0xFFFFu;
    while (n--) {
        c ^= (uint16_t)((uint16_t)*p++ << 8);
        for (int k = 0; k < 8; k++) {
            c = (c & 0x8000u) ? (uint16_t)((c << 1) ^ 0x1021u) : (uint16_t)(c << 1);
        }
    }
    return c;
}

/* Befehl cmd mit Nutzdaten an den RT; Antwort in rep (FD 8x len len status ...). 0 = keine/ungueltige Antwort */
static uint32_t rt_cmd(uint8_t cmd, const uint8_t *pl, uint32_t n, uint8_t *rep, uint32_t max) {
    uint8_t f[16];
    f[0] = 0xFD; f[1] = cmd; f[2] = (uint8_t)n; f[3] = 0;
    for (uint32_t i = 0; i < n; i++) f[4 + i] = pl[i];
    uint16_t c = crc16_ccitt(&f[1], 3 + n);
    f[4 + n] = (uint8_t)c; f[5 + n] = (uint8_t)(c >> 8);
    uint32_t r = rt_transact(f, 6 + n, rep, max, 400);
    if (r < 5 || rep[1] != (uint8_t)(0x80u | cmd) || rep[4] != 0) return 0;
    return r;
}

static void names_fetch(void) {
    static uint8_t rep[64];
    uint32_t r = rt_cmd(0x01, 0, 0, rep, sizeof rep);
    n_amp = n_cab = 0;
    if (r >= 21 && rep[18] == 0) {                       /* Paketstatus ok */
        uint32_t nm = rep[19], ni = rep[20];
        if (nm > MAX_PROF) nm = MAX_PROF;
        if (ni > MAX_PROF) ni = MAX_PROF;
        for (uint32_t k = 0; k < nm; k++) {
            uint8_t a[2] = {0, (uint8_t)k};
            if (rt_cmd(0x02, a, 2, rep, sizeof rep) >= 6) {
                for (uint32_t c = 0; c < 23; c++) nm_amp[k][c] = (char)rep[5 + c];
                nm_amp[k][23] = 0;
                n_amp = k + 1;
            }
        }
        for (uint32_t k = 0; k < ni; k++) {
            uint8_t a[2] = {1, (uint8_t)k};
            if (rt_cmd(0x02, a, 2, rep, sizeof rep) >= 6) {
                for (uint32_t c = 0; c < 23; c++) nm_cab[k][c] = (char)rep[5 + c];
                nm_cab[k][23] = 0;
                n_cab = k + 1;
            }
        }
    }
    if (n_amp && blk[B_AMP].type >= n_amp) blk[B_AMP].type = 0;      /* no list yet (the DSP restarts after an update): keep the choice */
    if (n_cab && blk[B_CAB].type >= n_cab) blk[B_CAB].type = 0;
    send_type(B_AMP);
    send_type(B_CAB);
    draw_amp();
    draw_cab();
}

/* ---- SysEx ----
 * 01 PING -> 41 maj min
 * 02 STATUS -> 42 + 30 Datenbytes (je < 0x80): rt_ok in out flags amp_on amp_type cab_on cab_type ns_on n_amp n_cab
 *    master ped_mode ped_val_hi ped_val_lo, dann AMP p0..5 und NS p0..2 je (hi, lo)
 * 03 NAME kind idx -> 43 + ASCII (kind 0 Modell, 1 IR)
 * 10 SET blk par hi lo -> 50 status  (blk 2 AMP, 3 CAB, 4 NS; par 0 on, 1 typ, 2+j Parameter j)
 * 11 SYS id hi lo -> 51 status       (id 0 Pedal-Modus, 1 Kalibrierung zuruecksetzen)
 * 20 RT-Rahmen durchreichen -> 21 (oder 7F 20 bei Timeout) */
static void sx_reply(uint8_t cmd, const uint8_t *d, uint32_t n) {
    static uint8_t o[112];
    o[0] = 0xF0; o[1] = 0x7D; o[2] = 'O'; o[3] = 'G'; o[4] = cmd;
    for (uint32_t i = 0; i < n; i++) o[5 + i] = d[i] & 0x7Fu;
    o[5 + n] = 0xF7;
    usb_sysex_send(o, (int)(6 + n));
}

/* ---- GD32-Selbstupdate ueber SysEx ----
 * Das neue App-Image (ab 0x08004000) wird zuerst in einen Zwischenspeicher im Flash (0x08040000..) geschrieben,
 * dort per CRC32 geprueft und erst dann von einer Routine im RAM auf 0x08004000 kopiert. Bootloader (0x08000000..0x08003FFF)
 * und Ausleseschutz bleiben unberuehrt; bei Stromausfall waehrend des Kopierens bleibt der Update-Modus als Rettung.
 *   30 FWINFO                    -> 70 + enc7{status, proto, stage_base u32, max_len u32, major, minor}
 *   34 FWERASE enc7{len u32}     -> 74 status   (Zwischenspeicher fuer len Byte loeschen)
 *   31 FWDATA enc7{off u32, data <=256 B} -> 71 status   (wiederholbar: gleiche Daten schreiben ist ok)
 *   32 FWCRC  enc7{len u32}      -> 72 + enc7{status, crc32 u32}
 *   33 FWINSTALL enc7{len u32, crc32 u32} -> 73 status; bei 0 startet die Installation, das Geraet startet neu.
 * status: 0 ok, 1 kein Zwischenspeicher/ungueltige Angabe, 2 Flashfehler, 3 Laenge, 4 CRC, 5 Vektortabelle */
#define FW_APP    0x08004000u
#define FW_STAGE  0x08040000u
static uint32_t fw_max(void) {                                      /* 0 = kein Platz fuer den Zwischenspeicher */
    if (!store_base || store_base < FW_STAGE + 0x10000u) return 0;
    uint32_t m = store_base - FW_STAGE;
    return m > FW_STAGE - FW_APP ? FW_STAGE - FW_APP : m;
}
__attribute__((section(".ramfunc"), noinline, noreturn))
static void fw_install_ram(uint32_t len) {                          /* laeuft aus dem RAM: der App-Flash wird ueberschrieben */
    __asm volatile("cpsid i" ::: "memory");
    const uint32_t n = (len + 1u) & ~1u;
    for (uint32_t attempt = 0; attempt < 3u; attempt++) {
        if (FMC_CR & 0x80u) { FMC_KEYR = 0x45670123u; FMC_KEYR = 0xCDEF89ABu; }
        for (uint32_t a = 0; a < n; a += PAGE_SZ) {
            FMC_CR = 2u; FMC_AR = FW_APP + a; FMC_CR = 2u | 0x40u;
            while (FMC_SR & 1u) { }
            FMC_SR = 0x34u;
        }
        FMC_CR = 1u;
        for (uint32_t i = 0; i < n; i += 2) {
            *(volatile uint16_t *)(FW_APP + i) = *(volatile uint16_t *)(FW_STAGE + i);
            while (FMC_SR & 1u) { }
            FMC_SR = 0x34u;
        }
        FMC_CR = 0x80u;
        uint32_t ok = 1;
        for (uint32_t i = 0; i < n; i += 2)
            if (*(volatile uint16_t *)(FW_APP + i) != *(volatile uint16_t *)(FW_STAGE + i)) { ok = 0; break; }
        if (ok) break;
    }
    REG32(0xE000ED0Cu) = 0x05FA0004u;                              /* SCB->AIRCR: System-Reset */
    for (;;) { }
}
static uint8_t fw_vectors_ok(uint32_t len) {
    const volatile uint32_t *v = (const volatile uint32_t *)FW_STAGE;
    if (v[0] < 0x20000000u || v[0] > 0x20010000u) return 0;
    for (uint32_t k = 1; k <= 3; k++) {                             /* Reset, NMI, HardFault: Thumb-Adresse im Image */
        if (!(v[k] & 1u) || (v[k] & ~1u) < FW_APP || (v[k] & ~1u) >= FW_APP + len) return 0;
    }
    return 1;
}
static void fw_reply(uint8_t cmd, uint8_t st, const uint8_t *x, uint32_t xn) {
    uint8_t raw[8], enc[16]; raw[0] = st;
    for (uint32_t i = 0; i < xn; i++) raw[1 + i] = x[i];
    sx_reply(cmd, enc, enc7(raw, 1 + xn, enc));
}
static void fw_cmd(uint8_t cmd, const uint8_t *r, uint32_t rl) {
    const uint32_t mx = fw_max();
    const uint32_t a = rl >= 4 ? (uint32_t)r[0] | ((uint32_t)r[1] << 8) | ((uint32_t)r[2] << 16) | ((uint32_t)r[3] << 24) : 0;
    const uint32_t b = rl >= 8 ? (uint32_t)r[4] | ((uint32_t)r[5] << 8) | ((uint32_t)r[6] << 16) | ((uint32_t)r[7] << 24) : 0;
    if (cmd == 0x30) {
        uint8_t raw[12], enc[16], o[24]; uint32_t k = 0;
        raw[k++] = mx ? 0 : 1; raw[k++] = 1;
        for (uint32_t i = 0; i < 4; i++) raw[k++] = (uint8_t)(FW_STAGE >> (8 * i));
        for (uint32_t i = 0; i < 4; i++) raw[k++] = (uint8_t)(mx >> (8 * i));
        raw[k++] = FW_VMAJOR; raw[k++] = FW_VMINOR;
        (void)enc;
        const uint32_t en = enc7(raw, k, o);
        sx_reply(0x70, o, en);
    } else if (cmd == 0x31) {                                       /* off + Daten */
        const uint32_t dl = rl >= 4 ? rl - 4u : 0;
        uint8_t st = 0;
        if (!mx || dl == 0 || dl > 256u || (dl & 1u) || (a & 1u) || a + dl > mx) st = 1;
        else {
            const uint8_t *d = r + 4;
            uint32_t same = 1;
            for (uint32_t i = 0; i < dl; i += 2)
                if (*(volatile uint16_t *)(FW_STAGE + a + i) != (uint16_t)(d[i] | (d[i + 1] << 8))) { same = 0; break; }
            if (!same) {
                uint32_t blank = 1;
                for (uint32_t i = 0; i < dl; i += 2) if (*(volatile uint16_t *)(FW_STAGE + a + i) != 0xFFFFu) { blank = 0; break; }
                if (!blank || fl_prog(FW_STAGE + a, d, dl)) st = 2;   /* nicht geloescht und anders: Fehler (vorher FWERASE) */
            }
        }
        sx_reply(0x71, &st, 1);
    } else if (cmd == 0x34) {                                       /* Zwischenspeicher fuer len Byte loeschen */
        uint8_t st = 0;
        if (!mx || a == 0 || a > mx) st = 3;
        else for (uint32_t o = 0; o < a && !st; o += PAGE_SZ) {
            uint32_t blank = 1;
            for (uint32_t i = 0; i < PAGE_SZ; i += 4) if (*(volatile uint32_t *)(FW_STAGE + o + i) != 0xFFFFFFFFu) { blank = 0; break; }
            if (!blank && fl_erase(FW_STAGE + o)) st = 2;
        }
        sx_reply(0x74, &st, 1);
    } else if (cmd == 0x32) {                                       /* CRC ueber len Byte */
        if (!mx || a == 0 || a > mx) { fw_reply(0x72, 3, 0, 0); return; }
        const uint32_t c = crc32_buf((const uint8_t *)FW_STAGE, a);
        uint8_t x[4] = { (uint8_t)c, (uint8_t)(c >> 8), (uint8_t)(c >> 16), (uint8_t)(c >> 24) };
        fw_reply(0x72, 0, x, 4);
    } else if (cmd == 0x33) {                                       /* len + crc32 */
        uint8_t st = 0;
        if (!mx) st = 1;
        else if (a < 0x100u || a > mx) st = 3;
        else if (crc32_buf((const uint8_t *)FW_STAGE, a) != b) st = 4;
        else if (!fw_vectors_ok(a)) st = 5;
        sx_reply(0x73, &st, 1);
        if (st) return;
        delay_ms(100);                                              /* Antwort noch abschicken */
        fill_rect(0, 0, 320, 240, BLACK);
        text_px(16, 100, "Installing firmware", WHITE, BLACK, 2, 19);
        text_px(16, 140, "Do not switch off", GREY, BLACK, 1, 17);
        delay_ms(50);
        fw_install_ram(a);
    }
}

static void sx_status(void) {
    uint8_t d[48], *q = d;
    *q++ = (uint8_t)rt_ok; *q++ = m_in; *q++ = m_out; *q++ = m_fl;
    *q++ = blk[B_AMP].on; *q++ = blk[B_AMP].type; *q++ = blk[B_CAB].on; *q++ = blk[B_CAB].type; *q++ = blk[B_NS].on;
    *q++ = (uint8_t)n_amp; *q++ = (uint8_t)n_cab; *q++ = (uint8_t)master_val; *q++ = (uint8_t)ped_mode;
    *q++ = (uint8_t)(ped_val >> 7); *q++ = (uint8_t)(ped_val & 0x7F);
    for (uint32_t j = 0; j < 6; j++) { *q++ = (uint8_t)(blk[B_AMP].p[j] >> 7); *q++ = (uint8_t)(blk[B_AMP].p[j] & 0x7F); }
    for (uint32_t j = 0; j < 3; j++) { *q++ = (uint8_t)(blk[B_NS].p[j] >> 7); *q++ = (uint8_t)(blk[B_NS].p[j] & 0x7F); }
    *q++ = (uint8_t)cur_preset; *q++ = (uint8_t)preset_dirty; *q++ = (uint8_t)midi_ch;
    *q++ = (uint8_t)((rx_e5 >> 7) & 0x7F); *q++ = (uint8_t)(rx_e5 & 0x7F); *q++ = (uint8_t)(rx_bytes & 0x7F); *q++ = (uint8_t)(rx_fe + rx_ne + rx_ore) & 0x7F; *q++ = (uint8_t)(rx_rehs & 0x7F);
    sx_reply(0x42, d, (uint32_t)(q - d));
}

static uint8_t sx_set(uint32_t b, uint32_t par, uint32_t v) {
    if (b != B_AMP && b != B_CAB && b != B_NS && b != B_EQ) return 1;
    if (b == B_EQ && par != 0) return 3;                    /* EQ: nur Ein/Aus */
    if (par == 0) {
        blk[b].on = v ? 1 : 0;
        if (b == B_CAB) cab_sync();
        send_type(b);
    } else if (par == 1) {
        uint32_t lim = b == B_AMP ? n_amp : (b == B_CAB ? n_cab : 1);
        if (v >= lim) return 2;
        blk[b].type = (uint8_t)v;
        send_type(b);
    } else {
        uint32_t j = par - 2, cnt = b == B_AMP ? 6 : (b == B_NS ? 3 : 0);
        if (j >= cnt) return 3;
        blk[b].p[j] = (uint16_t)(v > 100 ? 100 : v);
        send_par(b, j);
    }
    if (b == B_AMP) { draw_amp(); draw_amp_params(); }
    else if (b == B_CAB) draw_cab();
    else if (b == B_EQ) draw_amp_params();
    else { draw_gate(); }
    leds_update();
    mark_dirty();
    return 0;
}

static void ped_reset(void) { ped_min = 4095; ped_max = 0; }

/* ---- USB-MIDI Program/Control Change ----
 * Senden: Preset-Wechsel per Fusstaster -> PC; Regler (Encoder) und Vol-Poti -> CC.
 * Empfangen: PC 0..31 waehlt das Preset; CC 20..24 Gain/Gate/Bass/Mid/Treble, 25 Gate, 26 EQ, 27 NAM, 28 Cab (>= 64 = an),
 *            29 Modell, 30 IR. Kanal = midi_ch (Omni = alle). */
static uint8_t midi_tx_ch(void) { return midi_ch < 16 ? (uint8_t)midi_ch : 0; }
static void midi_pc_out(void) { if (!(set_flags & SF_NO_SEND)) usb_midi_send((uint8_t)(0xC0u | midi_tx_ch()), (uint8_t)cur_preset, 0); }
static void midi_cc_out(uint32_t knob, uint32_t v) {
    if (!(set_flags & SF_NO_CC) && knob < 6) usb_midi_send((uint8_t)(0xB0u | midi_tx_ch()), (uint8_t)(knob == 5 ? 31u : 20u + knob), (uint8_t)(v * 127u / 100u));
}
static void midi_poll(void) {
    uint8_t m[3];
    while (usb_midi_get(m)) {
        if (midi_ch < 16 && (uint32_t)(m[0] & 15u) != midi_ch) continue;
        if (brw || ned) continue;
        const uint8_t type = m[0] & 0xF0u;
        if (type == 0xC0 && !(set_flags & SF_NO_RECV)) {
            if (m[1] < n_slots && preset_grp[m[1]] != NO_GRP) preset_select(m[1]);
        } else if (type == 0xB0 && !(set_flags & SF_NO_CC)) {
            const uint32_t c = m[1], v = m[2];
            if ((c >= 20 && c <= 24) || c == 31) {                  /* 31 = Patch-Pegel */
                const uint32_t k = c == 31 ? 5u : c - 20, par = knob_par[k];
                *par_ptr(par) = (uint16_t)(v * 100u / 127u);
                par_send(par); draw_knob_val(k); mark_dirty();
            } else if (c >= 25 && c <= 28) {
                const uint32_t bi = c == 25 ? B_NS : (c == 26 ? B_EQ : (c == 27 ? B_AMP : B_CAB));
                blk[bi].on = v >= 64u ? 1 : 0;
                if (bi == B_CAB) cab_sync();
                send_type(bi); draw_amp(); draw_cab(); draw_amp_params(); leds_update(); mark_dirty();
            } else if (c == 33) { if (!fx_only() != (v < 64u)) fx_only_set(v >= 64u);
            } else if ((c == 29 && n_amp) || (c == 30 && n_cab)) {
                const uint32_t bi = c == 29 ? B_AMP : B_CAB, n = c == 29 ? n_amp : n_cab;
                blk[bi].type = (uint8_t)(v % n);
                send_type(bi); draw_amp(); draw_cab(); mark_dirty();
            }
        }
    }
}
static void ped_set_mode(uint32_t m) {
    ped_mode = m ? 1u : 0u;                                         /* die Kalibrierung bleibt erhalten */
    ped_sync();
    draw_preset();
}


/* Einstellungen lesen/setzen (Editor):
 *   16 SGET -> 56 + 19 Bytes: eq_on cab_r ped_tgt flags midi_ch ped_mode view n_cab tun_hz_hi tun_hz_lo tun_conf tun_fresh in_trim+20
 *        drum_on pattern bpm_hi bpm_lo drum_level pattern_count (0 = DSP firmware older than v0.5 or not known yet)
 *        flags: 1 MIDI send PC AUS, 2 receive PC AUS, 4 CC AUS, 8 Cab-Sim AUS, 16 Grossanzeige; view: 0 normal, 1 Debug, 2 Tuner
 *   17 SSET id hi lo -> 57 status (0 ok, 1 ungueltig/nicht moeglich)
 *        id 0 EQ an, 1 CAB R (0 = wie links, 1..n_cab), 2 Pedal-Ziel (0 Ausgang, 1 Eingang), 3 MIDI send PC, 4 MIDI receive PC, 5 MIDI CC,
 *        6 Cab-Sim global, 7 Grossanzeige, 8 MIDI-Kanal (0..15, 16 = Omni), 9 Tuner an/aus, 10 Einstellungen+Presets im Flash speichern,
 *        11 Eingangspegel (dB + 20, 0..40), 12 drums on, 13 pattern, 14 tempo, 15 drum level */
static void sx_sget(void) {
    uint8_t d[24], *q = d;
    const uint32_t fresh = tun_ms && (uint32_t)(g_ms - tun_ms) < 600u && dbg == 2;
    *q++ = (uint8_t)blk[B_EQ].on; *q++ = (uint8_t)(cab_r & 0x7Fu); *q++ = (uint8_t)ped_tgt; *q++ = (uint8_t)(set_flags & SF_ALL);
    *q++ = (uint8_t)midi_ch; *q++ = (uint8_t)ped_mode; *q++ = (uint8_t)(dbg == 2 ? 2 : (dbg ? 1 : 0)); *q++ = (uint8_t)n_cab;
    *q++ = fresh ? (uint8_t)((tun_hz10 >> 7) & 0x7Fu) : 0; *q++ = fresh ? (uint8_t)(tun_hz10 & 0x7Fu) : 0; *q++ = fresh ? (uint8_t)(tun_conf & 0x7Fu) : 0; *q++ = (uint8_t)fresh;
    *q++ = (uint8_t)(in_trim + IN_TRIM_MAX);
    *q++ = (uint8_t)dr_on; *q++ = (uint8_t)dr_pat; *q++ = (uint8_t)(dr_bpm >> 7); *q++ = (uint8_t)(dr_bpm & 0x7Fu); *q++ = (uint8_t)dr_lvl;
    *q++ = dsp_ok() ? N_PATTERNS : 0;
    *q++ = (uint8_t)(rt_ver_ok && dsp_new()); *q++ = (uint8_t)hiss_st; *q++ = (uint8_t)(hiss_thr + HISS_THR);      /* since v0.30 */
    sx_reply(0x56, d, (uint32_t)(q - d));
}
/* ---- Mooer's memory chip (SPI flash on PB13 SCK, PB14 MISO, PB15 MOSI, CS PA3): READ ONLY ----
 * The original firmware keeps its presets, settings and IRs there. OpenGE150 does not use the chip, so they survive the installation and the
 * editor can save them in a file. Only these commands are ever sent: AB wake up, 9F identify, 03 read. None of them can change the chip.
 * The lines are shared with the LED register, which only takes over data with its own latch (PA2). Main loop only, like sr_send().
 *   35 enc7{op, addr u32} -> 75 enc7{status, data}   op 0: 3 bytes JEDEC id, 1: 256 bytes at addr, 2: CRC32 of the 4 KB at addr */
static uint8_t mm_xfer(uint32_t v) {
    uint32_t r = 0;
    for (uint32_t m = 0x80u; m; m >>= 1) {
        if (v & m) GPIO_BSRR(GPIOB_BASE) = 1u << 15; else GPIO_BRR(GPIOB_BASE) = 1u << 15;
        GPIO_BSRR(GPIOB_BASE) = 1u << 13;
        __asm__ volatile("nop\n nop\n nop\n nop");                   /* the input needs two clocks to get through the port */
        r = (r << 1) | rd(GPIOB_BASE, 14);
        GPIO_BRR(GPIOB_BASE) = 1u << 13;
    }
    return (uint8_t)r;
}
static void mm_begin(uint32_t cmd) { GPIO_BRR(GPIOB_BASE) = 1u << 13; GPIO_BRR(GPIOA_BASE) = 1u << 3; (void)mm_xfer(cmd); }
static void mm_end(void) { GPIO_BSRR(GPIOA_BASE) = 1u << 3; }
static void mm_cmd(const uint8_t *r, uint32_t rl) {
    static uint8_t d[1 + 256], o[6 + 300];
    const uint32_t op = rl == 5 ? r[0] : 0xFFu;
    const uint32_t a = rl == 5 ? (uint32_t)r[1] | ((uint32_t)r[2] << 8) | ((uint32_t)r[3] << 16) | ((uint32_t)r[4] << 24) : 0;
    uint32_t n = 1;
    d[0] = 0;
    cfg_in_pullup(GPIOB_BASE, 14);                                   /* no chip reads as FF */
    if (op == 0) {
        mm_begin(0xABu); mm_end(); delay_ms(1);
        mm_begin(0x9Fu);
        for (uint32_t i = 0; i < 3; i++) d[n++] = mm_xfer(0);
        mm_end();
    } else if ((op == 1 || op == 2) && a < 0x1000000u && !(a & (op == 1 ? 0xFFu : 0xFFFu))) {
        mm_begin(0x03u); (void)mm_xfer(a >> 16); (void)mm_xfer(a >> 8); (void)mm_xfer(a);
        if (op == 1) for (uint32_t i = 0; i < 256; i++) d[n++] = mm_xfer(0);
        else {
            uint32_t c = 0xFFFFFFFFu;
            for (uint32_t i = 0; i < 4096; i++) {
                c ^= mm_xfer(0);
                for (uint32_t k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
            }
            c = ~c;
            for (uint32_t i = 0; i < 4; i++) d[n++] = (uint8_t)(c >> (8 * i));
        }
        mm_end();
    } else d[0] = 1;
    o[0] = 0xF0; o[1] = 0x7D; o[2] = 'O'; o[3] = 'G'; o[4] = 0x75;
    uint32_t k = 5; k += enc7(d, n, &o[5]); o[k++] = 0xF7;
    usb_sysex_send(o, (int)k);
}

static uint8_t sx_sset(uint32_t id, uint32_t v) {
    switch (id) {
    case 0: return sx_set(B_EQ, 0, v ? 1u : 0u);
    case 1:
        if (v > n_cab) return 1;
        cab_r = v; send_cab_r(); draw_cab(); mark_dirty(); return 0;
    case 2: ped_tgt = v ? 1u : 0u; send_frame(0xFB, 0x87, ped_tgt); mark_dirty(); return 0;
    case 3: case 4: case 5: {
        const uint32_t bit = id == 3 ? SF_NO_SEND : (id == 4 ? SF_NO_RECV : SF_NO_CC);
        if (v) set_flags &= ~bit; else set_flags |= bit;
        set_changed = 1; return 0;
    }
    case 6: return sx_set(B_CAB, 0, v ? 1u : 0u);
    case 7:
        if (v) set_flags |= SF_BIG; else set_flags &= ~SF_BIG;
        set_changed = 1; edit_until = 0;
        if (!MODAL()) draw_all();
        return 0;
    case 8: if (v > 16) return 1; midi_ch = v; set_changed = 1; return 0;
    case 9:
        if (v) { if (dbg == 2) return 0; if (dbg || stm || brw || ned) return 1; tun_open(); }
        else if (dbg == 2) tun_close();
        return 0;
    case 10: return presets_commit() ? 1 : 0;
    case 11: if (v > 2u * IN_TRIM_MAX) return 1; in_trim = (int32_t)v - IN_TRIM_MAX; send_in_trim(); set_changed = 1; if (stm) stm_draw(); return 0;
    case 12: case 13: case 14: case 15: return drum_set(id, v);
    case 16: case 17: { const uint8_t r = hiss_set(id - 16u, v); if (!r && stm) stm_draw(); return r; }
    case 18: if (v > 1) return 1; fx_only_set(v); if (stm) stm_draw(); return 0;
    default: return 1;
    }
}

/* Groups (since v0.31). 7F = no group, a free slot.
 *   1C 7F -> 5C slots groups, then the group of every slot      1C g -> 5C g + 16 characters, all spaces = no such group
 *   1D 0 g name[16] -> 5D status   name or rename a group; all spaces removes it, refused while presets are in it
 *   1D 1 slot g     -> 5D status   put a slot into a group, or 7F = free it. Stored with COMMIT, like the presets */
static uint32_t sx_groups(const uint8_t *in, uint32_t n) {
    if (in[4] == 0x1C && n == 7 && in[5] == 0x7Fu) {
        uint8_t d[2 + N_PRESETS];
        d[0] = (uint8_t)n_slots; d[1] = N_GROUPS;
        for (uint32_t i = 0; i < n_slots; i++) d[2 + i] = preset_grp[i] & 0x7Fu;
        sx_reply(0x5C, d, 2u + n_slots);
    } else if (in[4] == 0x1C && n == 7 && in[5] < N_GROUPS) {
        uint8_t d[17]; d[0] = in[5];
        for (uint32_t k = 0; k < 16; k++) d[1 + k] = (uint8_t)grp_name[in[5]][k];
        sx_reply(0x5C, d, sizeof d);
    } else if (in[4] == 0x1D && n >= 8) {
        uint8_t st = 1;
        if (n_slots == N_OLD) st = 1;                               /* nowhere to store them */
        else if (in[5] == 0 && n == 24 && in[6] < N_GROUPS) {
            uint32_t blank = 1;
            for (uint32_t k = 0; k < 16; k++) if (in[7 + k] != ' ') blank = 0;
            if (!blank || !grp_count(in[6], n_slots)) { grp_set_name(in[6], (const char *)&in[7]); st = 0; }
        } else if (in[5] == 1 && n == 9 && in[6] < n_slots && (in[7] == 0x7Fu || grp_used(in[7]))) {
            preset_grp[in[6]] = in[7] == 0x7Fu ? NO_GRP : in[7]; st = 0;
        }
        if (!st) { if (scr_shows(SCR_GRP)) gr_open(0); else if (scr_shows(SCR_MAIN)) draw_preset(); }
        sx_reply(0x5D, &st, 1);
    } else return 0;
    return 1;
}

/* 18 FXGET, 19 FXSET, 1A FXPUT, 1B LOOP: docs/EFFECTS_LOOPER.md. Record = 5 x (on type p0_hi p0_lo p1 p2) */
static void rx_poll(void);
static uint32_t sx_effects(const uint8_t *in, uint32_t n) {         /* 1 = answered */
    if (in[4] == 0x18 && n >= 7 && (in[5] < n_slots || in[5] == 0x7Fu)) {
        uint8_t d[1 + 6 * N_FX], *q = d;
        *q++ = dsp_ok() ? (dsp_old() ? 1 : dsp_new() ? 3 : 2) : 0;
        for (uint32_t e = 0; e < N_FX; e++) {
            Fx f;
            if (in[5] == 0x7Fu) fx_live(e, &f); else f = preset_fx[in[5]][e];
            *q++ = f.on; *q++ = f.type; *q++ = (uint8_t)(f.p0 >> 7); *q++ = (uint8_t)(f.p0 & 0x7Fu); *q++ = f.p1; *q++ = f.p2;
        }
        sx_reply(0x58, d, sizeof d);
    } else if (in[4] == 0x19 && n >= 10) {
        const uint8_t st = fx_set(in[5], in[6], ((uint32_t)in[7] << 7) | in[8]);
        sx_reply(0x59, &st, 1);
    } else if (in[4] == 0x1A) {
        Fx f[N_FX];
        uint8_t st = (dsp_ok() && n == 7u + 6u * N_FX && in[5] < n_slots) ? 0 : 1;
        for (uint32_t e = 0; e < N_FX && !st; e++) {                 /* check everything first: a bad record changes nothing */
            const uint8_t *s = &in[6 + 6 * e];
            f[e].on = s[0]; f[e].type = s[1]; f[e].p0 = (uint16_t)((uint32_t)s[2] << 7 | s[3]); f[e].p1 = s[4]; f[e].p2 = s[5];
            if (!fx_valid(e, &f[e])) st = 1;
        }
        if (!st) {
            for (uint32_t e = 0; e < N_FX; e++) preset_fx[in[5]][e] = f[e];
            if (in[5] == cur_preset) preset_select(cur_preset);      /* like PSET: the current preset is loaded again */
        }
        sx_reply(0x5A, &st, 1);
    } else if (in[4] == 0x1B && n >= 9) {
        const uint32_t a = in[5], st0 = lp_state, fl0 = lp_flags;
        uint8_t st = 0;
        if (a == 5) st = loop_set_level(((uint32_t)in[6] << 7) | in[7]);
        else if (a) {
            st = loop_act(a);
            const uint32_t t0 = g_ms;                                /* the DSP reports the new state within a few ms */
            while (!st && lp_state == st0 && lp_flags == fl0 && !(a > 1 && st0 == 1) && !(a == 3 && !fl0) && !(a == 2 && st0 == 5) && (uint32_t)(g_ms - t0) < 40u) { delay_ms(1); rx_poll(); }
        }
        const uint32_t pos = lp_pos_now(), len = lp_len_now();
        const uint8_t d[8] = {st, (uint8_t)lp_state, (uint8_t)(pos >> 7), (uint8_t)(pos & 0x7Fu), (uint8_t)(len >> 7), (uint8_t)(len & 0x7Fu), (uint8_t)lp_lvl, (uint8_t)(lp_state ? lp_flags : 0u)};
        sx_reply(0x5B, d, sizeof d);
    } else return 0;
    return 1;
}

static uint32_t sx_last_ms, sx_rt_ms;       /* letzter SysEx-Befehl; letzter durchgereichter RT-Rahmen (Upload) */
static void sysex_service(void) {
    static uint8_t in[400], raw[320], rep[320], out[400];
    int n = usb_sysex_get(in, sizeof in);
    if (n < 6 || in[0] != 0xF0 || in[1] != 0x7D || in[2] != 'O' || in[3] != 'G') {
        return;
    }
    sx_last_ms = g_ms;
    if (in[4] == 0x01) {
        static const uint8_t r[] = {0xF0, 0x7D, 'O', 'G', 0x41, FW_VMAJOR, FW_VMINOR, 0xF7}; /* GD32-Firmware-Version */
        usb_sysex_send(r, sizeof r);
    } else if (in[4] == 0x02) {
        sx_status();
    } else if (in[4] == 0x03 && n >= 8) {
        uint8_t d[24], k = 0;
        const char *s = in[5] == 0 ? (in[6] < n_amp ? nm_amp[in[6]] : "") : (in[6] < n_cab ? nm_cab[in[6]] : "");
        while (s[k] && k < 23) { d[k] = (uint8_t)s[k] & 0x7Fu; k++; }
        sx_reply(0x43, d, k);
    } else if (in[4] == 0x10 && n >= 10) {
        uint8_t st = sx_set(in[5], in[6], ((uint32_t)in[7] << 7) | in[8]);
        sx_reply(0x50, &st, 1);
    } else if (in[4] == 0x11 && n >= 9) {
        uint32_t v = ((uint32_t)in[6] << 7) | in[7];
        uint8_t st = 0;
        if (in[5] == 0) { ped_set_mode(v ? 1 : 0); mark_dirty(); } else if (in[5] == 1) ped_reset(); else st = 1;
        sx_reply(0x51, &st, 1);
    } else if (in[4] == 0x04 && n >= 7) {                       /* PGET idx -> 44 + 30 Bytes */
        uint8_t d[32], k = 0;
        if (in[5] < n_slots) {
            const Preset *p = &presets[in[5]];
            for (uint32_t c = 0; c < 16; c++) d[k++] = (uint8_t)p->name[c] & 0x7Fu;
            d[k++] = p->amp_on; d[k++] = p->model; d[k++] = p->cab_on; d[k++] = p->ir; d[k++] = p->ns_on;
            for (uint32_t c = 0; c < 6; c++) d[k++] = p->a[c];
            for (uint32_t c = 0; c < 3; c++) d[k++] = p->g[c];
            d[k++] = p->rsv[0] & 7u; d[k++] = p->rsv[1] & 0x7Fu;                 /* bit0 EQ aus, bit1 Pedal-Ziel Eingang, bit2 Pedal an; CAB R */
        }
        sx_reply(0x44, d, k);
    } else if (in[4] == 0x12 && n >= 37) {                      /* PSET idx + 30 Bytes -> 52 status */
        uint8_t st = 1;
        if (in[5] < n_slots) {
            Preset *p = &presets[in[5]];
            const uint8_t *s = &in[6];
            for (uint32_t c = 0; c < 16; c++) p->name[c] = (char)s[c];
            p->amp_on = s[16] & 1u; p->model = s[17]; p->cab_on = s[18] & 1u; p->ir = s[19]; p->ns_on = s[20] & 1u;
            for (uint32_t c = 0; c < 6; c++) p->a[c] = s[21 + c] > 100 ? 100 : s[21 + c];
            for (uint32_t c = 0; c < 3; c++) p->g[c] = s[27 + c] > 100 ? 100 : s[27 + c];
            if (n >= 39) { p->rsv[0] = s[30] & 7u; p->rsv[1] = s[31] & 0x7Fu; }     /* optional: EQ aus / Pedal-Ziel, CAB R */
            if (in[5] == cur_preset) preset_select(cur_preset);
            st = 0;
        }
        sx_reply(0x52, &st, 1);
    } else if (in[4] == 0x13 && n >= 7) {                       /* PSEL idx -> 53 status */
        uint8_t st = in[5] < n_slots ? 0 : 1;
        if (!st) preset_select(in[5]);
        sx_reply(0x53, &st, 1);
    } else if (in[4] == 0x14) {                                 /* COMMIT -> 54 status */
        uint8_t st = (uint8_t)presets_commit();
        if (!st) { if (!preset_dirty) draw_preset(); show_msg("Presets saved", GREEN); }
        sx_reply(0x54, &st, 1);
    } else if (in[4] == 0x15 && n >= 7) {                       /* PCAP idx: aktuellen Zustand in Slot idx (ohne Flash) -> 55 */
        uint8_t st = in[5] < n_slots ? 0 : 1;
        if (!st) { blk_to_preset(in[5]); if (in[5] == cur_preset) { preset_dirty = 0; draw_preset(); } }
        sx_reply(0x55, &st, 1);
    } else if (in[4] == 0x16) {
        sx_sget();
    } else if (in[4] == 0x17 && n >= 9) {
        uint8_t st = sx_sset(in[5], ((uint32_t)in[6] << 7) | in[7]);
        sx_reply(0x57, &st, 1);
    } else if (in[4] >= 0x18 && in[4] <= 0x1B && in[n - 1] == 0xF7 && sx_effects(in, (uint32_t)n)) {
        /* answered */
    } else if ((in[4] == 0x1C || in[4] == 0x1D) && in[n - 1] == 0xF7 && sx_groups(in, (uint32_t)n)) {
        /* answered */
    } else if (in[4] >= 0x30 && in[4] <= 0x34 && in[n - 1] == 0xF7) {
        const uint32_t rl = dec7(&in[5], (uint32_t)n - 6u, raw);
        fw_cmd(in[4], raw, rl);
    } else if (in[4] == 0x35 && in[n - 1] == 0xF7) {
        const uint32_t rl = dec7(&in[5], (uint32_t)n - 6u, raw);
        mm_cmd(raw, rl);
    } else if (in[4] == 0x20 && in[n - 1] == 0xF7) {
        uint32_t rl = dec7(&in[5], (uint32_t)n - 6u, raw);
        uint32_t al = rt_transact(raw, rl, rep, sizeof rep, 1500);
        sx_rt_ms = g_ms;
        if (rl >= 2 && (raw[1] == 0x13 || raw[1] == 0x11)) names_dirty = 1;       /* Paket geaendert -> Namen neu holen */
        out[0] = 0xF0; out[1] = 0x7D; out[2] = 'O'; out[3] = 'G';
        uint32_t o = 5;
        if (al) {
            out[4] = 0x21;
            o += enc7(rep, al, &out[5]);
        } else {
            out[4] = 0x7F;
            out[o++] = 0x20;
        }
        out[o++] = 0xF7;
        usb_sysex_send(out, (int)o);
    } else {
        uint8_t r[] = {0xF0, 0x7D, 'O', 'G', 0x7F, in[4], 0xF7}; /* unbekanntes Kommando */
        usb_sysex_send(r, sizeof r);
    }
}

/* A control was touched: show the edit view, or keep it for longer. 1 = it was not there yet: nobody could see what is selected, so this touch changes nothing else */
static uint32_t edit_touch(void) {
    if (MODAL()) return 0;
    const uint32_t was = edit_until;
    edit_until = (g_ms + EDIT_MS) | 1u;
    if (was) return 0;
    if (set_flags & SF_BIG) draw_all(); else draw_top();
    return 1;
}
static uint32_t lp_evt;                      /* looper state changed: draw it */
static void rx_poll(void) {
    static uint8_t win[4];
    while (rxr != rxw) {
        uint8_t b = rxbuf[rxr++ & (RXBUF - 1)];
        win[0] = win[1];
        win[1] = win[2];
        win[2] = win[3];
        win[3] = b;
        if (win[0] == 0xE5 && win[1] < 0x80 && win[2] < 0x80 && win[3] < 0x80) {   /* Pegelrahmen */
            m_in = win[1]; m_out = win[2]; m_fl = win[3]; m_ms = g_ms; rx_e5++;
        }
        if (win[0] == 0xE7 && win[1] < 0x80 && win[2] < 0x80 && win[3] < 0x80) { tun_hz10 = ((uint32_t)win[1] << 7) | win[2]; tun_conf = win[3]; tun_ms = g_ms | 1u; }   /* Tuner */
        if (win[0] == 0xE8 && win[1] < 0x80 && win[2] < 0x80 && win[3] == 0) {                        /* RT-Version */
            if (!rt_ver_ok || rt_vmaj != win[1] || rt_vmin != win[2]) { rt_vmaj = win[1]; rt_vmin = win[2]; rt_ver_ok = 1; for (uint32_t e = 0; e < N_FX; e++) if (blk[fx_blk[e]].type >= fx_ntype5[e]) send_type(fx_blk[e]); if (!dsp_ok()) dr_on = lp_state = 0; if (stm) stm_draw(); else if (scr_shows(scr) && scr) scr_draw(); }
        }
        if (win[0] == 0xE9 && win[1] < 6 && win[2] < 0x80 && win[3] < 0x80) {                        /* looper: state, position, flags */
            const uint32_t ch = win[1] != lp_state || win[3] != lp_flags;
            if (win[1] == 2 && lp_state != 2) lp_t0 = g_ms;
            lp_state = win[1]; lp_pos = win[2]; lp_flags = win[3] & 3u;
            if (lp_state < 2) lp_len = 0;
            if (ch) lp_evt = 1;
        }
        if (win[0] == 0xEA && win[1] < 0x80 && win[2] < 0x80 && win[3] == 0) lp_len = (uint32_t)win[1] << 7 | win[2];   /* loop length, 0.1 s */
        if (win[0] == 0xE6 && win[1] < 0x80 && win[2] < 0x80 && win[3] == 0) m_load = win[1];   /* Rechenlast in % */
        if (win[0] == 0xAA && win[1] == 0xAA && win[2] == 0 && win[3] == 0) {
            rt_ok = 0; /* triggert (erneutes) Laden */
            hs_tries = 0xFFFFu;
            names_dirty = 1;
            rt_ver_ok = 0; lp_state = lp_flags = lp_len = 0; lp_evt = 1;   /* the DSP restarted: a loop is gone, its version is asked again */
        }
    }
}

static const uint8_t mat_row_pin[2] = {7, 5};
static uint32_t last_dbg;

/* The right footswitch sets the length of a loop, so its edge is looked for more often than once per main loop and the looper is told at
 * once; a contact that bounces is ignored for 25 ms. Everything else is done by the main loop. */
static uint8_t f2_now = 1;
static uint32_t f1_ms, f2_ms, lp_foot;         /* lp_foot: 1 = refused, 2 = leave the looper */
static void foot_fast(void) {
    const uint8_t v = (uint8_t)rd(GPIOB_BASE, 11);
    if (v == f2_now || (uint32_t)(g_ms - f2_ms) < 25u) return;
    f2_now = v; f2_ms = g_ms;
    if (v || !scr_shows(SCR_LOOP)) return;
    if (!rd(GPIOA_BASE, 8)) lp_foot = 2;
    else if (loop_act(1)) lp_foot = 1;
}
static void scan_wait(void) { foot_fast(); delay_ms(1); foot_fast(); delay_ms(1); foot_fast(); }   /* 2 ms for the button matrix */

int main(void) {
    clock_init();
    SYST_RVR = 72000 - 1;
    SYST_CVR = 0;
    SYST_CSR = 7; /* Prozessortakt, IRQ an, enable */

    RCC_APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN | RCC_APB2ENR_IOPCEN | RCC_APB2ENR_IOPDEN |
                   RCC_APB2ENR_AFIOEN;
    AFIO_MAPR = (AFIO_MAPR & ~(7u << 24)) | (4u << 24); /* SWD aus: PA13/PA14 sind LEDs */

    GPIO_BRR(GPIOA_BASE) = 1u << 15;
    GPIO_CRH(GPIOA_BASE) = (GPIO_CRH(GPIOA_BASE) & ~(0xFu << 28)) | (0x2u << 28);
    GPIO_CRL(GPIOB_BASE) = 0x33333333u;
    GPIO_CRH(GPIOB_BASE) = (GPIO_CRH(GPIOB_BASE) & ~0xFFu) | 0x33u;
    GPIO_CRH(GPIOC_BASE) = (GPIO_CRH(GPIOC_BASE) & ~(0xFFFu << 20)) | (0x222u << 20);

    cfg_out(GPIOB_BASE, 13);
    cfg_out(GPIOB_BASE, 15);
    GPIO_BRR(GPIOB_BASE) = (1u << 13) | (1u << 15);
    GPIO_BSRR(GPIOA_BASE) = (1u << 2) | (1u << 3) | (1u << 7);
    cfg_out(GPIOA_BASE, 2);
    cfg_out(GPIOA_BASE, 3);
    static const uint8_t direct[5] = {4, 5, 6, 13, 14};
    for (uint32_t k = 0; k < 5; k++) {
        GPIO_BRR(GPIOA_BASE) = 1u << direct[k];
        cfg_out(GPIOA_BASE, direct[k]);
    }
    cfg_out(GPIOA_BASE, 7);
    GPIO_BSRR(GPIOC_BASE) = 1u << 5;
    cfg_out(GPIOC_BASE, 5);
    cfg_in_pullup(GPIOD_BASE, 2);
    cfg_in_pullup(GPIOC_BASE, 4);
    cfg_in_pullup(GPIOC_BASE, 12);
    cfg_in_pullup(GPIOA_BASE, 0);
    cfg_in_pullup(GPIOA_BASE, 1);
    cfg_in_pullup(GPIOC_BASE, 3);
    cfg_in_pullup(GPIOC_BASE, 6);
    cfg_in_pullup(GPIOC_BASE, 7);
    cfg_in_pullup(GPIOC_BASE, 8);
    cfg_in_pullup(GPIOA_BASE, 8);
    cfg_in_pullup(GPIOB_BASE, 11);
    {
        Pin p = {GPIOC_BASE, 2};
        cfg_mode(&p, 0x0u); /* PC2 analog */
        Pin q = {GPIOC_BASE, 1};
        cfg_mode(&q, 0x0u); /* PC1 analog (Pedal, ungeprueft) */
    }

    presets_init();
    preset_to_blk(cur_preset);
    lcd_init();
    fill_rect(0, 0, 320, 240, BLACK);                       
    /* Splashscreen: Wortmarke, solange der Rest startet */
    const uint32_t splash_t0 = g_ms;
    box(&FXL, 0, 70, 142, 42, RIGHT, "Open", C_AMP, BLACK);
    box(&FXL, 148, 70, 172, 42, LEFT, "GE150", WHITE, BLACK);
    rect(40, 122, 240, 3, C_AMP);
    box(FSMALL, 0, 134, 320, 20, MID, "Open firmware for the Mooer GE150", GREY, BLACK);
    { char vs[12], *vo = vs; *vo++ = 'v'; vo = ap_ver(vo); *vo = 0; box(FSMALL, 0, 214, 320, 16, MID, vs, GREY, BLACK); }
    adc_init();
    uart_init();
    leds_update();
    while ((uint32_t)(g_ms - splash_t0) < 1500u) { }
    fill_rect(0, 0, 320, 240, BLACK);
    draw_all();
    /* D+-Pull-up ist fest verdrahtet: Trennung erzwingen, indem PA12 (D+) kurz aktiv auf Low gezogen wird.
     * Sonst merkt der Host den Wechsel Bootloader -> App nicht und enumeriert nicht neu. */
    GPIO_BRR(GPIOA_BASE) = 1u << 12;
    GPIO_CRH(GPIOA_BASE) = (GPIO_CRH(GPIOA_BASE) & ~(0xFu << 16)) | (0x2u << 16);   /* PA12 Ausgang PP 2 MHz, Low */
    delay_ms(60);
    GPIO_CRH(GPIOA_BASE) = (GPIO_CRH(GPIOA_BASE) & ~(0xFu << 16)) | (0x4u << 16);   /* PA12 wieder floating (USB) */
    usb_init();

    uint32_t last_hs = 0, last_adc = 0, last_usb = 0, last_meter = 0;
    static uint8_t bo = 1, bu = 1, fl = 1, fr = 1, mrow[6] = {1, 1, 1, 1, 1, 1};

    while (1) {
        g_heartbeat++;
        rx_poll();
        sysex_service();
        if ((uint32_t)(g_ms - last_usb) >= 250u) {
            last_usb = g_ms;
            draw_usb();
        }

        /* Handshake */
        if (!rt_ok) {
            if (hs_tries == 0xFFFFu) {
                delay_ms(20);
                send_all();
                ped_sync();                                          /* send_all setzt das Pedal auf voll */
                rt_ok = 1;
                hs_tries = 0;
                draw_status();
            } else if (g_ms - last_hs >= 100) {
                last_hs = g_ms;
                hs_tries = hs_tries >= 99 ? 1 : hs_tries + 1;
                send_frame(0xFB, 0x86, 1);
                draw_status();
            }
        }

        /* Encoder oben: Wert des gewaehlten Felds (Modell, Cab-IR oder Regler); ganze Rasten seit dem letzten Durchlauf */
        int32_t su = enc_take(&enc_u);
        if (su && dbg == 2) tun_close();
        if (su && edit_touch()) su = 0;
        if (su && ned) {
            ned_step((int)su);
        } else if (su && brw) {
            brw_step((int)su);
        } else if (su && stm) {
            stm_change((int)su, 0);
        } else if (su && dbg) {
            /* debug view: nothing to turn */
        } else if (su && scr == SCR_FX) {
            fx_turn(fx_f / 4u, fx_f % 4u, (int)su);
        } else if (su && scr == SCR_DRUM) {
            const int32_t as = su < 0 ? -su : su, st = su * (as >= 4 ? 4 : (as >= 2 ? 2 : 1));
            if (dr_sel == 1) { const int32_t t = ((int32_t)dr_pat + su) % (int32_t)N_PATTERNS; drum_try(13, (uint32_t)(t < 0 ? t + (int32_t)N_PATTERNS : t)); }
            else {
                const int32_t lo = dr_sel ? 0 : (int32_t)BPM_MIN, hi = dr_sel ? 100 : (int32_t)BPM_MAX, v = (int32_t)(dr_sel ? dr_lvl : dr_bpm) + st;
                drum_try(dr_sel ? 15 : 14, (uint32_t)(v < lo ? lo : (v > hi ? hi : v)));
            }
        } else if (su && scr == SCR_LEARN) {
            ln_turn(su);
        } else if (su && scr == SCR_GRP) {
            gr_step(su);
        } else if (su && scr == SCR_LOOP) {
            const int32_t v = (int32_t)lp_lvl + su * 2;
            if (loop_set_level((uint32_t)(v < 0 ? 0 : (v > 100 ? 100 : v)))) loop_try(0);   /* not available: say why */
        } else if (su) {
            if (sel_par >= F_FX) {
                fx_turn(sel_par - F_FX, 0, (int)su);             /* effect block: type */
            } else
            if (sel_par == 8) {                                  /* rechte IR: 0 = wie links, 1..n = IR */
                const int32_t n = (int32_t)n_cab + 1;
                int32_t t = ((int32_t)cab_r + su) % n;
                if (t < 0) t += n;
                cab_r = (uint32_t)t;
                send_cab_r(); draw_cab(); mark_dirty();
            } else if (sel_par < 2) {
                const uint32_t cab = sel_par == 1, bi = cab ? B_CAB : B_AMP;
                const int32_t n = (int32_t)(cab ? n_cab : n_amp);
                if (n) {
                    int32_t t = ((int32_t)blk[bi].type + su) % n;
                    if (t < 0) t += n;
                    blk[bi].type = (uint8_t)t;
                    send_type(bi);
                    if (cab) draw_cab(); else draw_amp();
                    mark_dirty();
                }
            } else {
                const uint32_t k = sel_knob_par();
                const int32_t as = su < 0 ? -su : su, mult = as >= 4 ? 4 : (as >= 2 ? 2 : 1);   /* schnelles Drehen beschleunigt */
                int32_t v = (int32_t)*par_ptr(k) + su * mult;
                if (v < 0) v = 0;
                if (v > 100) v = 100;
                *par_ptr(k) = (uint16_t)v;
                par_send(k);
                draw_knob_val(sel_par - 2);
                mark_dirty();
                midi_cc_out(sel_par - 2, (uint32_t)v);
            }
        }
        /* Encoder unten: Feld waehlen (positiv = naechstes Feld) */
        int32_t sl = enc_take(&enc_l);
        if (sl && dbg == 2) tun_close();
        if (sl && edit_touch()) sl = 0;
        if (sl && ned) {
            ned_move((int)sl);
        } else if (sl && brw) {
            /* Browser: unterer Encoder macht nichts */
        } else if (sl && stm) {
            int32_t c = ((int32_t)stm_sel + sl) % N_SET;
            if (c < 0) c += N_SET;
            stm_sel = (uint32_t)c; stm_draw();
        } else if (sl && dbg) {
            /* debug view: nothing to turn */
        } else if (sl && scr == SCR_FX) {                        /* runs through all fields of all five blocks */
            const uint32_t old = fx_f, n = 4u * N_FX;
            fx_f = (uint32_t)(((int32_t)fx_f + sl % (int32_t)n + (int32_t)n) % (int32_t)n);
            if (old / 4u != fx_f / 4u) fx_draw(); else { fx_field(old % 4u); fx_field(fx_f % 4u); }
        } else if (sl && scr == SCR_DRUM) {
            const uint32_t old = dr_sel;
            dr_sel = (uint32_t)(((int32_t)dr_sel + sl % 3 + 3) % 3);
            drum_field(old); drum_field(dr_sel);
        } else if (sl && scr == SCR_LEARN) {
            ln_pick(sl);
        } else if (sl && scr == SCR_GRP) {
            gr_step(sl);
        } else if (sl && scr == SCR_LOOP) {
            /* looper: nothing to select */
        } else if (sl) {
            sel_move((int)sl);
        }
        /* Encoder-Taster oben: Browser oeffnen (Modelle, bei gewaehlter Cab-IR die IRs); im Browser: laden */
        uint8_t t1 = (uint8_t)rd(GPIOC_BASE, 3);
        if (t1 != bo) {
            bo = t1;
            if (!t1 && dbg == 2) {
                tun_close();
            } else if (!t1 && ned) {
                ned_close(1);
            } else if (!t1 && brw) {
                brw_close(1);
            } else if (!t1 && stm) {
                stm_change(0, 1);
            } else if (!t1 && scr == SCR_FX) {
                fx_try(fx_f / 4u, 0, blk[fx_blk[fx_f / 4u]].on ? 0 : 1);
            } else if (!t1 && scr == SCR_DRUM) {
                drum_try(12, !dr_on);
            } else if (!t1 && scr == SCR_LEARN) {
                ln_play();
            } else if (!t1 && scr == SCR_GRP) {
                gr_press();
            } else if (!t1 && scr == SCR_LOOP) {
                loop_try(1);
            } else if (!t1 && !dbg && sel_par >= F_FX) {
                edit_until = (g_ms + EDIT_MS) | 1u;              /* coming back: the edit view, to see what was chosen */
                fx_open((sel_par - F_FX) * 4u);
            } else if (!t1 && !dbg) {
                edit_until = (g_ms + EDIT_MS) | 1u;
                brw_open(sel_par == 8 ? 2u : (sel_par == 1 ? 1u : 0u));
            }
        }
        /* Encoder-Taster unten: Block des gewaehlten Felds an/aus (Modell/Regler: NAM, Gate: Gate, Cab-IR: Cab) */
        uint8_t t2 = (uint8_t)rd(GPIOC_BASE, 6);
        if (t2 != bu) {
            bu = t2;
            if (!t2 && dbg == 2) {
                tun_close();
            } else if (!t2 && ned) {
                ned_close(0);                                    /* unten klicken: Editor abbrechen */
            } else if (!t2 && brw) {
                brw_close(0);                                    /* unten klicken: Browser abbrechen */
            } else if (!t2 && stm) {
                stm_close();
            } else if (!t2 && scr) {
                if (!dbg) { if (scr == SCR_LEARN) ln_back(); else if (scr == SCR_GRP) gr_back(); else scr_close(); }
            } else if (!t2 && !dbg && edit_touch()) {
                /* first click: only shows the edit view */
            } else if (!t2 && !dbg && sel_par >= F_FX) {
                fx_try(sel_par - F_FX, 0, blk[field_blk(sel_par)].on ? 0 : 1);
            } else if (!t2 && !dbg && fx_only() && (field_blk(sel_par) == B_AMP || field_blk(sel_par) == B_CAB) && sel_par != 7) {
                show_msg("FX only is on. Hold PLAY to end it", C_FX);
            } else if (!t2 && !dbg && sel_par == 8) {
                cab_r = cab_r ? 0 : (uint32_t)blk[B_CAB].type + 1u;   /* rechts getrennt / wie links */
                send_cab_r(); draw_cab(); mark_dirty();
            } else if (!t2 && !dbg) {
                if (sel_par != 7) {                              /* Patch-Pegel hat keinen Schalter */
                    const uint32_t bi = field_blk(sel_par);       /* model, gain: AMP; gate; bass..treble: EQ; IR: CAB */
                    blk[bi].on ^= 1u;
                    if (bi == B_CAB) cab_sync();
                    send_type(bi);
                    draw_amp(); draw_cab(); draw_amp_params();
                    leds_update();
                    mark_dirty();
                }
            }
        }
        /* Footswitches. Main view and effects: left = preset down, held = tuner; right = preset up, held = looper (both on release); both = groups.
         * Groups: left and right = up and down, both = play.
         * Drums: left = tap tempo, right = start/stop. Looper: right = main action at once (foot_fast), left see below. */
        static uint32_t fl_t0, fl_pend, fr_t0, fr_pend;
        const uint32_t menu = dbg || stm || brw || ned, feet = menu ? 0 : (scr == SCR_DRUM ? 2u : (scr == SCR_LOOP ? 3u : scr == SCR_LEARN ? 4u : scr == SCR_GRP ? 5u : 1u));
        foot_fast();
        const uint8_t f1 = (uint8_t)rd(GPIOA_BASE, 8), f2 = f2_now;
        if (f1 != fl && (uint32_t)(g_ms - f1_ms) >= 25u) {
            fl = f1; f1_ms = g_ms;
            if (!f1) {
                fl_t0 = g_ms; fl_pend = 0;
                if (dbg == 2) tun_close();
                else if ((feet == 1u || feet == 5u) && !fr) { fr_pend = 0; gr_feet(); }       /* both */
                else if (feet == 1u || feet == 5u) fl_pend = feet;
                else if (feet == 2u) { const uint32_t ms = tap_ms(); if (ms) tap_drums(ms); }
                else if (feet == 4u) ln_foot(0);
                else if (feet == 3u) { if (lp_state == 2) loop_try(2); else if (lp_state > 2) fl_pend = 3; }   /* recording: the moment counts */
            } else if (fl_pend == 1u && feet == 1u) {
                preset_step(-1);
            } else if (fl_pend == 5u && feet == 5u) {
                gr_step(-1);
            } else if (fl_pend == 3u && feet == 3u && lp_state != 5) {
                loop_try(2);
            }
            if (f1) { fl_pend = 0; if (lp_hold) { lp_hold = 0; if (scr_shows(SCR_LOOP)) loop_foot(); } }
        }
        if (fl_pend == 1u && !fl && (uint32_t)(g_ms - fl_t0) >= 700u) {
            fl_pend = 0;
            if (!menu) tun_open();
        }
        if (fl_pend == 3u && !fl && feet == 3u) {
            const uint32_t t = (uint32_t)(g_ms - fl_t0);
            if (lp_state != 5) { if (t >= LP_UNDO_MS) { fl_pend = 0; loop_try(3); } }
            else if (t >= LP_CLEAR_MS) { fl_pend = 0; lp_hold = 0; loop_try(4); loop_foot(); }
            else if (t >= 400u) { const uint32_t h = 4u + (t - 400u) * 24u / (LP_CLEAR_MS - 400u) * 4u; if (h != lp_hold) { lp_hold = h; loop_foot(); } }
        }
        if (f2 != fr) {
            fr = f2;
            if (!f2) {
                fr_t0 = g_ms; fr_pend = 0;
                if (dbg == 2) tun_close();
                else if ((feet == 1u || feet == 5u) && !fl) { fl_pend = 0; gr_feet(); }
                else if (feet == 1u || feet == 5u) fr_pend = feet;
                else if (feet == 2u) drum_try(12, !dr_on);
                else if (feet == 4u) ln_foot(1);
            } else if (fr_pend) {
                if (feet == 1u && fr_pend == 1u) preset_step(1); else if (feet == 5u && fr_pend == 5u) gr_step(1);
                fr_pend = 0;
            }
        }
        if (fr_pend == 1u && !f2 && (uint32_t)(g_ms - fr_t0) >= 700u) {
            fr_pend = 0;
            if (feet == 1u) scr_open(SCR_LOOP);
        }
        if (lp_foot) {                                               /* set by foot_fast() */
            const uint32_t w = lp_foot; lp_foot = 0;
            if (w == 2u) { fl_pend = 0; scr_close(); }
            else show_msg(dsp_ok() ? "Looper memory not available" : MSG_DSP, AMBER);
        }

        /* Button matrix: 0 SAVE, 1 RHYTHM, 2 TAP, 3 PLAY, 4 EXP, 5 SYSTEM */
        uint8_t now[6];
        GPIO_BRR(GPIOA_BASE) = 1u << mat_row_pin[0];
        scan_wait();
        now[0] = (uint8_t)rd(GPIOD_BASE, 2);
        now[1] = (uint8_t)rd(GPIOC_BASE, 4);
        now[2] = (uint8_t)rd(GPIOC_BASE, 12);
        GPIO_BSRR(GPIOA_BASE) = 1u << mat_row_pin[0];
        /* Spalten (Entprell-Kondensatoren!) erst wieder hoch warten, sonst erscheint z. B. TAP (Zeile 1) auch als SYSTEM (Zeile 2) */
        for (uint32_t w = 0; w < 10 && !(rd(GPIOD_BASE, 2) && rd(GPIOC_BASE, 4) && rd(GPIOC_BASE, 12)); w++) delay_ms(1);
        GPIO_BRR(GPIOC_BASE) = 1u << mat_row_pin[1];
        scan_wait();
        now[3] = (uint8_t)rd(GPIOD_BASE, 2);
        now[4] = (uint8_t)rd(GPIOC_BASE, 4);
        now[5] = (uint8_t)rd(GPIOC_BASE, 12);
        GPIO_BSRR(GPIOC_BASE) = 1u << mat_row_pin[1];
        static uint8_t last_now[6] = {1, 1, 1, 1, 1, 1};
        static uint32_t key_pend, key_t0;                            /* button + 1 that waits for its release */
        uint8_t cur[6];                                              /* Taste gilt erst, wenn zwei Scans in Folge gleich sind */
        for (uint32_t i = 0; i < 6; i++) { cur[i] = (now[i] == last_now[i]) ? now[i] : mrow[i]; last_now[i] = now[i]; }
        for (uint32_t i = 0; i < 6; i++) if (!now[i]) mat_busy_until = g_ms + 200u;
        for (uint32_t i = 0; i < 6; i++) {
            if (cur[i] != mrow[i]) {
                mrow[i] = cur[i];
                const uint32_t held = cur[i] && key_pend == i + 1u;  /* PLAY and EXP act on release in the main view: held, they do something else */
                if (held) key_pend = 0;
                if (held && !MODAL()) {
                    if (i == 3) {
                        if (set_flags & SF_BIG) edit_touch();
                        blk[B_NS].on ^= 1u;
                        send_type(B_NS); draw_gate(); leds_update(); mark_dirty();
                        show_msg(blk[B_NS].on ? "Gate on" : "Gate off", C_GATE);
                    } else { edit_until = 0; ovl_until = 0; set_flags ^= SF_BIG; set_changed = 1; ui_back(); }       /* big view on/off */
                } else if (ned) {
                    if (!cur[i] && i == 0) ned_close(1);             /* SAVE: speichern */
                } else if (brw) {
                    /* im Browser keine Wirkung */
                } else if (!cur[i] && i == 5) {
                    sys_press();                             /* SYSTEM: Settings-Menue */
                } else if (dbg == 2) {
                    if (!cur[i]) tun_close();                /* Tuner: jede Taste beendet ihn */
                } else if (dbg || stm) {
                    /* in Menue und Debug-Ansicht sonst keine Wirkung */
                } else if (cur[i]) {
                    /* released */
                } else if (i == 1) {                                 /* RHYTHM: drums -> looper -> back */
                    if (scr == SCR_LEARN) { if (ln_pg == LN_JAM) ln_play(); else drum_try(12, !dr_on); }      /* learning: drums on and off, here */
                    else if (scr == SCR_LOOP) scr_close(); else scr_open(scr == SCR_DRUM ? SCR_LOOP : SCR_DRUM);
                } else if (i == 2) {                                 /* TAP */
                    if (scr == SCR_LOOP) loop_try(3);
                    else if (scr == SCR_DRUM || scr == SCR_LEARN) { const uint32_t ms = tap_ms(); if (ms) tap_drums(ms); }
                    else tap_press();
                } else if (i == 0) {                                 /* SAVE */
                    if (scr == SCR_GRP) gr_save();
                    else if (scr == SCR_DRUM || scr == SCR_LOOP) { const int r = presets_commit(); show_msg(r ? "Save failed" : "Settings saved", r ? RED : GREEN); }
                    else if (scr != SCR_LEARN) ned_open(NED_PRESET);
                } else if (i == 3) {                                 /* PLAY: the main action of the screen; otherwise the gate */
                    if (scr == SCR_LOOP) loop_try(1);
                    else if (scr == SCR_LEARN) ln_play();
                    else if (scr == SCR_DRUM) drum_try(12, !dr_on);
                    else if (scr == SCR_GRP) gr_press();
                    else if (scr == SCR_MAIN) { key_pend = 4; key_t0 = g_ms; }
                    else { blk[B_NS].on ^= 1u; send_type(B_NS); leds_update(); mark_dirty(); show_msg(blk[B_NS].on ? "Gate on" : "Gate off", C_GATE); }
                } else if (scr) {                                    /* EXP: from any screen back to the main view ... */
                    scr_close();
                } else { key_pend = 5; key_t0 = g_ms; }              /* ... and there the big view on/off, held: groups */
            }
        }
        if (key_pend && (uint32_t)(g_ms - key_t0) >= 700u) {
            const uint32_t k = key_pend; key_pend = 0;
            if (MODAL()) { } else if (k == 4u) fx_only_set(!fx_only()); else gr_open(0);
        }

        /* Master-Poti */
        if (rt_ok && g_ms - last_adc >= 40 && (int32_t)(g_ms - mat_busy_until) >= 0) {
            last_adc = g_ms;
            master_raw = adc_read(12);
            uint32_t v = master_raw * 100u / 4095u;
            uint32_t d = v > master_val ? v - master_val : master_val - v;
            if (d >= 2) {
                master_val = v;
                send_frame(0xFB, 0x82, v);
                draw_vol_ovl(0);
                if (!(set_flags & SF_NO_CC) && midi_ch < 16) usb_midi_send((uint8_t)(0xB0u | midi_ch), 7, (uint8_t)(v * 127u / 100u));
                else if (!(set_flags & SF_NO_CC)) usb_midi_send(0xB0, 7, (uint8_t)(v * 127u / 100u));
            }
            /* Pedal (ADC-Kanal 11 = PC1, noch zu verifizieren): automatische Kalibrierung ueber min/max */
            ped_raw = adc_read(11);
            if (ped_mode || ped_fx()) {
                /* erst ab 16 Schritten ausserhalb neu lernen: ADC-Rauschen an den Anschlaegen soll keinen Flash-Schreibzugriff ausloesen */
                if (ped_max < ped_min) { ped_min = ped_max = ped_raw; }
                else if (ped_raw + 16u < ped_min || ped_raw > ped_max + 16u) {
                    if (ped_raw < ped_min) ped_min = ped_raw; else ped_max = ped_raw;
                    ped_cal_ms = g_ms | 1u;
                }
                const uint32_t pv = ped_calc(), dd = pv > ped_val ? pv - ped_val : ped_val - pv;
                if (dd >= 24u || (pv != ped_val && (pv == 0 || pv == 4095u))) { ped_val = pv; send_frame(0xFB, 0x80, pv); draw_vol_ovl(1); }
            }
            if (ped_cal_ms && ped_max >= ped_min + PED_SPAN && (uint32_t)(g_ms - ped_cal_ms) > 3000u) { ped_cal_ms = 0; (void)store_write(1); }
        }
        if (msg_until && (int32_t)(g_ms - msg_until) > 0) { msg_until = 0; draw_status(); }
        if (ovl_until && (int32_t)(g_ms - ovl_until) > 0) { ovl_until = 0; draw_status(); }
        if (edit_until) {                                            /* Edit-Ansicht: nach EDIT_MS ohne Bedienung zurueck zur Preset-Ansicht */
            if (MODAL()) edit_until = (g_ms + EDIT_MS) | 1u;
            else if ((int32_t)(g_ms - edit_until) > 0) { edit_until = 0; if (set_flags & SF_BIG) draw_all(); else draw_top(); }
        }
        if (lp_evt) { lp_evt = 0; loop_event(); }
        {                                                            /* beat: lamps on the drums screen, RHYTHM = running, TAP = beat (LED pins as in docs/GD32_INPUTS.md) */
            static uint32_t last_ms, leds = 9;
            const uint32_t dt = (uint32_t)(g_ms - last_ms);
            last_ms = g_ms;
            if (dr_on) dr_phase = (dr_phase + (dt < 2000u ? dt : 0u) * dr_bpm) % 240000u;
            const uint32_t beat = dr_on ? dr_phase / 60000u : 9u, l = dr_on ? 1u | (dr_phase % 60000u < 80u * dr_bpm ? 2u : 0u) : 0u;
            if (l != leds) {
                leds = l;
                if (l & 1u) GPIO_BSRR(GPIOA_BASE) = 1u << 13; else GPIO_BRR(GPIOA_BASE) = 1u << 13;
                if (l & 2u) GPIO_BSRR(GPIOA_BASE) = 1u << 4; else GPIO_BRR(GPIOA_BASE) = 1u << 4;
            }
            if (beat != dr_beat) { const uint32_t was = dr_beat; dr_beat = beat; if (scr_shows(SCR_DRUM)) drum_beat(was); }
        }
        tick_service();
        if (scr_shows(SCR_LEARN)) ln_service();
        midi_poll();
        if (dbg == 2) tun_service();
        if (dbg == 1 && (uint32_t)(g_ms - last_dbg) >= 500u) { last_dbg = g_ms; debug_draw(); }
        /* Pegelanzeige, hoechstens 10 Hz; ohne Rahmen vom RT (>1 s) Balken auf 0 */
        if (g_ms - last_meter >= 100u) {
            last_meter = g_ms;
            if (rt_ok && (uint32_t)(g_ms - m_ms) > 1000u) { m_in = m_out = 0; m_fl = 0; m_load = 255; }
            if (rt_ok && (uint32_t)(g_ms - m_ms) > 3000u && (uint32_t)(g_ms - sx_last_ms) > 3000u) {   /* RT still: neu verbinden */
                rt_ok = 0; hs_tries = 0; rx_rehs++; m_ms = g_ms;
                USART1_CR1 = (1u << 13) | (1u << 5) | (1u << 3) | (1u << 2);                          /* UART-Empfaenger sicher an */
            }
            meters_draw(0);
            if (scr_shows(SCR_LOOP) && loop_runs()) loop_time();
        }
        /* Namen aus dem Paket holen, wenn der RT bereit ist und kein Upload laeuft (die Statusabfragen des Editors alle 100 ms zaehlen nicht) */
        if (names_dirty && rt_ok && (uint32_t)(g_ms - sx_rt_ms) > 400u) {
            names_dirty = 0;
            rx_poll();                                               /* do not lose frames that already arrived */
            names_fetch();
            draw_amp(); draw_cab(); draw_amp_params();
            draw_status();
        }
    }
}
