"""Writes the preset files for the editor (Presets > import). MIT. Usage: make_presets.py <output folder> [--real]
--real: for the captured amps and measured cabs in sounds/real, otherwise for our own designs in sounds/. Models and cabs are referred to by position, so load them in the order given in sounds/README.md."""
import json, os, sys
CLEAN, HONEY, ROYAL, VIOLET, IRON, BASS = range(6)
OPEN, CHIME, VINT, MODERN, BASS410, FLAT = range(6)
TWIN, MAGNA, AC15, SHIRLEY, JCM, SPLAWN, E5152, P6505, DUG = range(9)                                          # sounds/real/amps
C_COMBO, C_OPEN, C_1960, C_JCM, C_MESA, C_EX, C_BASS, C_TWIN, C_MF, C_CUSTOM, C_TRACE, C_FLAT = range(12)                                        # sounds/real/cabs
DEF = dict(fx=(0, (50, 50, 50)), drive=(0, (40, 50, 50)), mod=(0, (30, 50, 50)), delay=(0, (400, 30, 30)), reverb=(0, (40, 50, 25)))
COMP, BOOST, WAH, FOOT, WHAMMY, LEAD, SBASS, ARP, PARP, OCT, SWELL, CRUSH = range(12); OD, DIST, FUZZ = range(3); CHORUS, FLANGER, PHASER, TREM, ROTARY, RING, SLICER = range(7)
DIGI, ANALOG, PING, REV = range(4); ROOM, HALL, PLATE, SHIM = range(4)
# named values: arpeggio pattern, note length, slicer pattern
OCTS, FIFTHS, MAJ, MIN, ROLL, SUS, MAJ7, MIN7, DIM, PENTA, ARCADE = range(0, 101, 10); N2, N4D, N4, N8D, N4T, N8, N16D, N8T, N16, N16T, N32 = range(0, 101, 10)
PULSE, OFFBEAT, GALLOP, TRES, SAMBA, BOSSA, LR, LLRR, WEAVE, ANSWER, CHAOS = range(0, 101, 10)


def preset(name, model=None, cab=FLAT, amp=(50, 50, 50, 50, 50, 80), gate=None, cab_r=None, **fx):
    """amp = gain bass mid treble presence master (50 = neutral). gate = threshold release depth. An effect given here is switched on."""
    assert len(name) <= 16 and all(k in DEF for k in fx), name
    only = model is None
    return dict(name=name, ampOn=not only, model=model or 0, cabOn=True, ir=cab, nsOn=gate is not None, amp=[50] * 5 + [100] if only else list(amp),
                gate=list(gate or (40, 35, 60)), eqOff=only, pedalIn=False, pedalOn=False, cabR=0 if cab_r is None else cab_r + 1,
                fx={k: dict(on=k in fx, type=fx.get(k, d)[0], p=list(fx.get(k, d)[1])) for k, d in DEF.items()})


AMP = [
    preset('Glass Clean', CLEAN, OPEN, (50, 50, 50, 54, 52, 69), fx=(COMP, (35, 45, 52)), reverb=(PLATE, (38, 60, 22))),
    preset('Chorus Clean', CLEAN, CHIME, (48, 50, 48, 55, 52, 81), cab_r=OPEN, fx=(COMP, (40, 40, 50)), mod=(CHORUS, (25, 45, 45)), reverb=(HALL, (45, 55, 24))),
    preset('Funk Snap', CLEAN, CHIME, (52, 42, 48, 58, 56, 65), fx=(COMP, (60, 65, 54)), reverb=(ROOM, (25, 60, 14))),
    preset('Surf Spring', CLEAN, OPEN, (52, 48, 50, 58, 52, 60), mod=(TREM, (52, 45, 100)), reverb=(PLATE, (60, 70, 40))),
    preset('Ambient Clouds', CLEAN, CHIME, (50, 45, 48, 52, 50, 74), cab_r=OPEN, fx=(COMP, (55, 30, 50)), mod=(CHORUS, (15, 40, 35)), delay=(PING, (520, 48, 36)), reverb=(HALL, (85, 45, 48))),
    preset('Honey Blues', HONEY, OPEN, (52, 50, 52, 50, 50, 72), reverb=(ROOM, (35, 50, 20))),
    preset('Blues Lead', HONEY, OPEN, (58, 48, 56, 52, 52, 59), drive=(OD, (38, 52, 58)), delay=(ANALOG, (340, 22, 18)), reverb=(PLATE, (40, 50, 20))),
    preset('Honey Tremolo', HONEY, OPEN, (46, 52, 50, 50, 48, 81), mod=(TREM, (40, 55, 100)), reverb=(PLATE, (50, 50, 28))),
    preset('Slapback Twang', HONEY, OPEN, (48, 46, 48, 57, 54, 72), fx=(COMP, (45, 50, 52)), delay=(ANALOG, (115, 8, 34)), reverb=(ROOM, (25, 55, 14))),
    preset('Royal Rhythm', ROYAL, VINT, (50, 50, 50, 50, 50, 64), gate=(30, 35, 45), reverb=(ROOM, (30, 45, 14))),
    preset('Royal Pushed', ROYAL, VINT, (54, 46, 54, 52, 52, 60), gate=(34, 30, 50), drive=(OD, (22, 55, 65)), reverb=(ROOM, (30, 45, 14))),
    preset('Royal Phase', ROYAL, VINT, (48, 48, 52, 50, 50, 74), gate=(32, 35, 45), mod=(PHASER, (18, 60, 50)), delay=(ANALOG, (380, 25, 18)), reverb=(PLATE, (40, 45, 18))),
    preset('Garage Fuzz', ROYAL, CHIME, (42, 52, 48, 48, 46, 76), gate=(38, 30, 60), drive=(FUZZ, (62, 48, 46)), reverb=(ROOM, (35, 45, 18))),
    preset('Violet Solo', VIOLET, VINT, (50, 50, 52, 50, 50, 70), gate=(36, 40, 50), delay=(ANALOG, (420, 32, 24)), reverb=(PLATE, (50, 45, 22))),
    preset('Violet Wah', VIOLET, VINT, (50, 48, 52, 50, 50, 71), gate=(36, 40, 50), fx=(WAH, (55, 50, 50)), delay=(DIGI, (360, 25, 18)), reverb=(PLATE, (40, 45, 18))),
    preset('Violet Skies', VIOLET, VINT, (50, 48, 50, 50, 50, 74), cab_r=MODERN, gate=(36, 45, 50), mod=(CHORUS, (18, 35, 30)), delay=(PING, (460, 42, 32)), reverb=(HALL, (70, 45, 34))),
    preset('Iron Tight', IRON, MODERN, (48, 50, 50, 50, 50, 63), gate=(48, 14, 80)),
    preset('Iron Wide', IRON, MODERN, (48, 50, 48, 50, 52, 64), cab_r=VINT, gate=(48, 16, 80), drive=(OD, (10, 58, 68)), reverb=(ROOM, (20, 45, 10))),
    preset('Iron Solo', IRON, VINT, (50, 46, 56, 50, 48, 56), gate=(44, 30, 65), delay=(DIGI, (400, 30, 24)), reverb=(PLATE, (50, 45, 22))),
    preset('Anchor Bass', BASS, BASS410, (50, 50, 50, 50, 50, 64), fx=(COMP, (50, 45, 50))),
]
REAL = [
    preset('Twin Clean', TWIN, C_COMBO, (50, 60, 58, 28, 38, 88), fx=(COMP, (35, 45, 52)), reverb=(PLATE, (38, 60, 22))),
    preset('Twin Chorus', TWIN, C_COMBO, (48, 60, 56, 28, 40, 96), cab_r=C_OPEN, fx=(COMP, (40, 40, 50)), mod=(CHORUS, (25, 45, 45)), reverb=(HALL, (45, 55, 24))),
    preset('Twin Surf', TWIN, C_TWIN, (52, 58, 57, 30, 40, 76), mod=(TREM, (52, 45, 100)), reverb=(PLATE, (60, 70, 40))),
    preset('Twin Ambient', TWIN, C_COMBO, (50, 56, 56, 32, 40, 88), cab_r=C_OPEN, fx=(COMP, (55, 30, 50)), mod=(CHORUS, (15, 40, 35)), delay=(PING, (520, 48, 36)), reverb=(HALL, (85, 45, 48))),
    preset('Magna Warm', MAGNA, C_COMBO, (52, 50, 50, 52, 50, 63), reverb=(ROOM, (35, 50, 20))),
    preset('Magna Jazz', MAGNA, C_OPEN, (44, 54, 52, 38, 42, 76), fx=(COMP, (35, 40, 52)), reverb=(ROOM, (40, 40, 16))),
    preset('Magna Blues', MAGNA, C_COMBO, (58, 48, 53, 62, 58, 48), drive=(OD, (38, 52, 58)), delay=(ANALOG, (340, 22, 18)), reverb=(PLATE, (40, 50, 20))),
    preset('AC15 Chime', AC15, C_OPEN, (50, 54, 52, 40, 44, 68), reverb=(ROOM, (32, 55, 18))),
    preset('AC15 Slapback', AC15, C_COMBO, (47, 48, 50, 50, 50, 64), fx=(COMP, (45, 50, 52)), delay=(ANALOG, (115, 8, 34)), reverb=(ROOM, (25, 55, 14))),
    preset('Shirley Crunch', SHIRLEY, C_1960, (50, 50, 50, 50, 50, 64), gate=(30, 35, 45), reverb=(ROOM, (30, 45, 14))),
    preset('Shirley Phase', SHIRLEY, C_JCM, (48, 48, 52, 50, 50, 72), gate=(32, 35, 45), mod=(PHASER, (18, 60, 50)), delay=(ANALOG, (380, 25, 18)), reverb=(PLATE, (40, 45, 18))),
    preset('JCM Crunch', JCM, C_1960, (50, 50, 50, 50, 50, 64), gate=(32, 32, 48), reverb=(ROOM, (30, 45, 14))),
    preset('JCM Whammy', JCM, C_MF, (54, 46, 54, 50, 50, 59), gate=(36, 28, 55), fx=(WHAMMY, (50, 65, 50)), drive=(OD, (22, 55, 65)), delay=(DIGI, (380, 25, 16)), reverb=(ROOM, (30, 45, 14))),
    preset('JCM Fuzz', JCM, C_COMBO, (42, 50, 48, 62, 58, 63), gate=(38, 30, 60), drive=(FUZZ, (62, 48, 46)), reverb=(ROOM, (35, 45, 18))),
    preset('Splawn Solo', SPLAWN, C_JCM, (50, 52, 51, 62, 56, 58), gate=(38, 40, 50), delay=(ANALOG, (420, 32, 24)), reverb=(PLATE, (50, 45, 22))),
    preset('Splawn Foot Wah', SPLAWN, C_CUSTOM, (50, 50, 51, 60, 55, 67), gate=(38, 40, 50), fx=(FOOT, (50, 45, 52)), delay=(DIGI, (360, 25, 18)), reverb=(PLATE, (40, 45, 18))),
    preset('5152 Rhythm', E5152, C_MESA, (48, 50, 50, 50, 50, 67), gate=(46, 16, 78)),
    preset('5152 Solo', E5152, C_JCM, (50, 47, 56, 50, 48, 58), gate=(44, 30, 65), delay=(DIGI, (400, 30, 24)), reverb=(PLATE, (50, 45, 22))),
    preset('6505 Metal', P6505, C_EX, (50, 44, 50, 53, 52, 67), cab_r=C_MESA, gate=(48, 14, 80)),
    preset('dUg Bass', DUG, C_BASS, (50, 50, 50, 50, 50, 67), fx=(COMP, (50, 45, 50)), gate=(34, 30, 50)),
]


# No amp, no cab, EQ off: for the front or the effects loop of a real amp.
def effects_only(flat):
    return [
        preset('FX Compressor', cab=flat, fx=(COMP, (50, 45, 52))),
        preset('FX Clean Boost', cab=flat, fx=(BOOST, (0, 50, 68))),
        preset('FX Overdrive', cab=flat, drive=(OD, (42, 52, 52))),
        preset('FX Distortion', cab=flat, gate=(38, 28, 60), drive=(DIST, (58, 50, 46))),
        preset('FX Fuzz', cab=flat, gate=(40, 28, 65), drive=(FUZZ, (70, 48, 44))),
        preset('FX Foot Wah', cab=flat, fx=(FOOT, (50, 45, 50))),
        preset('FX Whammy', cab=flat, fx=(WHAMMY, (50, 70, 50))),
        preset('FX Chorus', cab=flat, mod=(CHORUS, (25, 50, 48))),
        preset('FX Phaser', cab=flat, mod=(PHASER, (22, 65, 50))),
        preset('FX Analog Echo', cab=flat, delay=(ANALOG, (380, 40, 34))),
        preset('FX Hall', cab=flat, reverb=(HALL, (60, 50, 34))),
        preset('FX Ambient Wash', cab=flat, mod=(CHORUS, (14, 35, 30)), delay=(PING, (500, 50, 38)), reverb=(HALL, (88, 42, 52))),
        preset('FX Flanger', cab=flat, mod=(FLANGER, (15, 60, 48))),
        preset('FX Tremolo', cab=flat, mod=(TREM, (45, 60, 100))),
        preset('FX Auto Wah', cab=flat, fx=(WAH, (55, 55, 50))),
        preset('FX Slapback', cab=flat, delay=(ANALOG, (115, 10, 38))),
        preset('FX Room', cab=flat, reverb=(ROOM, (32, 52, 24))),
        preset('FX Plate Solo', cab=flat, fx=(BOOST, (12, 55, 60)), delay=(DIGI, (400, 30, 24)), reverb=(PLATE, (50, 52, 26))),
    ]

# The synth bank: original sounds from the effects of DSP firmware v0.11. No amp, no cab. master = the level that makes them as loud as the bare guitar (render.py --set-synth).
# Arpeggios and slicers follow the tempo of the drums.
def synth_bank(flat):
    def s(name, master, **fx): return preset(name, cab=flat, **fx) | dict(amp=[50] * 5 + [master])
    return [
        s('Neon Runner', 100, fx=(ARP, (MIN7, N16, 70)), mod=(CHORUS, (22, 45, 40)), delay=(PING, (450, 42, 34)), reverb=(PLATE, (45, 60, 22))),
        s('Arcade Boss', 100, fx=(ARP, (ARCADE, N16T, 55)), drive=(DIST, (18, 62, 62)), delay=(DIGI, (225, 30, 24))),
        s('Glass Stairs', 94, fx=(PARP, (MAJ7, N16, 58)), delay=(PING, (300, 38, 32)), reverb=(SHIM, (55, 35, 34))),
        s('Moon Lullaby', 100, fx=(PARP, (SUS, N8, 58)), mod=(CHORUS, (15, 40, 35)), delay=(ANALOG, (600, 40, 32)), reverb=(HALL, (80, 45, 40))),
        s('Haunted Clock', 97, fx=(PARP, (DIM, N8T, 56)), mod=(RING, (28, 25, 45)), delay=(ANALOG, (400, 45, 34)), reverb=(PLATE, (70, 35, 34))),
        s('Bollard Bass', 95, fx=(SBASS, (38, 68, 58)), drive=(OD, (30, 55, 52))),
        s('Acid Basement', 99, fx=(SBASS, (28, 92, 58)), drive=(DIST, (24, 58, 57)), delay=(DIGI, (225, 26, 18))),
        s('Rubber Duck', 100, fx=(SBASS, (55, 40, 71)), mod=(PHASER, (30, 60, 45))),
        s('Solar Lead', 100, fx=(LEAD, (72, 35, 56)), delay=(ANALOG, (380, 34, 28)), reverb=(PLATE, (50, 55, 24))),
        s('Portal Glide', 100, fx=(LEAD, (55, 78, 66)), mod=(PHASER, (12, 70, 50)), delay=(PING, (520, 45, 34)), reverb=(HALL, (70, 45, 32))),
        s('Vapor Brass', 100, fx=(LEAD, (42, 12, 67)), mod=(CHORUS, (28, 55, 50)), reverb=(PLATE, (55, 48, 30))),
        s('Laser Choir', 100, fx=(LEAD, (62, 55, 56)), mod=(CHORUS, (35, 60, 50)), reverb=(SHIM, (75, 60, 48))),
        s('Club Shutters', 100, fx=(LEAD, (80, 8, 64)), mod=(SLICER, (N16, GALLOP, 100)), delay=(DIGI, (450, 35, 28)), reverb=(ROOM, (40, 60, 20))),
        s('Glacier', 81, fx=(SWELL, (72, 55, 60)), delay=(PING, (700, 55, 40)), reverb=(SHIM, (90, 70, 60))),
        s('Bowed Metal', 80, fx=(SWELL, (45, 65, 60)), drive=(OD, (45, 48, 52)), reverb=(HALL, (75, 45, 38))),
        s('Ghost Organ', 99, fx=(OCT, (70, 55, 46)), mod=(ROTARY, (72, 70, 100)), reverb=(HALL, (60, 45, 28))),
        s('Church Of Fuzz', 99, fx=(OCT, (85, 20, 46)), drive=(FUZZ, (60, 45, 59)), mod=(ROTARY, (12, 60, 80)), reverb=(HALL, (78, 40, 34))),
        s('Doom Elevator', 99, fx=(OCT, (100, 0, 46)), drive=(FUZZ, (85, 35, 76)), mod=(PHASER, (6, 80, 45)), reverb=(PLATE, (55, 35, 22))),
        s('Rotor Sunday', 100, mod=(ROTARY, (25, 65, 100)), reverb=(PLATE, (40, 55, 22))),
        s('Rewind', 92, delay=(REV, (600, 25, 60)), reverb=(PLATE, (50, 50, 24))),
        s('Tape Thief', 100, fx=(CRUSH, (35, 30, 50)), mod=(CHORUS, (40, 70, 60)), delay=(REV, (420, 45, 50)), reverb=(ROOM, (40, 45, 20))),
        s('Upside Down', 69, fx=(SWELL, (35, 60, 60)), delay=(REV, (900, 50, 70)), reverb=(SHIM, (80, 45, 45))),
        s('Tremor Gate', 99, drive=(DIST, (45, 52, 61)), mod=(SLICER, (N16, TRES, 100)), reverb=(ROOM, (30, 50, 14))),
        s('Tennis Match', 100, mod=(SLICER, (N8, LR, 100)), delay=(PING, (300, 45, 35)), reverb=(PLATE, (45, 55, 24))),
        s('Samba Robot', 100, fx=(WAH, (60, 65, 52)), mod=(SLICER, (N16, SAMBA, 90)), delay=(DIGI, (225, 25, 20))),
        s('Broken Radio', 100, fx=(CRUSH, (78, 55, 57)), mod=(RING, (42, 40, 45)), reverb=(ROOM, (20, 40, 14))),
        s('Game Over', 99, fx=(CRUSH, (62, 82, 57)), mod=(TREM, (70, 60, 100)), delay=(DIGI, (180, 40, 28))),
        s('Robot Tea Time', 100, mod=(RING, (8, 100, 85)), delay=(ANALOG, (140, 30, 28)), reverb=(ROOM, (35, 50, 18))),
        s('Bell Tower', 95, fx=(COMP, (60, 70, 52)), mod=(RING, (72, 85, 55)), delay=(PING, (650, 45, 34)), reverb=(HALL, (85, 55, 46))),
        s('Star Nursery', 87, fx=(COMP, (55, 40, 50)), mod=(CHORUS, (12, 45, 35)), delay=(PING, (560, 48, 34)), reverb=(SHIM, (85, 80, 55))),
        s('Underwater Cab', 99, fx=(WAH, (22, 20, 58)), mod=(ROTARY, (45, 85, 100)), delay=(ANALOG, (260, 50, 38)), reverb=(HALL, (60, 25, 34))),
        s('Rocket Whammy', 100, fx=(WHAMMY, (100, 60, 67)), mod=(FLANGER, (18, 70, 45)), delay=(PING, (420, 45, 34)), reverb=(SHIM, (65, 40, 34))),
    ]


def quiet(p):
    """Gate for the real pedal: its input idles at -40 .. -37 dBFS (measured), behind the hiss filter at -57 .. -51, so every gate opens at -47 dBFS (55) and closes 3 dB lower. Needs DSP firmware 0.7: the filter runs with the gate. Presets without a gate of their own get a slow, shallow one."""
    p['gate'] = [55, *(p['gate'][1:] if p['nsOn'] else (80, 35))]; p['nsOn'] = True
    return p


if __name__ == '__main__':
    amp, fx = (REAL, effects_only(C_FLAT)) if '--real' in sys.argv else (AMP, effects_only(FLAT)); amp, fx = ([quiet(p) for p in l] if '--real' in sys.argv else l for l in (amp, fx)); syn = [quiet(p) for p in synth_bank(C_FLAT if '--real' in sys.argv else FLAT)]; os.makedirs(sys.argv[1], exist_ok=True)
    for f, p in (('presets-all.json', amp + fx[:12]), ('presets-effects-only.json', fx), ('presets-synth-bank.json', syn)):
        json.dump(dict(format='OpenGE150-presets', version=2, presets=p), open(os.path.join(sys.argv[1], f), 'w'), indent=1); print(f, len(p))
