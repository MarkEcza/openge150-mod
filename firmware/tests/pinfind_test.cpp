/* Pin finder: the pedal code (pinfind.c) and the ESP32 sketch (pinfinder.ino), both unchanged, on a simulated board.
 * The test touches every pin and other points and reads what the sketch writes to the serial monitor. */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
static int fails;
static void ok(bool c, const std::string &w) { printf("%s %s\n", c ? "ok  " : "FAIL", w.c_str()); if (!c) fails++; }

/* ---- pedal: registers ---- */
static std::map<uint32_t, uint32_t> mem; static uint32_t psr; static bool touched_output;
static uint32_t *pf_reg(uint32_t a);
#define RAMFUNC
#define RAMDATA
#include "pinfind_host.c"

/* ---- board: what hangs on each pin from outside ---- */
enum { FREE, HIGH_10K, LOW_10K, CHIP_HIGH, CHIP_LOW, CHIP_BUSY };
static int hang[PF_PINS]; static uint64_t now_ns;
static double rnd() { return rand() / (RAND_MAX + 1.0); }
/* voltage at pin i and its source resistance */
static void node(int i, double *v, double *r) {
    const uint32_t pad = mem[IOMUX_PAD(pin[i].pad)]; const bool pull = (pad >> 12 & 3u) == 3u; const double rp = pull ? (pad >> 14 & 3u) == 3u ? 22e3 : 100e3 : 10e6, vp = pull && (pad >> 14 & 3u) ? 3.3 : 0;
    double re = 1e9, ve = 0;
    switch (hang[i]) { case HIGH_10K: re = 10e3; ve = 3.3; break; case LOW_10K: re = 10e3; break; case CHIP_HIGH: re = 50; ve = 3.3; break; case CHIP_LOW: re = 50; break; case CHIP_BUSY: re = 50; ve = now_ns / 20833 & 1 ? 3.3 : 0; break; default: break; }
    *v = (vp / rp + ve / re) / (1 / rp + 1 / re); *r = 1 / (1 / rp + 1 / re);
}
static uint32_t *pf_reg(uint32_t a) {
    for (uint32_t port = 1; port <= 3; port += 2) if (a == GPIO(port) + GPIO_PSR) { psr = 0; for (int i = 0; i < PF_PINS; i++) if (pin[i].port == port) { double v, r; node(i, &v, &r); if (v > 1.65) psr |= 1u << pin[i].bit; } return &psr; }
    return &mem[a];
}

/* ---- ESP32: clock, probe, serial monitor ---- */
enum { INPUT = 1, INPUT_PULLUP = 5, INPUT_PULLDOWN = 9 };
static int mode_, tip = -1; static std::string out, in; static uint64_t next_tick; static const uint64_t TICK = 1000000000ull / PF_BAUD; static double slow = 1.0;   /* slow: clock error of the ESP32 */
enum { AIR = -1, GND = -2, V33 = -3, V9 = -4, CLOCK = -5, HUM = -6 }; static double worst_mA;
static void pass(uint64_t ns) {
    now_ns += ns;
    while (now_ns >= next_tick) { SysTick_Handler(); for (int i = 0; i < PF_PINS; i++) if (mem[GPIO(pin[i].port) + GPIO_GDIR] >> pin[i].bit & 1u) touched_output = true; next_tick += TICK; }
}
static uint32_t micros() { return (uint32_t)(uint64_t)(now_ns / 1000 * slow); }
static uint32_t millis() { return micros() / 1000; }
static void delayMicroseconds(uint32_t u) { pass(u * 1000ull); }
static void delay(uint32_t m) { for (; m; m--) pass(1000000); }
static void pinMode(int, int m) { mode_ = m; }
static int digitalRead(int) {
    double v = 0, r = 1e9;
    if (tip >= 0) node(tip, &v, &r); else if (tip == GND) { v = 0; r = 1; } else if (tip == V33) { v = 3.3; r = 1; } else if (tip == V9) { v = 9; r = 1; } else if (tip == CLOCK) { v = now_ns / 163 & 1 ? 3.3 : 0; r = 50; } else if (tip == HUM) { v = now_ns / 10000000 & 1 ? 3.3 : 0; r = 5e6; }
    r += 10e3; const double rp = mode_ == INPUT ? 50e6 : 45e3, vp = mode_ == INPUT_PULLUP ? 3.3 : 0; const double x = (v / r + vp / rp) / (1 / r + 1 / rp);
    const double mA = x > 3.6 ? (v - 3.6) / r * 1000 : 0; if (mA > worst_mA) worst_mA = mA;
    return x > 0.75 * 3.3 ? 1 : x < 0.25 * 3.3 ? 0 : rnd() < .5;      /* between the limits of the data sheet: anything */
}
struct Mon { void begin(int) {} void print(const char *s) { out += s; } void println(const char *s) { out += s; out += "\n"; } int available() { return (int)in.size(); } int read() { int c = in[0]; in.erase(0, 1); return c; } } Serial;
#include "pinfinder.ino"

static std::string run(double s) { out.clear(); const uint64_t end = now_ns + (uint64_t)(s * 1e9); while (now_ns < end) { loop(); pass(1000 + (uint64_t)(rnd() * 40000) + (rnd() < .002 ? 300000 : 0)); } return out; }
static std::string touch(int t, double s) { tip = AIR; run(1.0); tip = t; return run(s); }
static bool has(const std::string &s, const std::string &w) { return s.find(w) != std::string::npos; }
static void start() {
    mem.clear(); mem[GPIO(1) + GPIO_GDIR] = 1u << 25 | 1u << 5 | 1u << 12; mem[0xE000ED20] = 0x00F00000u; touched_output = false; next_tick = now_ns + TICK; rx = PfRx(); found = holdMask = 0; seen = false; said = before = -1;
    pinfind_init(); ok(pinfind_free() == 0, "result not ready before the pins were tried");
    for (int i = 0; i < 40; i++) pass(TICK);
}

int main() {
    srand(1); setup(); start();
    ok(mem[0xE000E014] == 999999 && mem[0xE000E010] == 7 && mem[0xE000ED20] == 0x10F00000u, "timer: 600 per second at 600 MHz, audio priorities kept");
    ok(mem[GPIO(1) + GPIO_GDIR] == (1u << 25), "its pins are inputs, other pins of the port unchanged");
    ok(pinfind_free() == (1u << PF_PINS) - 1u, "nothing connected: all 21 pins are free");
    int right = 0, wrong = 0; double longest = 0;
    for (int i = 0; i < PF_PINS; i++) {
        tip = AIR; run(.6 + rnd() * .5); tip = i; double t = 0; std::string s;
        for (; t < 1.5 && !has(s, "FOUND"); t += .01) s += run(.01);
        if (t > longest) longest = t;
        s += run(.5); int n = 0; for (int k = 1; k <= PF_PINS; k++) if (has(s, std::string("FOUND  ") + pf_name[k].pad + " ")) { n++; if (k != i + 1) wrong++; }
        right += n == 1 && has(s, std::string("FOUND  ") + pf_name[i + 1].pad + " ");
    }
    char b[200]; snprintf(b, sizeof b, "touched each pin: %d of %d named, %d wrong, slowest after %.2f s", right, PF_PINS, wrong, longest); ok(right == PF_PINS && !wrong && longest < .8, b);
    in = "s"; { const std::string s = run(.05); int n = 0; for (int k = 1; k <= PF_PINS; k++) n += has(s, std::string("  ") + pf_name[k].pad + " ="); ok(n == PF_PINS && has(s, "  none"), "list: all found, none held"); }
    ok(has(touch(AIR, 1), "") && said == 100, "probe in the air"); touch(GND, 1.2); ok(said == 101, "ground"); touch(V33, 1.2); ok(said == 102, "3.3 V"); touch(CLOCK, 1.6); ok(said == 103, "a fast clock: another signal"); touch(HUM, 1.6); ok(said == 100, "mains hum on a loose wire: nothing");
    worst_mA = 0; touch(V9, 1.2); snprintf(b, sizeof b, "slipped onto 9 V: %.2f mA into the ESP32 with the 10 k resistor", worst_mA); ok(said == 102 && worst_mA < 1, b);

    const int h[] = {HIGH_10K, LOW_10K, CHIP_HIGH, CHIP_LOW, CHIP_BUSY}; for (int i = 0; i < 5; i++) hang[16 + i] = h[i];
    start(); ok(pinfind_free() == 0xFFFFu, "pins held by resistors or another chip are recognised");
    { bool calm = true; for (int i = 16; i < 21; i++) calm &= mem[IOMUX_PAD(pin[i].pad)] == PAD_REST; run(1); for (int i = 16; i < 21; i++) calm &= mem[IOMUX_PAD(pin[i].pad)] == PAD_REST; ok(calm, "and are left alone afterwards"); }
    { std::string s; for (int i = 16; i < 21; i++) s += touch(i, 1.5); ok(!has(s, "FOUND"), "they never give a wrong name"); }
    ok(has(touch(2, 1), std::string("FOUND  ") + pf_name[3].pad), "the free ones still answer"); in = "s"; { const std::string s = run(.05); ok(has(s, "held by") && has(s.substr(s.find("held by")), "second audio port: bit clock") && !has(s.substr(s.find("held by")), "serial port"), "list names the held pins"); }
    memset(hang, 0, sizeof hang);

    for (double e : {0.98, 1.02}) { slow = e; start(); int n = 0; for (int i = 0; i < PF_PINS; i++) n += has(touch(i, 1), std::string("FOUND  ") + pf_name[i + 1].pad + " "); snprintf(b, sizeof b, "clock of the ESP32 %+.0f %%: %d of %d", (e - 1) * 100, n, PF_PINS); ok(n == PF_PINS, b); }
    slow = 1; start(); wrong = 0; int named = 0;
    for (int k = 0; k < 400; k++) {                                   /* shaky hand: contact comes and goes, slides over neighbours */
        const int a = rand() % PF_PINS, c = rand() % PF_PINS; found = 0; const int n = 5 + rand() % 40; for (int i = 0; i < n; i++) { const double x = rnd(); tip = x < .6 ? a : x < .8 ? AIR : c; run(.002 + rnd() * .05); }
        wrong += (found & ~(1u << a | 1u << c)) != 0; named += found != 0;
    }
    snprintf(b, sizeof b, "400 shaky touches: never a pin that was not touched (%d named, %d wrong)", named, wrong); ok(!wrong, b);
    PfRx r = PfRx(); int ghost = 0; uint32_t us = 0; for (long k = 0; k < 20000000; k++) { us += 20 + rand() % 400; ghost += pf_read(&r, rand() & 1, us); }
    snprintf(b, sizeof b, "20 million random levels: %d false names", ghost); ok(ghost == 0, b);
    ok(!touched_output, "no pin was an output at any time");
    printf(fails ? "%d FAILED\n" : "all ok\n", fails); return fails != 0;
}
