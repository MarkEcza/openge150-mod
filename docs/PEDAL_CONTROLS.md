# Controls and screens on the pedal (UI firmware v0.25)

Tested on a PC against a simulated pedal only, **not yet on real hardware**. Effects, drums and looper also need DSP firmware v0.5;
with an older one the pedal shows a message instead. Since UI v0.31 the bottom line scrolls and names what each of the six buttons does on that screen; messages cover it for a moment.

## Main view
| Control | Action |
|---|---|
| Top knob | change the value of the selected field |
| Top knob, press | list of models or cab IRs; on an effect tile: open the effect |
| Bottom knob | select a field: model, cab left, cab right, gain, gate, bass, mid, treble, level, FX, DRIVE, MOD, DELAY, REVERB |
| Bottom knob, press | switch that block on/off (cab right: same as left / separate) |
| Left / right footswitch | preset down / up within the group, **on release** |
| Left footswitch, hold 0.7 s | tuner |
| Right footswitch, hold 0.7 s | looper |
| RHYTHM | drums; again: looper; again: back |
| TAP | tap tempo: delay time if DELAY is on, drum tempo while the drums play |
| PLAY | noise gate on/off |
| PLAY, hold 0.7 s | **FX only** on/off: amp and cab off for every preset, stays on until you switch it back (UI v0.31) |
| EXP | big view (preset number and name) on/off; on every other screen: back to the main view |
| Both footswitches together, or EXP held 0.7 s | groups of presets (UI v0.31) |
| SAVE | edit the name, then store the preset |
| SYSTEM | settings, including Effects, Drums, Looper, Tuner, Input level, MIDI, pedal |

At rest the display shows number and name in large type, the dials and the effects. The selected field and the amp and cab names appear when a knob is touched and go 4 s after the last touch;
that first turn (or press of the bottom knob) changes nothing yet.

An amber preset number means: changed, not stored yet. The chips PED, DRUM and LOOP show what is active.

**Moved:** RHYTHM and TAP used to step through the cab IRs. Now select the field CAB LEFT and turn the top knob, or press it for the list.

## Groups of presets (UI v0.31)
96 presets in up to 16 groups, for example one per song. In a group the footswitches only go through the presets of that group, round and round.

| Control | List of groups | In a group |
|---|---|---|
| Bottom knob, footswitches | choose | choose |
| Top knob press, PLAY | open the group | play the preset |
| Both footswitches | play the first preset of the group | play the preset |
| SAVE | rename the group | move the preset to another group |
| Bottom knob press | leave | back to the list |
| Last line | **+ New group** | **+ Save this sound here** |

The 32 presets from before the update are in the group "My presets", in the same order. Deleting groups and presets is done in the editor.

## Effects
| Control | Action |
|---|---|
| Top knob / press | value (delay time in 5 ms steps, faster when spun) / block on/off |
| Bottom knob / press | next field, through all five blocks / back |
| TAP | delay time |
| Footswitches | still change presets |
| SAVE | name and store the preset; effects belong to the preset |

**Foot Wah** and **Whammy** (types of FX) are played with the expression pedal. While one of them is on, the pedal does nothing else, and
the lines Pedal and Pedal controls in the settings show it. The interval of the whammy moves one step per click of the top knob.

## Learn guitar (SYSTEM, first line; UI v0.30)
The sound stays on and the pedal listens, one note at a time (needs DSP firmware v0.15; without it everything is shown but nothing is heard).

| Control | Action |
|---|---|
| Bottom knob / press | next field / back to the list, then out |
| Top knob | value of the field |
| Top knob press, PLAY | open; Chords: next shape; Scales: start and stop practice; Key: next chord; Jam: drums on/off; Find the note: new note |
| Footswitches | Chords: shape; Scales: box; Key: chord; Jam: left tap tempo, right drums on/off; Find the note: left show it, right skip |
| RHYTHM | drums on/off, without leaving |
| TAP | tempo of the drums |

- **Chords:** 17 kinds on 12 roots, 625 shapes with fingers and notes. Each string turns green once its note was heard.
- **Scales:** 16 scales, whole neck or box by box. Practice goes up and down the box, counts wrong notes and the time.
- **Chords of a key:** the seven chords of a major or minor key, as triads or sevenths.
- **Jam:** 12 progressions with the drums. It shows this chord, the next one, and a scale to solo with.
- **Find the note:** names a note and a string. Four levels, all strings or a single one.

## Drums
| Control | Action |
|---|---|
| Top knob / press, PLAY, right footswitch | value / start and stop |
| Bottom knob / press | tempo, pattern, level / back |
| Left footswitch or TAP | tap tempo |
| SAVE | store pattern, tempo and level (also stored on leaving, if changed) |

The drums keep playing after leaving. They are always off after power-on. While they run the RHYTHM lamp is lit and TAP flashes on the
beat. The GD32 counts the beat itself, so the lamps can drift slightly against the sound.

## Looper
| Control | Action |
|---|---|
| Right footswitch (on press), top knob press, PLAY | record -> play -> overdub -> play ...; stopped: play from the start |
| Left footswitch, short | stop |
| Left footswitch, hold 0.9 s | undo / redo the last overdub |
| Left footswitch, hold 2.5 s while stopped | clear, with a progress bar |
| TAP | undo / redo |
| Top knob | playback level |
| Hold left + tap right (within 0.9 s), bottom knob press, RHYTHM or EXP | leave; the loop keeps playing |

Up to 80 s, stereo, without the drums. The loop survives preset changes and is lost at power-off.
