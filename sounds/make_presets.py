"""Writes the preset files for the editor (Presets > import). MIT. Usage: make_presets.py <output folder> [--real]
--real: for the captured amps and measured cabs in sounds/real, otherwise for our own designs in sounds/. Models and cabs are referred to by position, so load them in the order given in sounds/README.md."""
import json, os, sys
CLEAN, HONEY, ROYAL, VIOLET, IRON, BASS = range(6)
OPEN, CHIME, VINT, MODERN, BASS410, FLAT = range(6)
TWIN, MAGNA, AC15, SHIRLEY, JCM, SPLAWN, E5152, P6505, DUG = range(9)                                          # sounds/real/amps
C_COMBO, C_OPEN, C_1960, C_JCM, C_MESA, C_EX, C_BASS, C_TWIN, C_MF, C_CUSTOM, C_TRACE, C_FLAT = range(12)                                        # sounds/real/cabs
DEF = dict(fx=(0, (50, 50, 50)), drive=(0, (40, 50, 50)), mod=(0, (30, 50, 50)), delay=(0, (400, 30, 30)), reverb=(0, (40, 50, 25)))
COMP, BOOST, WAH, FOOT, WHAMMY, LEAD, SBASS, ARP, PARP, OCT, SWELL, CRUSH, HARM, PAD, SYNC, DUO, ORGAN, TALK = range(18); OD, DIST, FUZZ, OCTFUZZ, METAL = range(5)
CHORUS, FLANGER, PHASER, TREM, ROTARY, RING, SLICER, VIBRATO, PAN, DETUNE, STEP = range(11)
DIGI, ANALOG, PING, REV, TAPE, DUAL = range(6); ROOM, HALL, PLATE, SHIM, ABYSS, GATED = range(6)
# named values: arpeggio pattern, note length, slicer pattern
OCTS, FIFTHS, MAJ, MIN, ROLL, SUS, MAJ7, MIN7, DIM, PENTA, ARCADE = range(0, 101, 10); N2, N4D, N4, N8D, N4T, N8, N16D, N8T, N16, N16T, N32 = range(0, 101, 10)
PULSE, OFFBEAT, GALLOP, TRES, SAMBA, BOSSA, LR, LLRR, WEAVE, ANSWER, CHAOS = range(0, 101, 10)
# harmony: interval in steps of the scale, vowel pairs of the talk box, and the 24 keys
OCT_, SIXTH_, FIFTH_, FOURTH_, THIRD_, THIRD, FOURTH, FIFTH, SIXTH, OCTAVE, TRIAD = range(0, 101, 10); OA, UA, AE, AI, EI, OE, UI, IA, AO, AU, IU = range(0, 101, 10)
KEYS = 'C Cm C# C#m D Dm Eb Ebm E Em F Fm F# F#m G Gm Ab G#m A Am Bb Bbm B Bm'.split()
def key(k): return (KEYS.index(k) * 100 + 11) // 23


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


# Harmonies, octaves and synths for DSP firmware v0.15. LEVELS: master that makes them equally loud (render.py --bank --set).
# Harmonies need the key that is played: change "Key" in the effect to yours. Gates are low: since v0.14 the input is quiet, and the hiss filter does not need the gate.
LEVELS = {'Twin Horizons': 60, 'Sixth Sense': 67, 'Fifth Column': 73, 'Velvet Choir': 84, 'Campfire Duo': 69, 'Glass Mandolin': 75, 'Basement Giant': 65, 'Iron Octaves': 67, 'Octane Fuzz': 63, 'Metal Shop': 84, 'Mirror Lake': 94, 'Tape Garden': 62, 'Drift Blues': 54, 'Under The Ice': 58, 'Eighties Tower': 68, 'Gated Thunder': 62, 'Panorama Surf': 85, 'Talking Plexi': 69, 'Step Ladder': 51, 'Chapel Organ': 99, 'Pad Under Glass': 98, 'Sync Or Swim': 60, 'Duo Brass': 80, 'Whale Bass': 67, 'Thirds In Em': 100, 'Sixths In Am': 99, 'Triads In G': 99, 'Octave Shadow': 100, 'Sub Marine': 90, 'Octave Ladder': 93, 'Fuzz Pyramid': 99, 'Velvet Sky': 98, 'Cathedral Pad': 98, 'Slow Sunrise': 98, 'Pad Sequencer': 87, 'Razor Sync': 100, 'Turbo Lead': 99, 'Duet In Am': 95, 'Fifth Engine': 98, 'Brass Section': 94, 'Bass Brothers': 94, 'Sunday Organ': 99, 'Midnight Organ': 99, 'Rock Organ': 98, 'Talk To Me': 99, 'Robot Vowels': 99, 'Yoi Yoi': 99, 'Step Machine': 88, 'Acid Steps': 100, 'Chiptune Steps': 91, 'Deep Trench': 65, 'Gate Crash': 100, 'Tape Drift': 93, 'Wide Load': 100, 'Seasick Sailor': 97, 'Orbit': 100, 'Fuzz Monarch': 100, 'Lava Bass': 100, 'Wasp Nest': 100, 'Molten Duo': 100, 'Octo Beast': 100, 'Fuzz Organ': 100, 'Velcro Ramp': 100, 'Fuzz Aurora': 100, 'Chrome Razor': 100, 'Diesel Sub': 100, 'Hammer Sync': 100, 'Angry Vowels': 100, 'Twin Turbines': 100, 'Grinder Steps': 100, 'Overheated Pad': 94, 'Broken Modem': 100, 'Night Drive': 99, 'Morning Steps': 87, 'Crystal Cave': 96, 'Level Select': 100, 'Slow Orbit': 97, 'Triplet Falls': 89, 'Jazz Robot': 99, 'Octave Pulse': 99, 'Fuzz Runner': 100, 'Boss Battle': 100, 'Burnt Circuit': 100, 'Rust Staircase': 100, 'Chainsaw Waltz': 100, 'Acid Ladder': 95, 'Magma Chords': 100, 'Glitch Parade': 100, 'Plexi Moog': 70, 'Stoner Synth': 72, 'Recto Sync': 64, 'Arp In The Amp': 74, 'Arena Arpeggio': 59, 'Harmony Fuzz': 85, 'Organ Stack': 67, 'Duo Overdrive': 91, 'City Intro': 92, 'City Verse': 96, 'City Chorus': 70, 'City Bridge': 84, 'City Solo': 66, 'City Outro': 100}


def harmony_amps():
    """with amp and cab"""
    def a(name, model, cab, tone, **k): return preset(name, model, cab, (*tone, LEVELS.get(name, 60)), **(dict(gate=(25, 70, 40)) | k))
    hot = (38, 32, 62)
    return [
        a('Twin Horizons', SPLAWN, C_JCM, (46, 50, 53, 58, 54), gate=hot, fx=(HARM, (THIRD, key('Em'), 50)), delay=(ANALOG, (420, 30, 22)), reverb=(PLATE, (48, 48, 22))),
        a('Sixth Sense', JCM, C_1960, (44, 50, 53, 52, 50), gate=hot, fx=(HARM, (SIXTH, key('Am'), 48)), delay=(TAPE, (380, 30, 24)), reverb=(PLATE, (45, 48, 20))),
        a('Fifth Column', E5152, C_MESA, (44, 52, 52, 50, 50), gate=(44, 18, 75), fx=(HARM, (FIFTH_, key('Em'), 55)), reverb=(ROOM, (25, 45, 10))),
        a('Velvet Choir', TWIN, C_COMBO, (46, 56, 55, 34, 42), fx=(HARM, (TRIAD, key('G'), 44)), mod=(DETUNE, (30, 40, 45)), delay=(DUAL, (480, 30, 22)), reverb=(HALL, (72, 48, 36))),
        a('Campfire Duo', MAGNA, C_OPEN, (42, 50, 52, 46, 46), fx=(HARM, (THIRD_, key('C'), 42)), reverb=(ROOM, (42, 50, 22))),
        a('Glass Mandolin', AC15, C_COMBO, (44, 44, 50, 52, 54), fx=(HARM, (OCTAVE, key('G'), 50)), mod=(DETUNE, (45, 20, 50)), reverb=(PLATE, (45, 62, 26))),
        a('Basement Giant', SHIRLEY, C_MF, (48, 50, 50, 50, 48), gate=hot, fx=(OCT, (85, 0, 50)), drive=(FUZZ, (55, 42, 46)), reverb=(ROOM, (28, 42, 12))),
        a('Iron Octaves', P6505, C_EX, (44, 46, 52, 52, 50), gate=(46, 16, 78), fx=(OCT, (60, 0, 52))),
        a('Octane Fuzz', SHIRLEY, C_1960, (42, 52, 50, 48, 46), gate=hot, drive=(OCTFUZZ, (62, 46, 48)), delay=(TAPE, (330, 25, 20)), reverb=(ROOM, (34, 45, 16))),
        a('Metal Shop', TWIN, C_MESA, (40, 54, 52, 44, 46), gate=(44, 18, 78), drive=(METAL, (62, 50, 60)), reverb=(ROOM, (22, 45, 10))),
        a('Mirror Lake', TWIN, C_COMBO, (46, 56, 55, 32, 42), cab_r=C_OPEN, fx=(COMP, (45, 35, 50)), mod=(DETUNE, (35, 45, 50)), delay=(DUAL, (560, 42, 32)), reverb=(HALL, (78, 50, 38))),
        a('Tape Garden', MAGNA, C_COMBO, (48, 50, 52, 50, 48), mod=(VIBRATO, (22, 22, 100)), delay=(TAPE, (440, 48, 34)), reverb=(PLATE, (48, 46, 22))),
        a('Drift Blues', MAGNA, C_OPEN, (54, 50, 53, 56, 52), drive=(OD, (26, 52, 54)), mod=(VIBRATO, (42, 30, 100)), delay=(TAPE, (360, 26, 20)), reverb=(PLATE, (42, 48, 20))),
        a('Under The Ice', AC15, C_OPEN, (44, 52, 52, 42, 44), fx=(COMP, (50, 30, 50)), delay=(TAPE, (620, 45, 30)), reverb=(ABYSS, (78, 70, 46))),
        a('Eighties Tower', SPLAWN, C_JCM, (44, 50, 50, 58, 56), cab_r=C_1960, gate=hot, mod=(DETUNE, (40, 50, 48)), delay=(DUAL, (400, 30, 24)), reverb=(PLATE, (55, 52, 24))),
        a('Gated Thunder', JCM, C_MF, (48, 52, 50, 50, 50), gate=hot, reverb=(GATED, (55, 52, 42))),
        a('Panorama Surf', TWIN, C_TWIN, (50, 58, 57, 30, 40), cab_r=C_COMBO, mod=(PAN, (36, 70, 100)), reverb=(PLATE, (62, 68, 38))),
        a('Talking Plexi', JCM, C_1960, (46, 48, 54, 50, 50), gate=hot, fx=(TALK, (OA, 55, 52)), delay=(DIGI, (360, 22, 16)), reverb=(PLATE, (40, 48, 16))),
        a('Step Ladder', SHIRLEY, C_JCM, (48, 48, 50, 50, 50), gate=hot, mod=(STEP, (N16, 55, 85)), delay=(DIGI, (450, 28, 20)), reverb=(ROOM, (30, 48, 14))),
        a('Chapel Organ', TWIN, C_TWIN, (44, 54, 55, 36, 42), fx=(ORGAN, (62, 30, 66)), mod=(ROTARY, (26, 65, 100)), reverb=(HALL, (62, 45, 28))),
        a('Pad Under Glass', TWIN, C_COMBO, (42, 54, 54, 36, 42), cab_r=C_OPEN, fx=(PAD, (55, 45, 78)), mod=(CHORUS, (18, 40, 40)), reverb=(HALL, (80, 46, 38))),
        a('Sync Or Swim', AC15, C_COMBO, (46, 50, 52, 46, 46), fx=(SYNC, (45, 60, 52)), delay=(DUAL, (420, 34, 26)), reverb=(PLATE, (46, 50, 20))),
        a('Duo Brass', MAGNA, C_OPEN, (46, 50, 52, 50, 48), fx=(DUO, (THIRD, key('Am'), 52)), mod=(CHORUS, (24, 42, 40)), reverb=(PLATE, (52, 48, 26))),
        a('Whale Bass', DUG, C_BASS, (48, 52, 50, 50, 48), gate=(30, 40, 50), fx=(OCT, (55, 0, 54)), mod=(DETUNE, (25, 25, 35))),
    ]


def harmony_effects(flat):
    """no amp, no cab: for a real amp, headphones or a recorder"""
    def s(name, **fx): return preset(name, cab=flat, gate=(25, 70, 40), **fx) | dict(amp=[50] * 5 + [LEVELS.get(name, 100)])
    return [
        s('Thirds In Em', fx=(HARM, (THIRD, key('Em'), 50))),
        s('Sixths In Am', fx=(HARM, (SIXTH, key('Am'), 50)), reverb=(ROOM, (34, 52, 18))),
        s('Triads In G', fx=(HARM, (TRIAD, key('G'), 50)), reverb=(PLATE, (45, 52, 22))),
        s('Octave Shadow', fx=(HARM, (OCT_, key('Em'), 65)), delay=(TAPE, (360, 28, 22))),
        s('Sub Marine', fx=(OCT, (95, 0, 50)), reverb=(ABYSS, (55, 55, 26))),
        s('Octave Ladder', fx=(OCT, (65, 70, 50)), reverb=(ROOM, (30, 52, 14))),
        s('Fuzz Pyramid', fx=(OCT, (70, 0, 50)), drive=(OCTFUZZ, (70, 45, 72)), reverb=(ROOM, (30, 45, 14))),
        s('Velvet Sky', fx=(PAD, (48, 55, 80)), mod=(CHORUS, (14, 42, 42)), reverb=(HALL, (82, 48, 42))),
        s('Cathedral Pad', fx=(PAD, (62, 70, 60)), delay=(DUAL, (700, 42, 28)), reverb=(ABYSS, (88, 65, 52))),
        s('Slow Sunrise', fx=(PAD, (78, 90, 77)), mod=(PHASER, (8, 55, 45)), reverb=(SHIM, (85, 60, 48))),
        s('Pad Sequencer', fx=(PAD, (85, 20, 60)), mod=(STEP, (N16, 50, 100)), delay=(DUAL, (450, 40, 30)), reverb=(PLATE, (55, 52, 26))),
        s('Razor Sync', fx=(SYNC, (55, 75, 54)), delay=(DIGI, (380, 28, 22)), reverb=(PLATE, (42, 55, 18))),
        s('Turbo Lead', fx=(SYNC, (30, 40, 54)), drive=(OD, (35, 55, 63)), mod=(DETUNE, (45, 30, 48)), delay=(DUAL, (420, 38, 28)), reverb=(HALL, (55, 50, 22))),
        s('Duet In Am', fx=(DUO, (THIRD, key('Am'), 66)), delay=(TAPE, (400, 32, 24)), reverb=(PLATE, (48, 50, 22))),
        s('Fifth Engine', fx=(DUO, (FIFTH, key('Em'), 54)), drive=(DIST, (20, 55, 77)), mod=(FLANGER, (10, 55, 40)), reverb=(ROOM, (32, 48, 16))),
        s('Brass Section', fx=(DUO, (TRIAD, key('C'), 75)), mod=(CHORUS, (26, 40, 38)), reverb=(PLATE, (50, 46, 26))),
        s('Bass Brothers', fx=(DUO, (OCT_, key('Em'), 56)), mod=(STEP, (N8, 60, 60))),
        s('Sunday Organ', fx=(ORGAN, (70, 15, 70)), mod=(ROTARY, (24, 65, 100)), reverb=(HALL, (60, 46, 28))),
        s('Midnight Organ', fx=(ORGAN, (25, 75, 72)), mod=(VIBRATO, (55, 20, 100)), reverb=(ROOM, (42, 42, 22))),
        s('Rock Organ', fx=(ORGAN, (90, 45, 52)), drive=(OD, (55, 50, 58)), mod=(ROTARY, (76, 75, 100)), reverb=(PLATE, (42, 50, 18))),
        s('Talk To Me', fx=(TALK, (UA, 58, 67)), delay=(DIGI, (320, 20, 14))),
        s('Robot Vowels', fx=(TALK, (AI, 62, 54)), drive=(DIST, (30, 52, 72)), mod=(SLICER, (N8, GALLOP, 85)), reverb=(ROOM, (30, 50, 14))),
        s('Yoi Yoi', fx=(TALK, (OE, 70, 70)), mod=(FLANGER, (22, 45, 35)), delay=(DUAL, (300, 30, 22))),
        s('Step Machine', drive=(DIST, (35, 55, 50)), mod=(STEP, (N16, 70, 100)), delay=(DIGI, (300, 30, 22))),
        s('Acid Steps', fx=(SBASS, (70, 60, 58)), mod=(STEP, (N16, 80, 90)), delay=(DUAL, (450, 30, 22)), reverb=(ROOM, (28, 50, 12))),
        s('Chiptune Steps', fx=(CRUSH, (40, 65, 52)), mod=(STEP, (N16T, 45, 80)), delay=(DIGI, (225, 30, 22))),
        s('Deep Trench', fx=(SWELL, (30, 60, 60)), delay=(TAPE, (760, 50, 36)), reverb=(ABYSS, (95, 90, 62))),
        s('Gate Crash', drive=(METAL, (55, 50, 66)), reverb=(GATED, (45, 55, 50))),
        s('Tape Drift', mod=(VIBRATO, (18, 45, 100)), delay=(TAPE, (520, 55, 38)), reverb=(PLATE, (55, 42, 24))),
        s('Wide Load', fx=(BOOST, (0, 50, 61)), mod=(DETUNE, (45, 45, 52)), delay=(DUAL, (360, 20, 22)), reverb=(PLATE, (38, 55, 16))),
        s('Seasick Sailor', mod=(VIBRATO, (35, 85, 100)), reverb=(HALL, (55, 48, 26))),
        s('Orbit', fx=(COMP, (45, 40, 50)), mod=(PAN, (22, 95, 100)), delay=(DUAL, (620, 48, 36)), reverb=(SHIM, (70, 45, 36))),
    ]


# Presets in groups (folders on the pedal since UI firmware v0.31). The editor puts a whole group on the pedal with one button.
# In the order that the drive comes after the synth: a fuzz behind a synth makes it growl, a fuzz on two notes at a time would only make noise.
def grouped(flat):
    hot = (36, 34, 60)
    def s(name, **fx): return preset(name, cab=flat, gate=hot if 'drive' in fx else (25, 70, 40), **fx) | dict(amp=[50] * 5 + [LEVELS.get(name, 100)])
    def a(name, model, cab, tone, **k): return preset(name, model, cab, (*tone, LEVELS.get(name, 60)), **(dict(gate=hot) | k))
    return {
        'Fuzz Synths': [
            s('Fuzz Monarch', fx=(LEAD, (62, 24, 56)), drive=(FUZZ, (62, 46, 64)), delay=(TAPE, (380, 30, 22)), reverb=(PLATE, (42, 48, 16))),
            s('Lava Bass', fx=(SBASS, (34, 74, 56)), drive=(FUZZ, (74, 40, 79)), reverb=(ROOM, (24, 42, 10))),
            s('Wasp Nest', fx=(SYNC, (66, 82, 52)), drive=(FUZZ, (55, 62, 76)), mod=(FLANGER, (12, 50, 34)), delay=(DIGI, (300, 24, 16))),
            s('Molten Duo', fx=(DUO, (FIFTH, key('Em'), 54)), drive=(FUZZ, (48, 44, 77)), mod=(DETUNE, (34, 30, 40)), reverb=(PLATE, (40, 44, 16))),
            s('Octo Beast', fx=(SBASS, (52, 55, 56)), drive=(OCTFUZZ, (60, 48, 77)), reverb=(ROOM, (30, 44, 12))),
            s('Fuzz Organ', fx=(ORGAN, (82, 20, 54)), drive=(FUZZ, (44, 46, 70)), mod=(ROTARY, (70, 70, 100)), reverb=(HALL, (48, 46, 18))),
            s('Velcro Ramp', fx=(CRUSH, (34, 30, 52)), drive=(FUZZ, (88, 56, 56)), mod=(STEP, (N8, 62, 70)), delay=(DIGI, (450, 26, 18))),
            s('Fuzz Aurora', fx=(PAD, (66, 42, 66)), drive=(FUZZ, (36, 42, 61)), mod=(PHASER, (9, 60, 46)), delay=(DUAL, (560, 40, 26)), reverb=(HALL, (78, 46, 34))),
        ],
        'Distorted Synth': [
            s('Chrome Razor', fx=(LEAD, (78, 18, 56)), drive=(DIST, (46, 58, 58)), delay=(DUAL, (420, 32, 24)), reverb=(PLATE, (44, 52, 18))),
            s('Diesel Sub', fx=(SBASS, (44, 62, 56)), drive=(DIST, (58, 46, 83)), mod=(CHORUS, (16, 24, 24))),
            s('Hammer Sync', fx=(SYNC, (48, 68, 52)), drive=(METAL, (40, 50, 64)), reverb=(GATED, (40, 52, 26))),
            s('Angry Vowels', fx=(TALK, (AE, 64, 54)), drive=(DIST, (52, 52, 61)), delay=(TAPE, (340, 26, 18))),
            s('Twin Turbines', fx=(DUO, (THIRD, key('Am'), 54)), drive=(DIST, (40, 54, 68)), mod=(DETUNE, (40, 26, 44)), delay=(ANALOG, (400, 30, 22)), reverb=(PLATE, (46, 48, 18))),
            s('Grinder Steps', fx=(SBASS, (64, 66, 56)), drive=(METAL, (46, 46, 70)), mod=(STEP, (N16, 66, 88)), reverb=(ROOM, (24, 46, 10))),
            s('Overheated Pad', fx=(PAD, (74, 30, 64)), drive=(OD, (70, 52, 52)), mod=(CHORUS, (20, 44, 40)), reverb=(HALL, (70, 46, 30))),
            s('Broken Modem', fx=(CRUSH, (70, 72, 54)), drive=(DIST, (64, 48, 61)), mod=(RING, (34, 36, 38)), delay=(DIGI, (225, 34, 22))),
        ],
        'Arpeggios': [
            s('Night Drive', fx=(ARP, (MIN, N16, 73)), mod=(CHORUS, (24, 40, 38)), delay=(PING, (450, 40, 30)), reverb=(PLATE, (46, 54, 22))),
            s('Morning Steps', fx=(PARP, (MAJ, N8, 56)), delay=(DUAL, (450, 36, 28)), reverb=(HALL, (64, 52, 30))),
            s('Crystal Cave', fx=(PARP, (PENTA, N16, 56)), mod=(DETUNE, (36, 24, 44)), delay=(PING, (600, 46, 34)), reverb=(SHIM, (70, 46, 38))),
            s('Level Select', fx=(ARP, (ARCADE, N16, 58)), mod=(VIBRATO, (40, 14, 100)), delay=(DIGI, (225, 28, 20))),
            s('Slow Orbit', fx=(ARP, (SUS, N8D, 62)), mod=(PAN, (14, 80, 100)), delay=(TAPE, (700, 46, 32)), reverb=(ABYSS, (74, 56, 38))),
            s('Triplet Falls', fx=(PARP, (ROLL, N8T, 56)), delay=(ANALOG, (400, 38, 28)), reverb=(PLATE, (58, 50, 28))),
            s('Jazz Robot', fx=(ARP, (MAJ7, N8T, 74)), mod=(PHASER, (18, 50, 42)), delay=(DUAL, (400, 30, 22)), reverb=(ROOM, (40, 52, 18))),
            s('Octave Pulse', fx=(ARP, (OCTS, N16, 73)), mod=(FLANGER, (10, 50, 36)), delay=(DIGI, (338, 34, 24)), reverb=(ROOM, (32, 52, 14))),
        ],
        'Fuzz Arps': [
            s('Fuzz Runner', fx=(ARP, (MIN, N16, 56)), drive=(FUZZ, (58, 48, 65)), delay=(DIGI, (225, 26, 18))),
            s('Boss Battle', fx=(ARP, (DIM, N16T, 56)), drive=(DIST, (60, 54, 66)), mod=(FLANGER, (16, 56, 36)), reverb=(GATED, (36, 52, 22))),
            s('Burnt Circuit', fx=(ARP, (FIFTHS, N16, 56)), drive=(OCTFUZZ, (56, 50, 69)), delay=(TAPE, (450, 32, 22)), reverb=(ROOM, (28, 48, 12))),
            s('Rust Staircase', fx=(PARP, (MIN7, N8, 54)), drive=(FUZZ, (46, 44, 64)), delay=(TAPE, (600, 38, 26)), reverb=(PLATE, (50, 44, 22))),
            s('Chainsaw Waltz', fx=(ARP, (ROLL, N8T, 56)), drive=(METAL, (44, 48, 65)), delay=(PING, (400, 30, 20)), reverb=(PLATE, (40, 48, 14))),
            s('Acid Ladder', fx=(ARP, (PENTA, N16, 58)), drive=(DIST, (44, 58, 52)), mod=(STEP, (N16D, 72, 72)), delay=(DUAL, (338, 32, 22))),
            s('Magma Chords', fx=(ARP, (SUS, N8, 58)), drive=(FUZZ, (70, 40, 67)), mod=(CHORUS, (18, 40, 36)), reverb=(HALL, (62, 42, 26))),
            s('Glitch Parade', fx=(ARP, (ARCADE, N32, 56)), drive=(DIST, (36, 56, 71)), mod=(SLICER, (N8, TRES, 86)), delay=(PING, (300, 34, 24))),
        ],
        'Synth + Amp': [
            a('Plexi Moog', JCM, C_1960, (40, 50, 52, 50, 48), fx=(LEAD, (52, 30, 54)), delay=(ANALOG, (380, 28, 20)), reverb=(PLATE, (42, 48, 16))),
            a('Stoner Synth', SHIRLEY, C_MF, (44, 52, 50, 48, 46), fx=(SBASS, (40, 50, 54)), drive=(FUZZ, (52, 42, 46)), reverb=(ROOM, (28, 42, 10))),
            a('Recto Sync', E5152, C_MESA, (36, 50, 50, 50, 48), gate=(44, 20, 74), fx=(SYNC, (50, 62, 50)), reverb=(ROOM, (24, 46, 10))),
            a('Arp In The Amp', AC15, C_OPEN, (44, 48, 52, 48, 48), fx=(ARP, (MIN7, N16, 56)), delay=(DUAL, (450, 32, 24)), reverb=(PLATE, (46, 52, 20))),
            a('Arena Arpeggio', SPLAWN, C_JCM, (36, 50, 52, 54, 50), fx=(PARP, (MAJ, N16, 50)), delay=(PING, (450, 34, 22)), reverb=(HALL, (52, 48, 20))),
            a('Harmony Fuzz', MAGNA, C_OPEN, (46, 50, 54, 50, 48), fx=(HARM, (THIRD, key('Em'), 48)), drive=(FUZZ, (46, 46, 48)), delay=(TAPE, (400, 28, 20)), reverb=(PLATE, (44, 46, 18))),
            a('Organ Stack', JCM, C_JCM, (40, 50, 52, 48, 46), fx=(ORGAN, (74, 30, 58)), mod=(ROTARY, (68, 68, 100)), reverb=(PLATE, (44, 46, 18))),
            a('Duo Overdrive', TWIN, C_TWIN, (48, 52, 54, 40, 44), fx=(DUO, (SIXTH, key('Am'), 52)), drive=(OD, (52, 52, 52)), delay=(ANALOG, (420, 30, 22)), reverb=(PLATE, (48, 48, 22))),
        ],
        # one song in six presets, all in E minor: rename the group and the parts for your own
        'Song Neon City': [
            s('City Intro', fx=(PARP, (MIN, N8, 56)), mod=(CHORUS, (16, 40, 36)), delay=(DUAL, (600, 42, 32)), reverb=(HALL, (76, 48, 38))),
            a('City Verse', TWIN, C_COMBO, (46, 54, 54, 38, 44), gate=(25, 70, 40), fx=(COMP, (48, 42, 50)), mod=(DETUNE, (30, 30, 42)), delay=(PING, (450, 34, 24)), reverb=(PLATE, (50, 52, 24))),
            a('City Chorus', SPLAWN, C_JCM, (46, 50, 52, 54, 50), fx=(OCT, (40, 0, 50)), mod=(DETUNE, (36, 30, 40)), reverb=(PLATE, (42, 48, 16))),
            s('City Bridge', fx=(PAD, (56, 60, 74)), mod=(STEP, (N8, 44, 56)), delay=(DUAL, (600, 40, 28)), reverb=(ABYSS, (78, 58, 40))),
            a('City Solo', JCM, C_1960, (48, 50, 55, 52, 50), fx=(HARM, (THIRD, key('Em'), 48)), delay=(TAPE, (450, 34, 26)), reverb=(PLATE, (52, 50, 24))),
            s('City Outro', fx=(ARP, (MIN7, N16, 58)), drive=(FUZZ, (40, 44, 50)), delay=(TAPE, (600, 50, 34)), reverb=(HALL, (82, 44, 38))),
        ],
    }


def quiet(p):
    """Gate for the real pedal: its input idles at -40 .. -37 dBFS (measured), behind the hiss filter at -57 .. -51, so every gate opens at -47 dBFS (55) and closes 3 dB lower. Needs DSP firmware 0.7: the filter runs with the gate. Presets without a gate of their own get a slow, shallow one."""
    p['gate'] = [55, *(p['gate'][1:] if p['nsOn'] else (80, 35))]; p['nsOn'] = True
    return p


if __name__ == '__main__':
    amp, fx = (REAL, effects_only(C_FLAT)) if '--real' in sys.argv else (AMP, effects_only(FLAT)); amp, fx = ([quiet(p) for p in l] if '--real' in sys.argv else l for l in (amp, fx)); syn = [quiet(p) for p in synth_bank(C_FLAT if '--real' in sys.argv else FLAT)]; os.makedirs(sys.argv[1], exist_ok=True)
    new = [('presets-harmony-amps.json', harmony_amps()), ('presets-harmony-synths.json', harmony_effects(C_FLAT)), ('presets-groups.json', [dict(name=p['name'], group=g) | p for g, l in grouped(C_FLAT).items() for p in l])] if '--real' in sys.argv else []
    for f, p in (('presets-all.json', amp + fx[:12]), ('presets-effects-only.json', fx), ('presets-synth-bank.json', syn), *new):
        json.dump(dict(format='OpenGE150-presets', version=2, presets=p), open(os.path.join(sys.argv[1], f), 'w'), indent=1); print(f, len(p))
