# Drum machine: contract between editor, UI firmware (GD32) and DSP firmware (RT1052)

Needs UI firmware v0.25 and DSP firmware v0.5. All sounds are synthesised in code; no samples are shipped.
Drums are a global setting, not part of a preset. They are always off after power-on.

## Values
| Value | Range | Default |
|---|---|---|
| on | 0 / 1 | 0, never stored |
| pattern | 0..7 | 1 |
| tempo | 40..240 BPM | 100 |
| level | 0..100 (0 = silent) | 60 |

Patterns (index = protocol value, names are fixed):
0 Metronome, 1 Rock, 2 Hard Rock, 3 Blues Shuffle, 4 Metal, 5 Funk, 6 Ballad, 7 Punk.
All are 4/4 and loop after one or two bars.

## Editor <-> GD32 (SysEx, see EDITOR_PROTOCOL.md)
SGET (`16` -> `56`) appends 6 bytes after `in_trim` (byte 12):

| Byte | 13 | 14 | 15 | 16 | 17 | 18 |
|---|---|---|---|---|---|---|
| Meaning | drum_on | drum_pattern | bpm_hi | bpm_lo | drum_level | drum_patterns (count, 8) |

`bpm = bpm_hi << 7 | bpm_lo`. A reply of 13 bytes or fewer means the firmware has no drums: the editor must not send the ids
below and must say that newer firmware is needed.

The count is 0 when the UI firmware has drums but the DSP firmware is older than v0.5: the editor treats that as "no drums" too.

SSET (`17`, `id hi lo` -> `57 status`), status 1 = out of range or not available, nothing changed:
`12` on, `13` pattern, `14` tempo in BPM, `15` level. The existing id `10` also stores pattern, tempo and level.

## GD32 -> RT1052 (UART, 5-byte frames)
`FB 8A` on, `FB 8B` pattern, `FB 8C` tempo in BPM, `FB 8D` level. 14-bit value as for the other `FB` frames.
Out-of-range values are clamped by the DSP. DSP firmware before v0.5 ignores these frames.
- The GD32 sends pattern, tempo and level, then on, whenever it sends all its settings (e.g. after the DSP restarted).
- `FB 86` (handshake poll of a freshly started GD32) stops the drums, as it already stops the tuner.
- Switching on starts at beat 1. A pattern or tempo change while running takes effect without a gap or a click.

## Audio
Drums are mixed in after the cab IR, on both output channels. They bypass gate, amp, EQ and cab, and do not follow the preset's
amp master or the expression pedal. They do follow the MASTER knob (`FB 82`), and are silent while the tuner runs.
