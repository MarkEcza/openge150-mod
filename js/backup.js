// Preset backup file (JSON). Version 1: presets without effects. Version 2 adds "fx" per preset, see effects.js.
// Since v0.31 of the UI firmware also "slot" (1 = first) and "group" per preset, and the names of all groups in "groups".
import { FX_BLOCKS, fxDefaults, fxProblem } from './effects.js';
const FORMAT = 'OpenGE150-presets';
export const MAX_PRESETS = 96;

const fxOut = (rec) => Object.fromEntries(FX_BLOCKS.map((b, i) => [b.key, { on: rec[i].on, type: rec[i].type, p: rec[i].p }]));
/** presets as read from the pedal, null = free slot; without fx (older firmware) the field is left out. groups: as from groupsGet(), or null. */
export const makeBackup = (presets, groups = null) => JSON.stringify({ format: FORMAT, version: 2, ...(groups ? { groups: groups.names.filter(Boolean) } : {}), presets: presets.flatMap((p0, i) => {
  if (!p0) return [];
  const { fx, slot, group, ...p } = p0;
  return [{ ...(groups ? { slot: i + 1, group: groups.names[groups.of[i]] } : {}), ...p, ...(fx ? { fx: fxOut(fx) } : {}) }];
}) }, null, 1);

const num = (v, hi) => Number.isInteger(v) && v >= 0 && v <= hi;
function check(p, n) {
  const bad = (what) => new Error(`Preset ${n} in this file is damaged (${what}). Nothing was changed.`);
  if (!p || typeof p !== 'object') throw bad('no data');
  if (p.name !== undefined && typeof p.name !== 'string') throw bad('name');
  if (p.slot !== undefined && !(num(p.slot, MAX_PRESETS) && p.slot)) throw bad('slot');
  if (p.group !== undefined && typeof p.group !== 'string') throw bad('group');
  if (!num(p.model, 127) || !num(p.ir, 127) || !num(p.cabR ?? 0, 127)) throw bad('model or IR');
  if (!Array.isArray(p.amp) || p.amp.length !== 6 || !p.amp.every((v) => num(v, 127)) || !Array.isArray(p.gate) || p.gate.length !== 3 || !p.gate.every((v) => num(v, 127))) throw bad('knobs');
  if (p.fx === undefined || p.fx === null) return { ...p, fx: fxDefaults() };
  const fx = FX_BLOCKS.map((b) => p.fx[b.key]), why = fxProblem(fx);
  if (why) throw bad(why);
  return { ...p, fx: fx.map((x) => ({ on: x.on, type: x.type, p: [...x.p] })) };
}
/** Checks the whole file before anything is written. Returns { presets (all with fx), withoutFx: how many had none in the file,
 * groups: names if the file is a copy of a whole pedal with groups (every preset has its slot), otherwise null }. */
export function parseBackup(text) {
  let j; try { j = JSON.parse(text); } catch { throw new Error('This is not a preset file'); }
  if (j?.format !== FORMAT || !Array.isArray(j.presets) || !j.presets.length) throw new Error('This is not a preset file');
  const list = j.presets.slice(0, MAX_PRESETS), presets = list.map((p, i) => check(p, i + 1));
  let groups = null;
  if (Array.isArray(j.groups)) {
    groups = [...new Set([...j.groups, ...presets.map((p) => p.group ?? '')].map((g) => String(g).trim().slice(0, 16)).filter(Boolean))];
    if (groups.length > 16 || presets.some((p) => !p.slot || !p.group?.trim()) || new Set(presets.map((p) => p.slot)).size !== presets.length) throw new Error('The groups in this file are damaged. Nothing was changed.');
  }
  return { presets, withoutFx: list.filter((p) => !p?.fx).length, groups };
}
