# Pin finder: where can an ESP32 be wired into the GE150?

The test firmware makes every unused pin of the sound chip send its own number. A probe wire on an ESP32 reads it and shows which pin you
are touching. Your sounds, presets and the USB update keep working meanwhile.

Tested on a PC only (`python firmware/tests/run_host_tests.py pinfind`), not yet on a real pedal or a real ESP32.

## You need
- ESP32 or ESP32-S3 board with USB, Arduino IDE with the ESP32 boards installed
- **one 10 kOhm resistor**, two wires, a thin probe tip (a needle or a multimeter tip)

## Wiring
```
probe tip ---[ 10 kOhm ]--- GPIO 4 of the ESP32
GND of the ESP32 ---------- GND of the pedal (pin 2 of the empty 7-hole row CON2 on the sound module)
```
- Nothing else. Do not connect 3.3 V, 5 V or 9 V between the two. The ESP32 runs from its own USB cable.
- The resistor protects the ESP32 if the tip slips onto 5 V or 9 V. Do not leave it out.
- Is GPIO 4 used on your board? Take another free pin and change `PROBE_PIN` at the top of the sketch (not 34 to 39 on the original ESP32).

## Steps
1. Open `pinfinder/pinfinder.ino` in the Arduino IDE, choose your board, upload, open the Serial Monitor at 115200.
2. Put the test firmware on the pedal (it reports DSP version 0.99).
3. Switch the pedal off and unplug it, open it, connect GND. Lay it down so that nothing metallic touches the boards, then switch it on.
4. Touch one point at a time for about half a second. Never bridge two points with the tip: that is the one thing that can damage the pedal.
   Order (module `C052_V02`, top side):
   1. **CON2 holes 6 and 7**, or the test pads TP5 and TP4 that are on the same lines. Likely the debug serial port: measured with power, hole 6
      sits at 3.3 V like a resting TX and hole 7 at 0 V. Not proven.
   2. The soldered tops of the connector pins at the left and right edge.
   3. UE1, the empty memory spot (standard 153-ball layout, pads 0.5 mm apart). Corner A1 is at the cut corner of the printed frame:
      ball A5 should be SD_B0_04 (port 8b TX), ball B2 SD_B0_05 (port 8b RX). Use a magnifier.
   Stay away from CON2 hole 1 (3.3 V), the power socket and the voltage regulators.
5. Send `s` in the Serial Monitor for the list. Take a photo of each place that says FOUND.
6. Put the normal DSP firmware back (`editor/firmware/openrt.bin`).

## What it says
| Text | Meaning |
|---|---|
| `FOUND AD_B0_12 = serial port 1 TX ...` | This is the pin. For a serial link we need the TX and the RX of the same port |
| touching nothing, or a pin that is not connected | no contact, or a dead point |
| steady low / steady high | ground, 3.3 V, or a pin held by a resistor or chip |
| another signal | in use by the pedal: leave it alone |

Pins that something on the board holds do not send. The list shows them under "held".

Once found: the ESP32 must not pull `AD_B0_04` or `AD_B0_05` (second audio port) while the pedal starts; the chip reads them as its boot setting.

## Why it cannot fight another chip
No pin becomes an output. The levels come from the chip's weak internal pull resistors (at most 0.15 mA). Source: `firmware/src/pinfind.c`,
built with `make DEFS=-DPINFIND=1` in `firmware/`.
