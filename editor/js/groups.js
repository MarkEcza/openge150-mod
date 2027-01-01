// Groups of presets: { names: 16 names, '' = not there, of: group of every slot, -1 = free }, or null for a pedal without groups.
// No access to the page or the device here. The same rules as in firmware_gd32/src/groups.h.

/** Numbers of the groups that exist, in the order of the pedal */
export const list = (gs) => gs.names.flatMap((n, g) => (n ? [g] : []));
export const members = (gs, g) => gs.of.flatMap((x, i) => (x === g ? [i] : []));
export const free = (gs) => members(gs, -1);
/** A name as the pedal can store it: up to 16 characters of its font, without spaces around it */
export const clean = (name) => name.replace(/[^ -~]/g, '?').trim().slice(0, 16).trim();

/** Next (d = 1) or previous (-1) preset in the same group, round and round. Without groups: simply the next of n. Skips the slots in not. */
export function near(gs, i, d, n, not = null) {
  if (!gs) return (i + d + n) % n;
  const g = gs.of[i];
  for (let k = 1; k < n; k++) { const j = (i + d * k + k * n) % n; if (gs.of[j] >= 0 && (g < 0 || gs.of[j] === g) && !not?.includes(j)) return j; }
  return not ? null : i;
}
/** Presets of a library file, sorted by the group that each of them names */
export function byName(presets) {
  const m = new Map();
  for (const p of presets) { const g = p.group ?? 'Presets'; if (!m.has(g)) m.set(g, []); m.get(g).push(p); }
  return [...m].map(([title, l]) => ({ title, add: clean(title), list: l }));
}
