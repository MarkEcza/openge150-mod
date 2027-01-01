// Effect blocks of a preset: names, ranges, defaults and the 30-byte record of docs/EFFECTS_LOOPER.md. No access to the device here.
// A record in the editor is a list of five { on, type, p: [p0, p1, p2] } in the order of FX_BLOCKS.
const three = (names, p, need) => names.map((name) => (need ? { name, p, need } : { name, p }));
// Values with names, spread evenly over 0 .. 100 (eleven: 0, 10 .. 100): the same in the DSP (firmware/src/effects.c) and on the display (firmware_gd32/src/ui.h).
export const ARP = ['Octaves', 'Fifths', 'Major', 'Minor', 'MinRoll', 'Sus4', 'Major7', 'Minor7', 'Dimin.', 'Penta', 'Arcade'];
export const SPEED = ['1/2', '1/4.', '1/4', '1/8.', '1/4T', '1/8', '1/16.', '1/8T', '1/16', '1/16T', '1/32'];
export const SLICE = ['Pulse', 'Offbeat', 'Gallop', '3-3-2', 'Samba', 'Bossa', 'L-R', 'LL-RR', 'Weave', 'Answer', 'Chaos'];
export const HARMONY = ['Oct -', '6th -', '5th -', '4th -', '3rd -', '3rd +', '4th +', '5th +', '6th +', 'Oct +', '3rd+5th'];
export const KEYS = ['C', 'Cm', 'C#', 'C#m', 'D', 'Dm', 'Eb', 'Ebm', 'E', 'Em', 'F', 'Fm', 'F#', 'F#m', 'G', 'Gm', 'Ab', 'G#m', 'A', 'Am', 'Bb', 'Bbm', 'B', 'Bm'];
export const VOWELS = ['O-A', 'U-A', 'A-E', 'A-I', 'E-I', 'O-E', 'U-I', 'I-A', 'A-O', 'A-U', 'I-U'];
/** Whammy: semitones with the pedal at the toe. */
export const WHAMMY = [-24, -12, -5, 5, 7, 12, 14, 16, 17, 19, 24];
const semis = WHAMMY.map((s) => `${s > 0 ? '+' : '\u2212'}${Math.abs(s)}`);
// type: name, p = names of the three values, list = names of the values themselves; need = what the pedal has to report (fxAvail): 2 = DSP firmware v0.11, 3 = v0.15
export const FX_BLOCKS = [
  { key: 'fx', name: 'FX', def: [50, 50, 50], types: [{ name: 'Compressor', p: ['Sustain', 'Attack', 'Level'] }, { name: 'Boost', p: ['Drive', 'Tone', 'Level'] }, { name: 'Auto Wah', p: ['Sensitivity', 'Resonance', 'Level'] },
    { name: 'Foot Wah', p: ['Range', 'Resonance', 'Level'], pedal: true }, { name: 'Whammy', p: ['Interval', 'Tone', 'Level'], list: [semis], pedal: true },
    { name: 'Synth Lead', p: ['Filter', 'Glide', 'Level'], need: 2 }, { name: 'Synth Bass', p: ['Filter', 'Resonance', 'Level'], need: 2 },
    { name: 'Arpeggio', p: ['Pattern', 'Speed', 'Level'], list: [ARP, SPEED], need: 2 }, { name: 'Pitch Arp', p: ['Pattern', 'Speed', 'Level'], list: [ARP, SPEED], need: 2 },
    { name: 'Octaver', p: ['Sub', 'Up', 'Level'], need: 2 }, { name: 'Swell', p: ['Attack', 'Sensitivity', 'Level'], need: 2 }, { name: 'Bit Crush', p: ['Rate', 'Bits', 'Level'], need: 2 },
    { name: 'Harmony', p: ['Interval', 'Key', 'Mix'], list: [HARMONY, KEYS], need: 3 }, { name: 'Synth Pad', p: ['Filter', 'Attack', 'Level'], need: 3 }, { name: 'Sync Lead', p: ['Tone', 'Sweep', 'Level'], need: 3 },
    { name: 'Duo Synth', p: ['Interval', 'Key', 'Level'], list: [HARMONY, KEYS], need: 3 }, { name: 'Organ', p: ['Drawbars', 'Percussion', 'Level'], need: 3 }, { name: 'Talk Box', p: ['Vowels', 'Sensitivity', 'Level'], list: [VOWELS], need: 3 }] },
  { key: 'drive', name: 'Drive', def: [40, 50, 50], types: [...three(['Overdrive', 'Distortion', 'Fuzz'], ['Gain', 'Tone', 'Level']), ...three(['Octave Fuzz', 'Metal'], ['Gain', 'Tone', 'Level'], 3)] },
  { key: 'mod', name: 'Mod', def: [30, 50, 50], types: [...three(['Chorus', 'Flanger', 'Phaser', 'Tremolo'], ['Rate', 'Depth', 'Mix']), { name: 'Rotary', p: ['Rate', 'Depth', 'Mix'], need: 2 },
    { name: 'Ring Mod', p: ['Frequency', 'Depth', 'Mix'], need: 2 }, { name: 'Slicer', p: ['Speed', 'Pattern', 'Mix'], list: [SPEED, SLICE], need: 2 },
    ...three(['Vibrato', 'Auto Pan'], ['Rate', 'Depth', 'Mix'], 3), { name: 'Detune', p: ['Detune', 'Delay', 'Mix'], need: 3 }, { name: 'Step Filter', p: ['Speed', 'Resonance', 'Mix'], list: [SPEED], need: 3 }] },
  { key: 'delay', name: 'Delay', def: [400, 30, 30], p0: [20, 1000], types: [...three(['Digital', 'Analog', 'Ping Pong'], ['Time', 'Feedback', 'Mix']), { name: 'Reverse', p: ['Time', 'Feedback', 'Mix'], need: 2 }, ...three(['Tape', 'Dual'], ['Time', 'Feedback', 'Mix'], 3)] },
  { key: 'reverb', name: 'Reverb', def: [40, 50, 25], types: [...three(['Room', 'Hall', 'Plate'], ['Decay', 'Tone', 'Mix']), { name: 'Shimmer', p: ['Decay', 'Shimmer', 'Mix'], need: 2 }, { name: 'Abyss', p: ['Decay', 'Depth', 'Mix'], need: 3 }, { name: 'Gated', p: ['Length', 'Tone', 'Mix'], need: 3 }] },
];
/** Names of the values of setting j, or undefined for a plain number. */
export const fxList = (x, b, j) => FX_BLOCKS[b].types[x?.type]?.list?.[j];
/** Does a pedal that reports avail (answer to FXGET: 1, 2 or 3) have this effect? */
export const fxHas = (b, type, avail) => (FX_BLOCKS[b].types[type]?.need ?? 1) <= avail;
/** Is there an effect in this record (switched on) that the pedal lacks? */
export const fxNew = (rec, avail) => rec.some((x, b) => x.on && !fxHas(b, x.type, avail));
/** The record for older DSP firmware: those blocks at their defaults, off. */
export const fxForOld = (rec, avail) => rec.map((x, b) => fxHas(b, x.type, avail) ? x : fxDefaults()[b]);
/** Which of n names belongs to value v, and the value in the middle of step i. */
export const fxIndex = (v, n) => Math.floor((v * (n - 1) + 50) / 100);
export const fxStep = (i, n) => Math.floor((i * 100 + Math.floor((n - 1) / 2)) / (n - 1));
/** Value j of block b as text; x is the record of that block. */
export const fxText = (x, b, j, v) => { const l = fxList(x, b, j); return l ? l[fxIndex(v, l.length)] : b === 3 && j === 0 ? `${v} ms` : String(v); };
/** The value to send: settings with names have steps. */
export const fxSnap = (x, b, j, v) => { const n = fxList(x, b, j)?.length; return n ? fxStep(fxIndex(v, n), n) : v; };
/** Name of the effect that uses the expression pedal, or ''. The pedal then does not change the volume. */
export const fxPedal = (rec) => { const t = rec?.[0].on ? FX_BLOCKS[0].types[rec[0].type] : null; return t?.pedal ? t.name : ''; };
export const FX_RECORD = 30, FX_LIVE = 0x7f;
/** Range of FXSET parameter par (0 on, 1 type, 2..4 = p0..p2) of block b. */
export const fxRange = (b, par) => par === 0 ? [0, 1] : par === 1 ? [0, FX_BLOCKS[b].types.length - 1] : (par === 2 && FX_BLOCKS[b].p0) || [0, 100];
export const fxDefaults = () => FX_BLOCKS.map((b) => ({ on: false, type: 0, p: [...b.def] }));
export const fxCopy = (r) => r.map((x) => ({ on: x.on, type: x.type, p: [...x.p] }));

const inRange = (v, [lo, hi]) => Number.isInteger(v) && v >= lo && v <= hi;
/** Why a single value must not be sent, or null. */
export function fxValueProblem(b, par, v) {
  if (!FX_BLOCKS[b] || !Number.isInteger(par) || par < 0 || par > 4) return 'Unknown effect setting';
  const r = fxRange(b, par), what = par === 0 ? 'on/off' : par === 1 ? 'type' : FX_BLOCKS[b].types[0].p[par - 2];
  return inRange(v, r) ? null : `${FX_BLOCKS[b].name} ${what} must be ${r[0]} to ${r[1]}`;
}
/** Why a record is not valid, or null. */
export function fxProblem(rec) {
  if (!Array.isArray(rec) || rec.length !== FX_BLOCKS.length) return 'The effect settings are incomplete';
  for (let b = 0; b < rec.length; b++) {
    const x = rec[b];
    if (!x || typeof x.on !== 'boolean' || !Array.isArray(x.p) || x.p.length !== 3) return `The ${FX_BLOCKS[b].name} settings are incomplete`;
    for (const [par, v] of [[1, x.type], [2, x.p[0]], [3, x.p[1]], [4, x.p[2]]]) { const bad = fxValueProblem(b, par, v); if (bad) return bad; }
  }
  return null;
}
export const fxEncode = (rec) => rec.flatMap((x) => [x.on ? 1 : 0, x.type, x.p[0] >> 7, x.p[0] & 0x7f, x.p[1], x.p[2]]);
export const fxDecode = (d) => FX_BLOCKS.map((_, b) => { const o = 6 * b; return { on: !!d[o], type: d[o + 1], p: [(d[o + 2] << 7) | d[o + 3], d[o + 4], d[o + 5]] }; });
/** Does the record differ from the defaults, so that leaving it out loses something? */
export const fxUsed = (rec) => !!rec && fxEncode(rec).join() !== fxEncode(fxDefaults()).join();

// ---- Looper ----
export const LOOP = { QUERY: 0, MAIN: 1, STOP: 2, UNDO: 3, CLEAR: 4, LEVEL: 5 };
export const LOOP_STATE = { NONE: 0, EMPTY: 1, RECORD: 2, PLAY: 3, OVERDUB: 4, STOPPED: 5 };
/** Per state: what it is, and what the main button does next. */
export const LOOP_TEXT = [
  { state: 'Not available', main: 'Record', short: 'Record' }, { state: 'Empty', main: 'Record', short: 'Record' }, { state: 'Recording', main: 'Close loop and play', short: 'Close' },
  { state: 'Playing', main: 'Overdub', short: 'Overdub' }, { state: 'Overdubbing', main: 'Finish overdub', short: 'Finish' }, { state: 'Stopped', main: 'Play', short: 'Play' },
];
