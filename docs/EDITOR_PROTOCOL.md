# Editor-Protokoll (USB-MIDI SysEx) und Pegelrahmen

Stand 2026-12-15: gebaut, Editor-Seite gegen ein simuliertes Gerät getestet (`editor/test/sim_test.mjs`), **am echten Gerät noch nicht erprobt**.

## SysEx (PC <-> GD32, Port "OpenGE150 MIDI")
`F0 7D 'O' 'G' <cmd> <Daten, je Byte < 0x80> F7`

| cmd | Richtung | Bedeutung |
|---|---|---|
| 01 | PC -> GD32 | PING -> `41 major minor` (v0.13 = `00 0D`) |
| 02 | PC -> GD32 | STATUS -> `42` + 33 Datenbytes (siehe unten) |
| 03 | PC -> GD32 | NAME `kind idx` (0 Modell, 1 IR) -> `43` + ASCII |
| 10 | PC -> GD32 | SET `blk par hi lo` -> `50 status` (blk 2 AMP, 3 CAB, 4 NS; par 0 = an/aus, 1 = Typ, 2+j = Parameter j; Wert 14 Bit) |
| 11 | PC -> GD32 | SYS `id hi lo` -> `51 status` (id 0 Pedal an/aus, ab v0.23 Teil des Presets; 1 Kalibrierung zurücksetzen, global) |
| 16 | PC -> GD32 | SGET -> `56` + 13 Bytes: `eq_on cab_r ped_tgt flags midi_ch ped_mode view n_cab tun_hz_hi tun_hz_lo tun_conf tun_fresh in_trim` (in_trim = Eingangspegel in dB + 20, ab v0.24; flags: 1 MIDI send PC AUS, 2 receive PC AUS, 4 CC AUS, 8 Cab-Sim AUS, 16 Grossanzeige, 32 FX only ab v0.31; view 0 normal / 1 Debug / 2 Tuner; Tuner-Frequenz in 0,1 Hz). Ab v0.25 sechs weitere Bytes: `drum_on drum_pattern bpm_hi bpm_lo drum_level drum_patterns`, siehe `DRUMS.md`. Ab v0.30 drei weitere: `hiss_ok hiss hiss_thr` (hiss_ok = RT ab v0.15, hiss 0..100 %, hiss_thr 0..18 = -9..+9 dB) |
| 17 | PC -> GD32 | SSET `id hi lo` -> `57 status`. id: 0 EQ an, 1 CAB R (0 = wie links, 1..n), 2 Pedal-Ziel (0 Ausgang / 1 Eingang), 3 MIDI send PC, 4 MIDI receive PC, 5 MIDI CC (je 1 = an), 6 Cab-Sim global, 7 Grossanzeige, 8 MIDI-Kanal (0..15, 16 = Omni), 9 Tuner an/aus, 10 Einstellungen + Presets im Flash speichern, 11 Eingangspegel (dB + 20, 0..40; global, vor Pegelanzeige, Gate und Gain). Ab v0.25: 12 Drums an, 13 Pattern, 14 Tempo in BPM, 15 Drum-Pegel (`DRUMS.md`). Ab v0.30: 16 Rauschfilter 0..100 %, 17 Schwelle des Rauschfilters 0..18 = -9..+9 dB. Ab v0.31: 18 FX only (Amp und Cab aus, für alle Presets) |
| 18 | PC -> GD32 | FXGET `preset` (0..31, ab v0.31 0..95, 7F = aktueller Zustand) -> `58 avail` + 30 Bytes Effektsatz, ab v0.25, siehe `EFFECTS_LOOPER.md` |
| 19 | PC -> GD32 | FXSET `block par hi lo` (sofort wirksam) -> `59 status` |
| 1A | PC -> GD32 | FXPUT `preset` + 30 Bytes Effektsatz (ins RAM, wie PSET) -> `5A status` |
| 1C | PC -> GD32 | GRPGET `7F` -> `5C slots groups` + group of every slot (7F = free), from v0.31; GRPGET `group` -> `5C group` + 16 characters (spaces: this group does not exist). Presets have 96 slots then. If the pedal has no memory for groups, slots is 32 |
| 1D | PC -> GD32 | GRPSET `0 group name16` -> `5D status`: name or rename a group, only spaces removes it (refused while presets are in it). `1 slot group` -> `5D status`: put a slot into a group, 7F frees it. Stored with SSET 10 or COMMIT (14) |
| 1B | PC -> GD32 | LOOP `action hi lo` -> `5B status state pos_hi pos_lo len_hi len_lo level flags` |
| 30 | PC -> GD32 | FWINFO -> `70` + enc7{status, proto, Zwischenspeicher u32, max. Laenge u32, Version major minor} |
| 34 | PC -> GD32 | FWERASE enc7{len u32} -> `74 status` (Zwischenspeicher fuer len Byte loeschen) |
| 31 | PC -> GD32 | FWDATA enc7{off u32, <=256 Byte} -> `71 status` (wiederholbar: gleiche Daten erneut schreiben ist ok) |
| 32 | PC -> GD32 | FWCRC enc7{len u32} -> `72` + enc7{status, crc32 u32} |
| 33 | PC -> GD32 | FWINSTALL enc7{len u32, crc32 u32} -> `73 status`; bei 0 kopiert eine RAM-Routine das Image nach 0x08004000 und das Geraet startet neu |
| 35 | PC -> GD32 | MEMREAD enc7{op, addr u32} -> `75` + enc7{status, data}, from v0.29: reads the memory chip with Mooer's presets and settings, which OpenGE150 never writes. op 0 JEDEC id (3 bytes), 1 = 256 bytes at addr, 2 = CRC32 of the 4 KB at addr |
| 20 | PC -> GD32 | RT-Rahmen (7-Bit-kodiert, `FD ...`) durchreichen -> `21` oder `7F 20` bei Timeout (1,5 s) |

**STATUS-Daten:** `rt_ok in out flags amp_on amp_type cab_on cab_type ns_on n_amp n_cab master ped_mode ped_hi ped_lo`,
dann AMP p0..p5 (Gain, Bass, Mid, Treble, Presence, Master) und NS p0..p2 (Schwelle, Release, Tiefe), je `hi lo` (14 Bit).
`in`/`out`: 0..127 = -60..0 dBFS. `flags`: 1 Gate offen, 2 Clip, 4 Modell aktiv, 8 Paket gültig.

## Einstellungen -> Wirkung im RT
- Gain `-20..+20 dB`, Bass/Mid/Treble/Presence `±12 dB`, Master `-36..0 dB` (zusammen mit MASTER-Poti und Pedal).
- Gate (vor dem NAM, Block F5): Schwelle `-80..-20 dBFS`, Release `20..500 ms`, Tiefe `10..80 dB`, Hold 50 ms, Hysterese 3 dB.

## RT <-> GD32 (UART)
- RT -> GD32: **`E7 hz_hi hz_lo conf`** (nur bei laufendem Tuner, alle ~100 ms; Tonhoehe in 0,1 Hz, conf 0..127, 0 = kein Ton), `E6 mittel max 0` Rechenlast alle ~0,5 s.
- GD32 -> RT: `FB 89 dB+20` globaler Eingangspegel (ab RT v0.4, aeltere ignorieren ihn).
- GD32 -> RT: `FB 90` Rauschfilter 0..100 % (Start 50), `FB 91` Schwelle 0..18 = -9..+9 dB (Start 9), ab RT v0.15.
- GD32 -> RT: `FB 88 1/0` Tuner an/aus (Ausgang stumm; 2 = nur zuhoeren, Ton bleibt an, fuer "Learn guitar", ab RT v0.15; der RT schaltet den Tuner bei jedem Handshake-Poll `FB 86` aus).
- RT -> GD32: **`E5 in out flags`** alle 50 ms (je 7 Bit). Pause 300 ms nach jedem Upload-Rahmen, damit sich Antworten nicht mischen.
- GD32 -> RT, ab UI v0.25 / RT v0.5: `FB 8A..8D` Drums (an, Pattern, Tempo, Pegel), `FB 8E` Looper-Aktion, `FB 8F` Looper-Pegel;
  `F0 F1 F7 F8 F9` Effektbloecke (`81` = 0 aus, sonst Typ + 1; `82 83 84` = p0..p2). Die Effekte im RT bleiben aus, bis einmal
  `FB 8F` angekommen ist: Eine aeltere UI-Firmware sendet beim Start noch Mooer-Werte fuer diese Bloecke.
- RT -> GD32, ab RT v0.5: `E9 state pos flags` und `EA len_hi len_lo 0` zum Looper. Zusaetzlich zu `EFFECTS_LOOPER.md` kommen beide
  in jedem Zustand mindestens einmal pro Sekunde, weil der GD32 beim Holen von Namen und bei Uploads einzelne Rahmen verlieren kann.
- Upload-Rahmen `FD cmd lenL lenH payload crc16`: `01 INFO`, `02 NAME kind idx`, `10 ERASE`, `11 WRITE`, `12 CRC`, `13 APPLY` (siehe `firmware/src/ota.h`).

## Bedienung am Gerät
Ab UI-Firmware v0.25 siehe `PEDAL_CONTROLS.md`.

## Speicherung im GD32 (ab v0.25)
Kopf, Presets und Pedal-Kalibrierung in der 2-KB-Seite sind unveraendert. Dahinter liegt ein Zusatzblock von 656 Byte (Kennung, Version 1,
Drum-Pattern, -Tempo und -Pegel, Looper-Pegel, 32 x 5 Effektbloecke, CRC32). Fehlt er oder ist er beschaedigt, gelten Startwerte
und die Presets werden trotzdem geladen. Aeltere Firmware ignoriert ihn und schreibt ihn beim naechsten Speichern nicht mit.

## GD32-Selbstupdate (v0.16, `ogtool.py gd32update`, Editor-Abschnitt "UI firmware (GD32) over USB")
Das App-Image (gelinkt fuer 0x08004000, `firmware_gd32/build/ge150_gd32_padded.bin`) wird erst in den Zwischenspeicher `0x08040000..` im GD32-Flash
geschrieben (max. 240 KB, nur wenn der Flash >= 384 KB hat), per CRC32 und Vektortabelle (SP im RAM, Reset/NMI/HardFault Thumb-Adressen im Image)
geprueft und erst dann von einer Routine im RAM (`fw_install_ram`, Interrupts aus, bis zu 3 Versuche mit Vergleich) auf 0x08004000 kopiert; danach Reset.
Bootloader und Ausleseschutz bleiben unberuehrt. Bricht der Strom beim Kopieren ab, bleibt der Update-Modus (beide Fusstaster beim Einschalten) als Rettung.
status: 0 ok, 1 kein Zwischenspeicher/ungueltige Angabe, 2 Flashfehler, 3 Laenge, 4 CRC, 5 Vektortabelle.
Die erste Installation einer Firmware mit diesem Befehl braucht einmalig den Update-Modus (`update_protocol.py --flash-gd32`, laesst RT und Paket unangetastet).

PGET (04) liefert ab v0.20 32 Datenbytes: die 30 bekannten plus `rsv0` (bit0 EQ aus, bit1 Pedal-Ziel Eingang, ab v0.23 bit2 Pedal an) und `rsv1` (CAB R). PSET (12) nimmt diese zwei Bytes optional am Ende an.

PSET und FXPUT auf den gerade gewaehlten Platz: PSET laedt das Preset wie bisher sofort neu (die Aenderung ist hoerbar), FXPUT ab v0.25 ebenso. PSET laesst die
gespeicherten Effekte des Platzes unveraendert; der Editor sendet erst PSET, dann FXPUT.
