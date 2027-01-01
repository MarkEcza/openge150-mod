// Preset backup file (JSON). Version 1: presets without effects. Version 2 adds "fx" per preset, see effects.js.
import { FX_BLOCKS, fxDefaults, fxProblem } from './effects.js';
const FORMAT = 'OpenGE150-presets';
export const N_PRESETS = 32;

const fxOut = (rec) => Object.fromEntries(FX_BLOCKS.map((b, i) => [b.key, { on: rec[i].on, type: rec[i].type, p: rec[i].p }]));
/** presets as read from the pedal; without fx (older firmware) the field is left out. */
export const makeBackup = (presets) => JSON.stringify({ format: FORMAT, version: 2, presets: presets.map(({ fx, ...p }) => (fx ? { ...p, fx: fxOut(fx) } : p)) }, null, 1);

const num = (v, hi) => Number.isInteger(v) && v >= 0 && v <= hi;
function check(p, n) {
  const bad = (what) => new Error(`Preset ${n} in this file is damaged (${what}). Nothing was changed.`);
  if (!p || typeof p !== 'object') throw bad('no data');
  if (p.name !== undefined && typeof p.name !== 'string') throw bad('name');
  if (!num(p.model, 127) || !num(p.ir, 127) || !num(p.cabR ?? 0, 127)) throw bad('model or IR');
  if (!Array.isArray(p.amp) || p.amp.length !== 6 || !p.amp.every((v) => num(v, 127)) || !Array.isArray(p.gate) || p.gate.length !== 3 || !p.gate.every((v) => num(v, 127))) throw bad('knobs');
  if (p.fx === undefined || p.fx === null) return { ...p, fx: fxDefaults() };
  const fx = FX_BLOCKS.map((b) => p.fx[b.key]), why = fxProblem(fx);
  if (why) throw bad(why);
  return { ...p, fx: fx.map((x) => ({ on: x.on, type: x.type, p: [...x.p] })) };
}
/** Checks the whole file before anything is written. Returns { presets (all with fx), withoutFx: how many had none in the file }. */
export function parseBackup(text) {
  let j; try { j = JSON.parse(text); } catch { throw new Error('This is not a preset file'); }
  if (j?.format !== FORMAT || !Array.isArray(j.presets) || !j.presets.length) throw new Error('This is not a preset file');
  const list = j.presets.slice(0, N_PRESETS);
  return { presets: list.map((p, i) => check(p, i + 1)), withoutFx: list.filter((p) => !p?.fx).length };
}
