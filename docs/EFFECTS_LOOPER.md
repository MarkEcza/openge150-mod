# Effects and looper: contract between editor, UI firmware (GD32) and DSP firmware (RT1052)

Needs UI firmware v0.25 and DSP firmware v0.5, like the drums (`DRUMS.md`). All algorithms are our own; nothing is taken from Mooer.

## Signal chain
input trim -> gate -> **FX** -> **DRIVE** -> amp (NAM) -> EQ -> cab -> **MOD** -> **DELAY** -> **REVERB** -> output level -> **looper** -> drums -> output

Mono up to the cab, stereo from there on. The order is fixed. A block that is off is bypassed: with all five off, the looper empty and
the drums off, the output is bit-identical to the chain without them.

## Effect blocks
Every block has on/off, a type and three parameters. They belong to the preset. Parameters are 0..100 unless noted.

| Block | UART | Types (index = protocol value) | p0 | p1 | p2 |
|---|---|---|---|---|---|
| 0 FX | F0 | 0 Compressor, 1 Boost, 2 Auto Wah, 3 Foot Wah, 4 Whammy, *5 Synth Lead, 6 Synth Bass, 7 Arpeggio, 8 Pitch Arp, 9 Octaver, 10 Swell, 11 Bit Crush*, **12 Harmony, 13 Synth Pad, 14 Sync Lead, 15 Duo Synth, 16 Organ, 17 Talk Box** | see below | see below | Level |
| 1 DRIVE | F1 | 0 Overdrive, 1 Distortion, 2 Fuzz, **3 Octave Fuzz, 4 Metal** | Gain | Tone | Level |
| 2 MOD | F7 | 0 Chorus, 1 Flanger, 2 Phaser, 3 Tremolo, *4 Rotary, 5 Ring Mod, 6 Slicer*, **7 Vibrato, 8 Auto Pan, 9 Detune, 10 Step Filter** | Rate | Depth | Mix |
| 3 DELAY | F8 | 0 Digital, 1 Analog, 2 Ping Pong, *3 Reverse*, **4 Tape, 5 Dual** | Time, 20..1000 ms | Feedback | Mix |
| 4 REVERB | F9 | 0 Room, 1 Hall, 2 Plate, *3 Shimmer*, **4 Abyss, 5 Gated** | Decay | Tone | Mix |

FX p0/p1: Compressor Sustain/Attack, Boost Drive/Tone, Auto Wah Sensitivity/Resonance, Foot Wah Range/Resonance, Whammy Interval/Tone,
Synth Lead Filter/Glide, Synth Bass Filter/Resonance, Arpeggio and Pitch Arp Pattern/Speed, Octaver Sub/Up, Swell Attack/Sensitivity, Bit
Crush Rate/Bits. MOD: Ring Mod Frequency/Depth, Slicer Speed/Pattern. REVERB: Shimmer has Shimmer (amount) instead of Tone.
Level 50 is unity gain.

**Foot Wah and Whammy** are played with the expression pedal (`FB 80`, 0 heel .. 4095 toe). While FX is on with type 3 or 4 the pedal does
not change the output or input level, whatever `FB 87` says, and the GD32 sends its position even if the pedal is off in the preset. Before
the pedal has learned its range the GD32 sends toe, for the whammy heel.
- Foot Wah: resonant filter, 350 Hz at the heel to 1.3 .. 4 kHz at the toe (Range).
- Whammy: heel = input unchanged. Toe = interval `round(p0 / 10)` of -24 -12 -5 +5 +7 +12 +14 +16 +17 +19 +24 semitones. Meant for single
  notes and power chords; chords whose notes have no common period within 40 ms get rough.

Defaults: all off, type 0, FX 50/50/50, DRIVE 40/50/50, MOD 30/50/50, DELAY 400 ms/30/30, REVERB 40/50/25.
Feedback 100 must still decay. Mix 0 is dry only.

## Effects of DSP v0.11 (*italic* in the table)
They need DSP firmware v0.11 and UI firmware v0.26. With an older DSP the GD32 keeps such a block off, refuses the type, and FXGET says so.

- **Pattern** and **Speed** have eleven values: `round(value / 10)`.
  Pattern: Octaves, Fifths, Major, Minor, MinRoll, Sus4, Major7, Minor7, Dimin., Penta, Arcade.
  Speed: 1/2, 1/4., 1/4, 1/8., 1/4T, 1/8, 1/16., 1/8T, 1/16, 1/16T, 1/32 (dot = dotted, T = triplet).
  Slicer pattern: Pulse, Offbeat, Gallop, 3-3-2, Samba, Bossa, L-R, LL-RR, Weave, Answer, Chaos (eight steps, some different left and right).
- **Tempo** is that of the drums (`FB 8C`), also while they are off. While they play, the steps lie on their beat. Without them an arpeggio
  starts with each picked note.
- **Synth Lead, Synth Bass, Arpeggio** replace the guitar by a synthesiser that follows its note, bends included. One note at a time, 60 Hz
  to 1.6 kHz; chords confuse them. The note is recognised about 25 ms after the pick (low strings up to 40 ms).
- **Pitch Arp** shifts the guitar itself, like the whammy; power chords work too.
- **Reverse** plays stretches of Time backwards, mono. **Shimmer** feeds the hall back an octave higher.

## Effects of DSP v0.15 (**bold** in the table)
They need DSP firmware v0.15 and UI firmware v0.30. Older firmware is treated as above.

- **Harmony** (Interval, Key, Mix) adds a second voice that stays in the key. **Duo Synth** (Interval, Key, Level) does the same with two
  synth voices. Interval = `round(value / 10)`: Oct-, 6th-, 5th-, 4th-, 3rd-, 3rd+, 4th+, 5th+, 6th+, Oct+, 3rd+5th (two voices).
  Key = 24 values, index `(value * 23 + 50) / 100`, value `(index * 100 + 11) / 23`: C Cm C# C#m D Dm Eb Ebm E Em F Fm F# F#m G Gm Ab G#m A Am Bb Bbm B Bm.
  One note at a time. A note outside the key moves like the next lower note in it.
- **Synth Pad** Filter/Attack, **Sync Lead** Tone/Sweep, **Organ** Drawbars/Percussion follow one note like Synth Lead.
- **Talk Box** Vowels/Sensitivity: how hard you play moves from one vowel to the other. Works with chords.
- **Octave Fuzz** folds the wave, which adds the octave above. **Metal** is a tight two-stage distortion. Both Gain/Tone/Level.
- **Vibrato**, **Auto Pan**: Rate/Depth/Mix. **Detune**: Detune/Delay/Mix, left up and right down. **Step Filter**: Speed/Resonance/Mix, eight steps at the
  tempo of the drums, speeds as above.
- **Tape** has moving pitch and darker repeats, **Dual** different times left and right. Time/Feedback/Mix as usual.
- **Abyss** repeats an octave lower each time, **Gated** stops abruptly. Abyss: Decay/Depth (amount of the octave)/Mix, Gated: Length/Tone/Mix.

## Editor <-> GD32 (SysEx `F0 7D 'O' 'G' <cmd> ... F7`)
Effect record = 30 bytes: 5 blocks in the order above, each `on type p0_hi p0_lo p1 p2` (`p0 = hi << 7 | lo`).

| cmd | Data | Reply |
|---|---|---|
| 18 FXGET | `preset` 0..31 = stored preset, 7F = live state | `58 avail` + effect record |
| 19 FXSET | `block par hi lo`, live; par 0 on, 1 type, 2..4 = p0..p2 | `59 status` |
| 1A FXPUT | `preset` 0..31 + effect record, into RAM like PSET (12) | `5A status` |
| 1B LOOP | `action value_hi value_lo` | `5B status state pos_hi pos_lo len_hi len_lo level flags` |

- status 0 = ok, 1 = out of range or not available, nothing changed. An FXPUT with any invalid field is refused as a whole.
- `avail` = 1 if the DSP firmware is v0.5 or newer, 2 if it also has the effects of v0.11, 3 if it has those of v0.15; otherwise 0 and the editor hides or disables the
  effects. For avail 1 and 2 the editor leaves the missing effects out of presets it writes, and says so.
- Older UI firmware answers `7F cmd` or not at all: the editor treats that as "no effects, no looper". It probes once per connection,
  with FXGET 7F, and only after PING reported v0.25 or newer.
- The existing COMMIT (14), preset select (13) and capture (15) include the effects.
- PSET (12) leaves the slot's stored effects unchanged; the editor sends PSET, then FXPUT. Both change only the stored preset, not the
  live sound.
- `avail` and the pattern count in SGET become valid together, once the GD32 knows the DSP version. The editor probes only after that.

## Looper
Records the stereo guitar signal, without drums. 48 kHz, 16 bit, up to 80 s, one level of undo/redo. Global, not in the preset;
lost at power-off. The recording survives preset changes. Playback follows the MASTER knob.

| action | Meaning |
|---|---|
| 0 | query only |
| 1 | main: empty -> record -> play -> overdub -> play ...; stopped -> play from the start |
| 2 | stop (while recording: close the loop, then stop) |
| 3 | undo / redo the last overdub |
| 4 | clear |
| 5 | playback level, value 0..100, default 80 |

| state | 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| Meaning | not available | empty | recording | playing | overdubbing | stopped |

`pos` and `len` in 0.1 s (14 bit). `flags`: 1 undo possible, 2 redo possible. Recording stops at 80 s and starts playing.
State 0 is reported when the memory test failed: everything else must keep working. Then actions 1..5 return status 1 and pos, len and
flags are 0.

Undo while overdubbing ends the overdub and undoes it (state playing). Stop, undo/redo and clear on an empty looper, and undo/redo with
nothing to undo or redo, change nothing and return status 0. Clear works in every state except 0.

## GD32 <-> RT1052 (UART)
- GD32 -> RT: `F0 F1 F7 F8 F9` with `81` = 0 off, else type + 1, as for the other blocks; `82 83 84` = p0..p2. The type must survive
  "off", so the GD32 keeps it and sends it when switching on. `FB 8E action` (1..4) and `FB 8F level` for the looper.
- RT -> GD32: `E9 state pos flags` (pos 0..127 = share of the loop) every 100 ms while the looper is not empty, and on every change;
  `EA len_hi len_lo 0` (0.1 s) on every change and once a second while recording. Both held back after upload frames, like `E5`.
- `FB 86` (GD32 restarted) does not clear a loop but stops recording, overdubbing and playback. The RT then reports its state.

## Storage in the GD32
The stored page keeps today's header, presets and pedal calibration unchanged. Effects, drum settings and looper level go into an
additional block behind the calibration, with its own magic, version and CRC, inside the same 2 KB page. If it is missing or damaged,
defaults apply and the presets still load. Older firmware ignores it.
