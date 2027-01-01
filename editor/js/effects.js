// Effect blocks of a preset: names, ranges, defaults and the 30-byte record of docs/EFFECTS_LOOPER.md. No access to the device here.
// A record in the editor is a list of five { on, type, p: [p0, p1, p2] } in the order of FX_BLOCKS.
const three = (names, p) => names.map((name) => ({ name, p }));
// Values with names, for 0, 10 .. 100: the same in the DSP (firmware/src/effects.c) and on the display (firmware_gd32/src/ui.h).
export const ARP = ['Octaves', 'Fifths', 'Major', 'Minor', 'MinRoll', 'Sus4', 'Major7', 'Minor7', 'Dimin.', 'Penta', 'Arcade'];
export const SPEED = ['1/2', '1/4.', '1/4', '1/8.', '1/4T', '1/8', '1/16.', '1/8T', '1/16', '1/16T', '1/32'];
export const SLICE = ['Pulse', 'Offbeat', 'Gallop', '3-3-2', 'Samba', 'Bossa', 'L-R', 'LL-RR', 'Weave', 'Answer', 'Chaos'];
/** Whammy: semitones with the pedal at the toe. */
export const WHAMMY = [-24, -12, -5, 5, 7, 12, 14, 16, 17, 19, 24];
const semis = WHAMMY.map((s) => `${s > 0 ? '+' : '\u2212'}${Math.abs(s)}`);
// type: name, p = names of the three values, list = names of the values themselves; now: needs DSP firmware v0.11
export const FX_BLOCKS = [
  { key: 'fx', name: 'FX', def: [50, 50, 50], types: [{ name: 'Compressor', p: ['Sustain', 'Attack', 'Level'] }, { name: 'Boost', p: ['Drive', 'Tone', 'Level'] }, { name: 'Auto Wah', p: ['Sensitivity', 'Resonance', 'Level'] },
    { name: 'Foot Wah', p: ['Range', 'Resonance', 'Level'], pedal: true }, { name: 'Whammy', p: ['Interval', 'Tone', 'Level'], list: [semis], pedal: true },
    { name: 'Synth Lead', p: ['Filter', 'Glide', 'Level'], v11: true }, { name: 'Synth Bass', p: ['Filter', 'Resonance', 'Level'], v11: true },
    { name: 'Arpeggio', p: ['Pattern', 'Speed', 'Level'], list: [ARP, SPEED], v11: true }, { name: 'Pitch Arp', p: ['Pattern', 'Speed', 'Level'], list: [ARP, SPEED], v11: true },
    { name: 'Octaver', p: ['Sub', 'Up', 'Level'], v11: true }, { name: 'Swell', p: ['Attack', 'Sensitivity', 'Level'], v11: true }, { name: 'Bit Crush', p: ['Rate', 'Bits', 'Level'], v11: true }] },
  { key: 'drive', name: 'Drive', def: [40, 50, 50], types: three(['Overdrive', 'Distortion', 'Fuzz'], ['Gain', 'Tone', 'Level']) },
  { key: 'mod', name: 'Mod', def: [30, 50, 50], types: [...three(['Chorus', 'Flanger', 'Phaser', 'Tremolo'], ['Rate', 'Depth', 'Mix']), { name: 'Rotary', p: ['Rate', 'Depth', 'Mix'], v11: true },
    { name: 'Ring Mod', p: ['Frequency', 'Depth', 'Mix'], v11: true }, { name: 'Slicer', p: ['Speed', 'Pattern', 'Mix'], list: [SPEED, SLICE], v11: true }] },
  { key: 'delay', name: 'Delay', def: [400, 30, 30], p0: [20, 1000], types: [...three(['Digital', 'Analog', 'Ping Pong'], ['Time', 'Feedback', 'Mix']), { name: 'Reverse', p: ['Time', 'Feedback', 'Mix'], v11: true }] },
  { key: 'reverb', name: 'Reverb', def: [40, 50, 25], types: [...three(['Room', 'Hall', 'Plate'], ['Decay', 'Tone', 'Mix']), { name: 'Shimmer', p: ['Decay', 'Shimmer', 'Mix'], v11: true }] },
];
/** Names of the eleven values of setting j, or undefined for a plain number. */
export const fxList = (x, b, j) => FX_BLOCKS[b].types[x?.type]?.list?.[j];
/** Effects that need DSP firmware v0.11: is there one in this record (switched on)? */
export const fxNew = (rec) => rec.some((x, b) => x.on && FX_BLOCKS[b].types[x.type].v11);
/** The record for older DSP firmware: those blocks at their defaults, off. */
export const fxForOld = (rec) => rec.map((x, b) => FX_BLOCKS[b].types[x.type].v11 ? fxDefaults()[b] : x);
/** Value j of block b as text; x is the record of that block. */
export const fxText = (x, b, j, v) => { const l = fxList(x, b, j); return l ? l[Math.floor((v + 5) / 10)] : b === 3 && j === 0 ? `${v} ms` : String(v); };
/** The value to send: settings with names have eleven steps. */
export const fxSnap = (x, b, j, v) => fxList(x, b, j) ? Math.floor((v + 5) / 10) * 10 : v;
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
