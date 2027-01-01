# Controls and screens on the pedal (UI firmware v0.25)

Tested on a PC against a simulated pedal only, **not yet on real hardware**. Effects, drums and looper also need DSP firmware v0.5;
with an older one the pedal shows a message instead. The bottom line of the screen shows the most important controls of that screen.

## Main view
| Control | Action |
|---|---|
| Top knob | change the value of the selected field |
| Top knob, press | list of models or cab IRs; on an effect tile: open the effect |
| Bottom knob | select a field: model, cab left, cab right, gain, gate, bass, mid, treble, level, FX, DRIVE, MOD, DELAY, REVERB |
| Bottom knob, press | switch that block on/off (cab right: same as left / separate) |
| Left / right footswitch | preset down / up, **on release** |
| Left footswitch, hold 0.7 s | tuner |
| Right footswitch, hold 0.7 s | looper |
| RHYTHM | drums; again: looper; again: back |
| TAP | tap tempo: delay time if DELAY is on, drum tempo while the drums play |
| PLAY | noise gate on/off |
| EXP | big view (preset number and name) on/off; on every other screen: back to the main view |
| SAVE | edit the name, then store the preset |
| SYSTEM | settings, including Effects, Drums, Looper, Tuner, Input level, MIDI, pedal |

At rest the display shows number and name in large type, the dials and the effects. The selected field and the amp and cab names appear when a knob is touched and go 4 s after the last touch;
that first turn (or press of the bottom knob) changes nothing yet.

An amber preset number means: changed, not stored yet. The chips PED, DRUM and LOOP show what is active.

**Moved:** RHYTHM and TAP used to step through the cab IRs. Now select the field CAB LEFT and turn the top knob, or press it for the list.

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
