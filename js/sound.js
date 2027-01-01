// A sound as a whole: undo, comparing, trying out sounds of the library, random effects, and what kind of sound a preset is.
// No access to the page or the device here. A sound is { ampOn, model, gateOn, eqOn, ir, cabR, pedalOn, pedalIn, amp[6], gate[3], fx },
// fx = effect record (effects.js) or null. The cab switch is missing: it applies to all presets.
import { FX_BLOCKS, fxCopy, fxForOld, fxHas, fxList, fxStep } from './effects.js';

export const soundOf = (p) => ({ ampOn: p.ampOn, model: p.model, gateOn: p.nsOn, eqOn: !p.eqOff, ir: p.ir, cabR: p.cabR ?? 0, pedalOn: !!p.pedalOn, pedalIn: !!p.pedalIn, amp: [...p.amp], gate: [...p.gate], fx: p.fx ? fxCopy(p.fx) : null });
export const sameSound = (a, b) => !changes(a, b).length;

/** What has to be sent to get from sound a to sound b: [name, ...where, value]. First what goes off, then the settings, last what comes on. */
export function changes(a, b) {
  const off = [], set = [], on = [];
  for (const k of ['ampOn', 'gateOn', 'eqOn']) if (a[k] !== b[k]) (b[k] ? on : off).push([k, b[k]]);
  for (const k of ['model', 'ir', 'cabR', 'pedalOn', 'pedalIn']) if (a[k] !== b[k]) set.push([k, b[k]]);
  for (const k of ['amp', 'gate']) b[k].forEach((v, j) => { if (a[k][j] !== v) set.push([k, j, v]); });
  if (a.fx && b.fx) b.fx.forEach((x, i) => {
    const y = a.fx[i];
    if (y.on !== x.on) (x.on ? on : off).push(['fx', i, 0, x.on ? 1 : 0]);
    if (y.type !== x.type) set.push(['fx', i, 1, x.type]);
    x.p.forEach((v, j) => { if (y.p[j] !== v) set.push(['fx', i, 2 + j, v]); });
  });
  return [...off, ...set, ...on];
}

/** Undo and redo. While nothing is turned, rest(sound) is called again and again; edit(id) says that something is being changed now. */
export class History {
  constructor(limit = 80) { this.limit = limit; this.hold = false; this.clear(); }
  clear() { this.back = []; this.forth = []; this.base = null; this.at = -1e9; this.id = ''; }
  resting(now) { return now - this.at > 600; }
  /** hold: a control is still held down. However long that takes, it is one step. */
  rest(sound, now) { if (!this.hold && this.resting(now)) this.base = sound; }
  edit(id, now) {
    if (this.base && (id !== this.id || now - this.at > 700)) { if (this.back.at(-1) !== this.base) this.back.push(this.base); this.back = this.back.slice(-this.limit); this.forth = []; }
    this.at = now; this.id = id;
  }
  /** Before a change of the whole sound */
  mark(sound, next, now) { this.back.push(sound); this.forth = []; this.base = next; this.at = now; this.id = 'all'; }
  _go(from, to, sound, now) { let s; do s = from.pop(); while (s && sameSound(s, sound)); if (!s) return null; to.push(sound); this.base = s; this.at = now; this.id = 'all'; return s; }
  undo(sound, now) { return this._go(this.back, this.forth, sound, now); }
  redo(sound, now) { return this._go(this.forth, this.back, sound, now); }
}

const SYNTH = { 0: [5, 6, 7, 8, 9, 11, 12, 13, 14, 15, 16, 17], 2: [5, 6, 10], 4: [3, 4] };
/** Kinds of a preset, for the filter of the list */
export function kinds(p) {
  const k = [p.ampOn ? 'amp' : 'fx'];
  if (p.fx?.some((x, b) => x.on && SYNTH[b]?.includes(x.type))) k.push('synth');
  if (p.fx?.[0].on && FX_BLOCKS[0].types[p.fx[0].type].pedal) k.push('foot');
  return k;
}
/** The blocks that are on, as class names for the coloured dots of the list */
export const blocksOn = (p) => [...(p.nsOn ? ['gate'] : []), ...(p.fx?.[0].on ? ['fx'] : []), ...(p.fx?.[1].on ? ['drive'] : []), ...(p.ampOn ? ['amp'] : []), ...(p.fx?.[2].on ? ['mod'] : []), ...(p.fx?.[3].on ? ['delay'] : []), ...(p.fx?.[4].on ? ['reverb'] : [])];

/** Random effects within musical limits. Levels stay at "as loud as without the effect", feedback stays far below howling. */
export function surprise(avail, rnd = Math.random) {
  const r = (lo, hi) => lo + Math.floor(rnd() * (hi - lo + 1)), ten = (lo, hi) => 10 * r(lo, hi);
  const pick = (b) => { const t = FX_BLOCKS[b].types.map((x, i) => fxHas(b, i, avail) && !x.pedal ? i : -1).filter((i) => i >= 0); return t[r(0, t.length - 1)]; };
  const rec = [0, 1, 2, 3, 4].map((b) => ({ type: pick(b) })), chance = [0.6, 0.35, 0.55, 0.6, 0.75];
  const P = [
    (t) => [t === 7 || t === 8 ? ten(0, 10) : r(25, 80), t === 7 || t === 8 ? ten(2, 8) : r(10, 70), 50], () => [r(15, 65), r(35, 70), 50],
    (t) => t === 6 ? [ten(2, 8), ten(0, 10), r(50, 100)] : [r(10, 60), r(30, 80), t === 5 ? r(15, 45) : r(35, 75)], () => [r(12, 70) * 10, r(15, 60), r(15, 45)], () => [r(20, 85), r(30, 80), r(15, 50)],
  ];
  rec.forEach((x, b) => { x.on = rnd() < chance[b]; x.p = P[b](x.type).map((v, j) => { const n = fxList(x, b, j)?.length; return !n || n === 11 && j < 2 && [6, 7, 8].includes(x.type) ? v : fxStep(r(0, n - 1), n); }); });
  if (!rec.some((x) => x.on)) rec[4].on = true;
  return rec;
}

/** The library sound for this pedal: only models, cabs and effects it has. Returns { sound, missing: [text] }. */
export function fitSound(p, { nAmp, nCab, hasFx, fxAvail }) {
  const s = soundOf(p), missing = [];
  if (s.ampOn && s.model >= nAmp) missing.push('its amp model'); if (s.ir >= nCab) missing.push('its cab');
  if (s.model >= nAmp) s.model = 0; if (s.ir >= nCab) s.ir = 0; if (s.cabR > nCab) s.cabR = 0;
  if (s.fx && !hasFx) { if (s.fx.some((x) => x.on)) missing.push('its effects'); s.fx = null; }
  else if (s.fx) { const old = fxForOld(s.fx, fxAvail); if (s.fx.some((x, b) => x.on && !old[b].on)) missing.push(`the new effects of DSP firmware ${fxAvail < 2 ? 'v0.11' : 'v0.15'}`); s.fx = old; }
  return { sound: s, missing };
}
