# GE150 Custom Firmware v0.5 – Passthrough + NAM-A2-Lite-Test

Eigene Firmware für den i.MX RT1052 im Mooer GE150, ohne SDK, registernah.
Ziel dieses Schritts: Der Audioweg funktioniert, Taktung und Pins stimmen, Debug-Ausgabe über UART.
Danach kommt NAM A2-Lite in `audio_process()`.

## Was die Firmware macht
- Eigener **Boot-Header** (`src/boot_header.c`: FCB/IVT, erste 8 KB) → gleiches Flash-Setup wie das Original, kein DCD (den SDRAM startet erst der C-Code, siehe unten)
- Schaltet die Watchdogs ab und taktet wie das Original: **600 MHz** (DCDC 1,25 V, PLL1 1200 MHz / 2), IPG 150 MHz
- Audio-PLL 722,5344 MHz → SAI1-MCLK 11,2896 MHz (= 256 × 44,1 kHz)
- **SAI1 als Master** (I²S, 2 × 32 Bit, 44,1 kHz), **SAI2 als Slave** – Registerwerte 1:1 wie das Original
- Reset-Puls an GPIO2_IO31 vor SAI2 (wie das Original), GPIO1_IO25 high, Heartbeat-LED GPIO2_IO30
- Jedes SAI schleift seinen Eingang auf seinen Ausgang (Gain 1,0)
- **UART-Diagnose** auf LPUART5 (GPIO_B1_12 = TX), 115200 8N1 – das ist die Leitung zum GD32. Abgreifen an GD32 Pin 43 (PA10) mit Pico GP5 (RX) + GND:
  ```
  === GE150 custom firmware: passthrough v0.2 ===
  CBCDR=... CBCMR=... PLL_ARM=80002064 PLL_AUDIO=8010201E
  SAI1 f=22050 L=-38dB R=-144dB err=0  | SAI2 f=0 L=-144dB R=-144dB err=0
  ```
  `f` = verarbeitete Frames, `L`/`R` = Spitzenpegel der Eingänge pro halbe Sekunde.
  Damit siehst du sofort, auf welchem SAI und Slot die Gitarre ankommt.

Nicht enthalten: GD32-Kommunikation (Display zeigt evtl. Unsinn oder hängt), USB, Presets.

## Zwei Images
| Datei | Inhalt |
|---|---|
| `ge150_passthrough.bin` | 44,1 kHz wie das Original, jeder SAI-Eingang → eigener Ausgang. **Zuerst testen.** |
| `ge150_nam_test.bin` | SAI1 auf **48 kHz**: Eingang links → Gain → **NAM A2-Lite** → EQ → **Cab-IR** → Master → Ausgang L+R. **Gesteuert über die Original-GD32-Oberfläche** (siehe `BRIDGE.md`). Debug-Ausgabe per RTT über SWD (`pyocd rtt`), nicht mehr auf der UART. |

NAM-Kern: `src/nam_a2lite.c`, optimiert (geschätzt 19–32 % CPU) und bitgenau gegen NeuralAmpModelerCore verifiziert, auch direkt im Firmware-Binary. Details in `nam_tools/README.md`. Läuft blockweise (32 Samples) im PendSV-Interrupt, Latenz ca. 1,3 ms.
FlexRAM wie Original: DTCM 320 KB, ITCM 128 KB, OCRAM 64 KB. Der NAM-Zustand (~100 KB) liegt im DTCM.
Eigene Modelle: `python3 tools/nam2namb.py modell.nam` (nur A2 bzw. A2-Lite). Modelle und IRs liegen nicht in der Firmware: `tools/make_pack.py` baut daraus ein Paket, `tools/ogtool.py upload` lädt es per USB-MIDI in den Flash. Ohne Paket läuft das Signal im Bypass.

## Neu in v0.5
- GD32-Brücke: Original-Display/Taster/Regler steuern NAM, EQ, Cab-IR und Master (`BRIDGE.md`)
- Cab-IR-Faltung (bis 1024 Taps), IR-Upload aus dem Mooer-Editor bzw. beim Boot, automatisch 44,1 → 48 kHz
- Drums mit 8 Patterns, im Code erzeugt (`src/drums.c`, `docs/DRUMS.md`)
- Fuenf Effektbloecke pro Preset: FX, DRIVE, MOD, DELAY, REVERB (`src/effects.c`, `docs/EFFECTS_LOOPER.md`)
- Looper bis 80 s mit Undo/Redo im SDRAM (`src/looper.c`, `src/sdram.c`)
- 4-Band-EQ, Debug-Ausgabe über SEGGER RTT
- Build mit FMA-Fusion (`-std=gnu11 -ffp-contract=fast`): NAM ~45 % schneller als im v0.4-Build

## Vorher: Backup!
Mit der Pico-Debugprobe (GP2 = SWCLK, GP3 = SWDIO, GND):
```
pip install pyocd
pyocd cmd -t mimxrt1050_quadspi
> halt
> savemem 0x60000000 0x400000 ge150_backup_full.bin
> exit
```
Prüfen: Die Datei muss mit `FCFB` beginnen, und ab Offset 0x1000 muss `D1 00 20 41` stehen.
Am besten zweimal dumpen und vergleichen.

## Flashen
```
pyocd flash -t mimxrt1050_quadspi -a 0x60000000 ge150_passthrough.bin
# danach:
pyocd flash -t mimxrt1050_quadspi -a 0x60000000 ge150_nam_test.bin
```
Dann Reset bzw. Strom aus und wieder an.

## Zurück zur Original-Firmware
```
pyocd flash -t mimxrt1050_quadspi -a 0x60000000 ge150_backup_full.bin
```
Die SWD-Pins (GPIO_AD_B0_06/07) fasst diese Firmware nicht an, der Debugzugang bleibt also immer erhalten.

Hinweis: Der Flash-Algorithmus von pyOCD für `mimxrt1050_quadspi` ist für das NXP-EVK gedacht.
Er sollte mit dem 4-MB-QSPI-Flash des GE150 funktionieren. Falls nicht, gibt es zwei Alternativen:
J-Link (Segger-Flashloader für MIMXRT1052 + QSPI) oder der ROM-Serial-Downloader über USB (`blhost`).

## Bauen
```
sudo apt install gcc-arm-none-eabi
make                      # build/ge150_passthrough.bin + build/ge150_nam_test.bin
make DEFS=-DROUTE_MODE=1  # SAI1-Eingang links auf alle Ausgänge
make DEFS=-DCPU_600MHZ=0  # ROM-Takt beibehalten (falls 600 MHz Probleme macht)
```

## Speicherlayout
| Bereich | Inhalt |
|---|---|
| 0x60000000 | eigener Boot-Header (8 KB) |
| 0x60002000 | Vektortabelle, Code |
| ITCM 0x00000000 (128 KB) | `.ramfunc` – Audio-ISR/DSP |
| DTCM 0x20000000 (128 KB) | Daten, Stack |
| OCRAM 0x20200000 (256 KB) | `.ocram` – große Puffer |
| SDRAM 0x80000000 (32 MB) | nur Looper; `src/sdram.c` startet und prüft ihn nach dem Booten im C-Code (Boot-Header unverändert). Schlägt der Test fehl, ist nur der Looper aus. Abschaltbar mit `OG_SDRAM` = 0 in `src/sdram.c`. **Auf echter Hardware noch nicht getestet** |

## Tests und Rechenlast (v0.5)
`python tests/run_host_tests.py [--wav ORDNER]` übersetzt Drums, Effekte, Looper, SDRAM-Start, Brücke, Tuner und OTA für den PC und prüft sie.

Geschätzte Last pro Block (32 Samples = 400.000 Takte), aus einer Nachbildung der übersetzten ARM-Befehle, **nicht gemessen**.
Links Doppelausgabe, rechts sehr vorsichtig mit nur einem Befehl pro Takt:

| Zustand | Last |
|---|---|
| NAM | 31 .. 40 % |
| NAM, Gate, EQ, Stereo-Cab (wie bisher) | 41 .. 55 % |
| dazu alle fünf Effekte (jeweils schwerster Typ), Overdub und Drums | 58 .. 76 %, Spitze 79 % (davon Whammy rund 6) |

Auf dem Gerät gemessen (31.12.2026, INFO-Rahmen) liegt die Last höher als diese Schätzung: Amp + Cab 63 %, Presets mit Effekten 66 .. 81 %, keine Aussetzer. Alles gleichzeitig ist auf dem Gerät noch nicht gemessen.


Die Zugriffszeiten des SDRAM sind darin angenommen (100 Takte lesen, 40 schreiben). Die echte Last zeigt die Debug-Ansicht des Pedals.

## Getestet
- Build mit arm-none-eabi-gcc 13.2, 11 KB Image
- Boot von Reset in Unicorn-Emulation: Watchdogs, Clocks, PLL-Lock, UART-Ausgabe, Hauptschleife
- SAI1-/SAI2-Registerwerte mit dem Original verglichen: identisch
- Audio-ISR mit simulierter FIFO: bitgenauer Passthrough, Pegelmessung korrekt
- **Auf echter Hardware noch nicht getestet**

## Rauschfilter am Eingang (hiss.c, ab v0.7)

Leerlauf-Rauschen des Eingangs, auf dem Gerät gemessen (31.12.2026, Cab-IRs als Bandfilter, Pegel gegen gleich lautes weißes Rauschen): unter 50 Hz +12 dB, 130 Hz +5 dB,
200 Hz .. 6,5 kHz 0 dB, 8 .. 24 kHz +1,5 .. +2,5 dB; Spitze im Mittel -38 dBFS. Also fast weiß: ein festes Filter würde die Gitarre dumpf machen.
Deshalb fünf Bänder (Grenzen 150, 600, 1800, 4500 Hz). Ein Band wird bis 20 dB abgesenkt, solange darin nur Rauschen liegt. Sind alle Bänder offen, ist der Ausgang gleich dem Eingang.
Der Rauschpegel wird nur im Leerlauf nachgelernt (höchstens 9 dB um den Messwert). Das Filter läuft zusammen mit dem Gate; das Gate hört auf das gefilterte Signal.
Ebenfalls ab v0.7: 16 statt 10 Cab-Plätze (vorher blieben Cabs ab Nr. 11 stumm geschaltet, also ohne Cab).
v0.7 brauchte dafür auf dem Gerät 5 .. 9 % Last (Spitze 16 %), weil die Tabellen des Filters im Flash lagen (Daten-Cache ist aus); seit v0.8 liegen sie im DTCM.
`python tests/check_flash_reads.py build/ge150_nam_test.elf` prüft, dass kein Audio-Code Daten aus dem Flash liest.

Ab v0.15 einstellbar: `FB 90` Staerke 0..100 % (50 = wie vorher), `FB 91` Schwelle -9..+9 dB. Staerke 0 schaltet das Filter aus.

## Umschalten ohne Knacken (ab v0.9)

Wechsel von Amp oder Cab: 5 ms ausblenden, in Stille übernehmen, 11 ms einblenden; nach einem neuen Amp erst, wenn er eingeschwungen ist (rund 130 ms). Echo und Hall klingen weiter. Pegel gleiten.
Vorher wurden die Gewichte im Audio-Block aus dem Flash gelesen (rund 2,5 Blöcke, hörbarer Aussetzer); jetzt kopiert sie der Main-Kontext vorab. Test: tests/switch_test.c.
Last auf dem Gerät mit v0.8 (31.12.2026): Presets mit Amp 65 .. 83 %, nur Effekte 14 .. 21 %.

## Rauschende Wandler nach dem Start (behoben in v0.14)

Nach manchen Starts rauschte der Eingang dauerhaft mit -55 dBFS, bis zum naechsten Aus- und Einschalten. Gemessen am Geraet (1.1.2027): der Wandler kommt dann in einem
von zwei Zustaenden hoch, sauber (-111 dBFS) oder mit weissem Rauschen auf beiden Kanaelen. Entscheidend ist die Reihenfolge: GPIO2_IO31 ist der Reset der Wandler, und er
darf erst losgelassen werden, wenn MCLK, BCLK und LRCK laufen. Bis v0.13 kam der Reset vor den Takten.

| Versuch aus dem rauschenden Zustand | sauber |
|---|---|
| Reset (IO31) bei laufenden Takten | 55 von 55 |
| Leitung GPIO1_IO25 | 0 von 18 |
| nur SAI oder Takt neu gestartet | etwa die Haelfte |

Ab v0.14 bleiben die Wandler vom Einschalten an im Reset, bis die Takte laufen (`conv_hold`, `conv_release` in src/main.c), auch beim automatischen Neustart der Wandler.

## Absturzwaechter (ab v0.13)

`src/guard.c`: nach einem Fault oder 4 s Stillstand der Hauptschleife merkt sich das Programm die Stelle (PC, LR, CFSR) und startet den Chip neu. Lesen mit dem
Service-Befehl 0x15, siehe src/ota.h. Nach vier Neustarts in Folge bleibt der Watchdog aus.

## Stumme Wandler nach dem Neustart (ab v0.12)

31.12.2026: Nach dem Update 0.8 -> 0.11 über USB lief der RT, aber SAI1 lieferte kein einziges Sample (Last 0 %, Eingang -60 dB). Aus- und Einschalten half; danach 0.11 ohne Aussetzer.
Ursache nicht bewiesen. Verdacht: Takt-Quelle und Teiler der SAIs wurden bei offenem Takt-Gate umgestellt. Ab v0.12 geschieht das bei geschlossenem Gate (src/audioclk.c), und wenn 0,3 s lang
kein Sample kommt, startet die Hauptschleife Takt und SAIs neu. INFO Byte 31 zählt diese Neustarts. Test: tests/audioclk_test.c (nur Ablauf, nicht die Hardware).
