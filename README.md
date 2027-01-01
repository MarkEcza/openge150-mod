# Mooer GE150 custom firmware and editor (openge150-mod)

Unofficial open firmware and browser editor for the **Mooer GE150** guitar multi-effects pedal: NAM amp models, cab IRs, effects, synth, drums, looper and presets.

**[Open the editor](https://markecza.github.io/openge150-mod/)** (Chrome or Edge, with a demo that needs no pedal) · [How to install](https://markecza.github.io/openge150-mod/guide.html) · [Manual](https://markecza.github.io/openge150-mod/manual.html) · [MIDI list](https://markecza.github.io/openge150-mod/midi.html)

This is based on **[OpenGE150 by dtnprt](https://github.com/dtnprt/OpenGE150)** (MIT). That project did the hard part: working out the hardware,
booting both chips with its own code, running Neural Amp Modeler on the pedal, and a browser editor and installer. Its history, with the commits by j-zero,
is in that repository; the first commit here names the exact version this one starts from. This version adds effects, drums, a looper, a new pedal screen and a new editor. It is separate from the original:
please report problems with it here, not there.

![The editor: signal chain with the delay open](docs/img/editor-sound.png)

> **Experimental. Original GE150 only**, not the GE150 Pro, Plus or Max. Installing replaces Mooer's firmware completely: the Mooer amps and effects are gone.
> It can leave the pedal unusable and may void the warranty. This version has run on one pedal. Use it at your own risk.

## What was added

| | |
|---|---|
| **Effects** | Five blocks per preset with 46 types: FX, Drive, Mod, Delay and Reverb. Includes foot wah and whammy on the expression pedal, a harmonizer that stays in your key, octaver and octave fuzz, synth lead, bass, pad and duo, organ, talk box, arpeggios, step filter, slicer, reverse and shimmer. |
| **Learn guitar** | On the pedal itself: 625 chord shapes, 16 scales with practice, the chords of a key, a jam mode with drums and a game to find notes. The pedal listens and shows what you play on the neck. |
| **Presets** | 126 sounds in the editor's library, with captured amps, real cabs or effects only. |
| **Drums** | Built-in patterns, 40 to 240 BPM, tap tempo. Arpeggio and slicer follow the tempo. |
| **Looper** | Up to 80 seconds with overdub and undo. |
| **Groups of presets** | 96 presets in up to 16 groups, like folders: one per song, or Fuzz, Covers, Synth. The foot switches stay inside the group. |
| **FX only** | One switch turns amp and cab off for every preset, for playing into a real amp. |
| **Pedal screen** | New main screen with a picture of each effect, large preset view, effect, drum and looper screens, and a tuner with a guitarist who reacts to your tuning. |
| **Editor** | Whole signal chain on one page, every knob live, undo, compare with the stored sound, a library of sounds to try without storing, presets swapped by dragging. |
| **Hiss** | The input converter no longer starts up noisy (-111 instead of -55 dBFS, see [firmware notes](firmware/README.md)), plus an adjustable filter for steady noise from the input. |
| **Crash guard** | If the sound chip ever stops, it restarts itself after a few seconds instead of staying silent. |
| **USB recording** | The micro-USB socket as a sound card for recording, 48 kHz, 24 bit. **Only tested against a simulated computer so far.** |

From the original: NAM A2-Lite amp models, noise gate, EQ, stereo cab IRs, presets, USB-MIDI, and installing through the browser without a debug probe.

## Screenshots

**The pedal** (drawn by the real screen code, running on a PC)

| | | |
|---|---|---|
| ![Main screen](editor/img/main.png) | ![After touching a knob](editor/img/edit.png) | ![Large preset view](editor/img/big.png) |
| ![An effect](editor/img/effect.png) | ![Drums](editor/img/drums.png) | ![Looper](editor/img/looper.png) |
| ![Tuner](editor/img/tuner.png) | ![Name editor](editor/img/name.png) | ![Settings](editor/img/settings.png) |
| ![Chords](editor/img/chord.png) | ![Scale practice](editor/img/practice.png) | ![Jam](editor/img/jam.png) |
| ![Find the note](editor/img/find.png) | ![Harmony](editor/img/harmony.png) | ![Learn guitar](editor/img/learn.png) |
| ![Groups of presets](editor/img/groups.png) | ![Presets of one group](editor/img/group.png) | |

**The editor** (demo mode)

![Harmony, with the sound library on the left](docs/img/editor-effects.png)
![Drums](docs/img/editor-drums.png)
![Installer](docs/img/editor-install.png)

## Open the editor

Use **<https://markecza.github.io/openge150-mod/>** in Chrome or Edge on a computer, with a USB cable to the pedal's **USB-B** port. **Try the demo** works without a pedal.

To run your own copy you need Python for a small local web server:

```
git clone https://github.com/MarkEcza/openge150-mod.git
cd openge150-mod
python -m http.server 8000 --bind 127.0.0.1
```

Then open <http://127.0.0.1:8000/editor/>.

## Install

### From Mooer's firmware
1. Download **GE150_V1.3.8** from [Mooer's GE150 page](https://www.mooeraudio.com/companyfile/GE150-Downloads-146.html) and keep the ZIP. It is your way back and is not included here.
2. Start the pedal normally once. If its screen stays white or blank then, stop: installing does not repair that.
3. Close all Mooer software. Switch the pedal off, connect USB-B, hold **both foot switches** and switch it on. This is the update mode.
4. In the editor open **Install & restore**, go through the steps, choose **GE150 Bootloader** in the browser window and click **Install OpenGE150**.
5. Erasing comes first and can look stuck for up to two minutes. Do not unplug anything until it says **Done**. Then switch the pedal off and on.

A plain white screen *in update mode* does not have to mean a fault: one pedal showed it and still answered over USB.
The same steps with more help: [installation guide](https://markecza.github.io/openge150-mod/guide.html).

### From the original OpenGE150
Connect to the pedal normally, save your presets under **Settings**, then use **Install & restore > Update a pedal that already runs OpenGE150**.
Install the DSP image `editor/firmware/openrt.bin` first and the UI image `opengd32.bin` second.

### Back to Mooer's firmware
**Install & restore > Go back to Mooer's firmware**, with the ZIP from step 1. Update mode is in a separate part of the pedal that the installer never overwrites.
Background: [docs/FLASHING.md](docs/FLASHING.md).

## Sounds

Presets refer to amps and cabs by position, so load the files of one set in the order of their numbers. Importing presets replaces slots: save your own first.

- **[`sounds/`](sounds/README.md)**: complete set with six own amp designs, six cabs and presets. MIT.
- **[`sounds/real/`](sounds/real/README.md)**: nine captures of real amps (GPL-3.0), eleven measured cabs from Soundwoofer plus a flat one, and presets. This is the set the editor's sound library is made for.

To load: **Models & IRs**, add the `.nam` and `.wav` files, **Upload to pedal**. Then **Settings > Load presets from a file** and **Store all in pedal**.

## Using it

[Manual](https://markecza.github.io/openge150-mod/manual.html) and [MIDI list](https://markecza.github.io/openge150-mod/midi.html). The short version: left foot switch = previous preset, hold = tuner.
Right = next preset, hold = looper. RHYTHM = drums. Top knob changes a value, bottom knob selects it. SAVE twice stores the preset.

## Build and test

Debian or Ubuntu (`setup.sh` installs the tools); other systems need `arm-none-eabi-gcc`, `make` and Python 3.

```
./setup.sh
cd firmware && make             # DSP
cd ../firmware_gd32 && make     # screen and controls
cd .. && tools/make_webfw.py    # copies both into editor/firmware/
```

```
python firmware/tests/run_host_tests.py          # effects, looper, drums, USB
python firmware_gd32/tests/ui_host_test.py out   # pedal screen, writes pictures to out/
node editor/test/ui_smoke.mjs                    # editor; each file in editor/test/ runs on its own
```

| Folder | Content |
|---|---|
| `firmware/` | DSP firmware (i.MX RT1052), no vendor SDK |
| `firmware_gd32/` | screen, controls, USB-MIDI (GD32F103) |
| `editor/` | web editor, installer, manual |
| `sounds/` | amps, cabs, presets and the scripts that made them |
| `docs/` | hardware notes, protocols, flashing |
| `tools/`, `nam/`, `re/`, `demo/` | command line tools, NAM reference tests, update-mode client, demo pack |

`tools/pinfinder/` is a test build and an ESP32 sketch for finding free pins on the board. It has not been tried on the board's pins yet.

## Known limits
- USB ids 1209:0001 (MIDI, from the original) and 1209:0002 (recording) are shared test ids of pid.codes, for development only. A product or a wider release needs its own.
- USB recording is untested on real hardware. Synths, harmonies, arpeggios and the learning screens follow one note at a time.

## Credits and licence
- **[OpenGE150](https://github.com/dtnprt/OpenGE150)** by dtnprt and contributors: the project this is built on. MIT.
- **[NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore)** by Steven Atkinson: the amp modelling. MIT.
- **Amp captures** by Tim R, Phillipe P, Sascha S, Helga B and Jason Z, from [pelennor2170/NAM_models](https://github.com/pelennor2170/NAM_models). GPL-3.0.
- **Cab recordings** (`sounds/real/cabs/`, numbers 1 to 11) from the Early Access Pack of [Soundwoofer](https://soundwoofer.com) and its contributors, among them Rocksta Reactions. Soundwoofer
  [announced its library as public domain](https://www.kvraudio.com/news/soundwoofer-launches-new-section-of-public-domain-impulse-response-library-47884), but the pack itself has no licence file. If you hold rights to them and want them removed, please open an issue.
- **[Kuudere Visual Novel Sprite](https://opengameart.org/content/kuudere-visual-novel-sprite)** by LisadiKaprio: basis of the tuner guitarist. CC BY 4.0, changed.
- **Terminus** font. SIL OFL 1.1.

Code: MIT, see [LICENSE](LICENSE). The files in `sounds/real/amps/` are GPL-3.0. The MIT licence does not cover the Soundwoofer recordings in `sounds/real/cabs/`. Details: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Unofficial, and not affiliated with or supported by Mooer Audio. "Mooer" and "GE150" are trademarks of their owners. No Mooer firmware, models or IRs are included.
