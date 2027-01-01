// OpenGE150 pin finder, ESP32 side. Works with the pin finder test firmware on the pedal.
// Arduino IDE: board "ESP32 Dev Module" (or "ESP32S3 Dev Module"), Serial Monitor at 115200.
//
//   probe tip ---[ 10 kOhm ]--- PROBE_PIN        ESP32 GND --- GND of the pedal
//
// The resistor is not optional: it protects the ESP32 if the tip slips onto 5 V or 9 V. Nothing else is connected, no 3.3 V, no 5 V.
#include "pinfind_proto.h"

const int PROBE_PIN = 4;             // any free pin with pull resistors; not 34 to 39 on the original ESP32

static PfRx rx;
static uint32_t found, holdMask, lastFrame, lastLook, edges, lastSay;
static int lastLevel, said = -1, before = -1;
static bool seen;

static void line(const char *a, const char *b, const char *c) { Serial.print(a); Serial.print(b); Serial.println(c); }

static void summary() {
  Serial.println("--- found so far ---");
  for (int i = 1; i <= PF_PINS; i++) if (found >> (i - 1) & 1) { Serial.print("  "); Serial.print(pf_name[i].pad); line(" = ", pf_name[i].use, ""); }
  if (!found) Serial.println("  nothing yet");
  if (seen) {
    Serial.println("--- held by something on the board, these never answer ---");
    bool any = false;
    for (int i = 1; i <= PF_PINS; i++) if (!(holdMask >> (i - 1) & 1)) { any = true; Serial.print("  "); Serial.print(pf_name[i].pad); line(" = ", pf_name[i].use, ""); }
    if (!any) Serial.println("  none");
  }
}

static void say(int what) {          // 1..21 = pin, 100 and up = no message; repeats only after a change or 5 s
  if (what == said && (what >= 100 || millis() - lastSay < 5000)) return;
  said = what; lastSay = millis();
  if (what < 100) { Serial.print("FOUND  "); Serial.print(pf_name[what].pad); line("  =  ", pf_name[what].use, ""); }
  else line("       ", what == 100 ? "(touching nothing, or a pin that is not connected)" : what == 101 ? "steady low: ground or a pin held low"
            : what == 102 ? "steady high: 3.3 V or more, or a pin held high" : "another signal, not one of ours", "");
}

// No message for a while: what is the tip touching? Our own weak pulls move the tip only if nothing holds it.
static void look() {
  int up = 0, down = 0;              // how often the tip was high with our pull up and with our pull down, of 8
  for (int i = 0; i < 8; i++) {
    pinMode(PROBE_PIN, INPUT_PULLUP); delayMicroseconds(200); up += digitalRead(PROBE_PIN);
    pinMode(PROBE_PIN, INPUT_PULLDOWN); delayMicroseconds(200); down += digitalRead(PROBE_PIN);
  }
  pinMode(PROBE_PIN, INPUT); delayMicroseconds(200);
  const int what = up == 8 && down == 0 ? 100 : up == 8 && down == 8 ? 102 : up == 0 && down == 0 ? 101 : 103;
  if (edges <= 3 || what == before) say(what);      // just touched one of our pins? Then its message comes before the next look
  before = what; edges = 0;
  lastLevel = digitalRead(PROBE_PIN); rx = PfRx();
}

void setup() {
  Serial.begin(115200);
  pinMode(PROBE_PIN, INPUT);
  delay(500);
  Serial.println("OpenGE150 pin finder. Hold the probe on a point for about half a second. Send s for the list.");
  lastFrame = lastLook = millis();
}

void loop() {
  const int level = digitalRead(PROBE_PIN);
  if (level != lastLevel) { lastLevel = level; edges++; }
  if (pf_read(&rx, level, micros())) {
    found |= 1UL << (rx.pin - 1); holdMask = rx.mask; seen = true; lastFrame = lastLook = millis(); edges = 0;
    say(rx.pin);
  }
  const uint32_t now = millis();
  if (now - lastFrame > 450 && now - lastLook > 450) { look(); lastLook = millis(); }
  if (Serial.available() && Serial.read() == 's') summary();
}
