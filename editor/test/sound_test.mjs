// Undo, compare, library and random effects (sound.js), and the pictures (scope.js) against the tables of the DSP firmware.
import { readFileSync } from 'node:fs';
import { FX_BLOCKS, fxDefaults, fxProblem, fxRange } from '../js/effects.js';
import { History, changes, fitSound, kinds, sameSound, soundOf, surprise } from '../js/sound.js';
import { ARP_NOTES, EQ_BANDS, SLICE_STEPS, STEPS_PER_BEAT, STEP_FILTER, VOWEL_PAIRS, cabFace, eqBand, eqGain, eqScope, eqValue, fxPad, fxScope, gateDb, gateScope, gateValue, padPos, padValue, tileOf } from '../js/scope.js';
import { makeBackup, parseBackup } from '../js/backup.js';
import * as grp from '../js/groups.js';
let fails = 0; const ok = (c, m) => { console.log((c ? 'ok   ' : 'FAIL ') + m); if (!c) fails++; };
const P = (o = {}) => ({ name: 'A', ampOn: true, model: 1, cabOn: true, ir: 2, nsOn: false, amp: [50, 50, 50, 50, 50, 80], gate: [40, 35, 60], eqOff: false, pedalIn: false, pedalOn: false, cabR: 0, fx: fxDefaults(), ...o });
const S = (o) => soundOf(P(o));
/** Applies changes to a copy, like the pedal does */
function apply(a, list) { const s = structuredClone(a); for (const [k, ...v] of list) { if (k === 'fx') { const [b, par, x] = v; if (par === 0) s.fx[b].on = !!x; else if (par === 1) s.fx[b].type = x; else s.fx[b].p[par - 2] = x; } else if (v.length === 2) s[k][v[0]] = v[1]; else s[k] = v[0]; } return s; }

// changes
let seed = 7; const rnd = () => (seed = (seed * 48271) % 2147483647) / 2147483647;
const any = () => ({ ...S({ ampOn: rnd() < 0.5, model: Math.floor(rnd() * 9), nsOn: rnd() < 0.5, eqOff: rnd() < 0.5, pedalOn: rnd() < 0.5, amp: Array.from({ length: 6 }, () => Math.floor(rnd() * 101)) }), fx: surprise(3, rnd) });
let bad = 0, order = 0, invalid = 0; for (let i = 0; i < 3000; i++) { const a = any(), b = any(), c = changes(a, b); if (JSON.stringify(apply(a, c)) !== JSON.stringify(b) || changes(b, b).length) bad++; const isOn = (x) => (x[0] === 'fx' ? x[2] === 0 : /On$/.test(x[0]) && x[0] !== 'pedalOn') && !!x.at(-1), first = c.findIndex(isOn); if (first >= 0 && !c.slice(first).every(isOn)) order++; if (fxProblem(b.fx)) invalid++; }
ok(!bad, `3000 changes from sound to sound arrive exactly (${bad} wrong)`); ok(!order, 'blocks are switched on last'); ok(!invalid, 'random effects are always valid');
{ let loud = 0, v11 = 0, foot = 0; for (let i = 0; i < 3000; i++) { const r = surprise(1, rnd); if (r[0].p[2] !== 50 || r[1].p[2] !== 50 || r[3].p[1] > 60) loud++; if (r.some((x, b) => FX_BLOCKS[b].types[x.type].need)) v11++; if (r[0].type === 3 || r[0].type === 4) foot++; } ok(!loud && !v11 && !foot, 'random effects: levels neutral, feedback at most 60, nothing the older DSP lacks, no foot pedal'); }

// undo
{ const h = new History(), a = { ...S() }, b = structuredClone(a), c = structuredClone(a); b.amp[0] = a.amp[0] + 5; c.amp[0] = a.amp[0] + 9; h.rest(a, 0); h.hold = true; h.edit('a0', 1000); h.rest(b, 2500); h.edit('a0', 2600); h.hold = false; h.rest(c, 4000); ok(sameSound(h.undo(c, 4100), a) && !h.back.length, 'a pause while a knob is held does not split the undo step'); }
{ const h = new History(); let s = S(), t = 0; const rest = () => { t += 1000; h.rest(s, t); }, turn = (j, v) => { h.edit('a' + j, t += 10); s = structuredClone(s); s.amp[j] = v; };
  rest(); const s0 = s; turn(0, 60); turn(0, 70); turn(0, 80); rest(); const s1 = s; turn(1, 20); rest(); const s2 = s;
  ok(h.back.length === 2, 'one turn of a knob is one step'); s = h.undo(s, t); ok(sameSound(s, s1), 'undo 1'); s = h.undo(s, t); ok(sameSound(s, s0) && h.undo(s, t) === null, 'undo 2, then nothing is left');
  s = h.redo(s, t); s = h.redo(s, t); ok(sameSound(s, s2) && h.redo(s, t) === null, 'redo 1 and 2'); h.undo(s, t); s = s1; rest(); turn(2, 5); ok(!h.forth.length, 'a new edit ends redo');
  const big = any(); h.mark(s, big, t); const before = s; s = big; ok(sameSound(h.undo(s, t), before), 'undo after a whole sound'); const g = new History(5); for (let i = 0; i < 20; i++) { g.rest({ ...s, model: i }, i * 2000); g.edit('x' + i, i * 2000 + 1); } ok(g.back.length === 5, 'the number of steps is limited'); }

// groups
{ const gs = { names: ['A', '', 'B', ...Array(13).fill('')], of: Array.from({ length: 96 }, (_, i) => (i < 3 ? 0 : i === 40 || i === 50 ? 2 : -1)) };
  ok(grp.near(gs, 40, 1, 96) === 50 && grp.near(gs, 50, 1, 96) === 40 && grp.near(gs, 0, -1, 96) === 2 && grp.near(null, 31, 1, 32) === 0, 'next preset stays in the group, without groups it is simply the next');
  ok(grp.near(gs, 1, -1, 96, [0, 1, 2]) === null && grp.near(gs, 1, -1, 96, [1]) === 0 && grp.free(gs).length === 91 && grp.list(gs).join() === '0,2', 'free places, groups there are');
  ok(grp.clean('  Caf\u00e9 del Mar at night ') === 'Caf? del Mar at', 'a group name the pedal can store');
  const p = Array.from({ length: 96 }, (_, i) => (gs.of[i] >= 0 ? P({ name: 'n' + i }) : null)), b = parseBackup(makeBackup(p, gs));
  ok(b.groups.join() === 'A,B' && b.presets.length === 5 && b.presets.every((x) => gs.names[gs.of[x.slot - 1]] === x.group && x.name === 'n' + (x.slot - 1)), 'copy of a pedal with groups: every preset with its place and group');
  const j = JSON.parse(makeBackup(p, gs)), bad = (f) => { const c = structuredClone(j); f(c); try { parseBackup(JSON.stringify(c)); return false; } catch { return true; } };
  ok(bad((c) => { c.presets[1].slot = 1; }) && bad((c) => { c.presets[1].slot = 97; }) && bad((c) => { delete c.presets[0].group; }) && bad((c) => { c.groups = Array.from({ length: 17 }, (_, i) => 'g' + i); }), 'damaged groups are refused');
  ok(parseBackup(makeBackup(p.filter(Boolean))).groups === null, 'a file without groups');
  const lib = grp.byName(parseBackup(readFileSync(new URL('../../sounds/real/presets-groups.json', import.meta.url), 'utf8')).presets); ok(lib.length === 6 && lib.every((g) => g.add === g.title && g.list.length >= 6), 'library groups: ' + lib.map((g) => g.title + ' ' + g.list.length)); }

// library
{ const files = ['presets-synth-bank.json', 'presets-all.json', 'presets-effects-only.json', 'presets-harmony-amps.json', 'presets-harmony-synths.json', 'presets-groups.json'].map((f) => parseBackup(readFileSync(new URL('../../sounds/real/' + f, import.meta.url), 'utf8')).presets), all = files.flat();
  const full = { nAmp: 9, nCab: 12, hasFx: true, fxAvail: 3 }; ok(all.every((p) => !fitSound(p, full).missing.length && sameSound(fitSound(p, full).sound, soundOf(p))), `${all.length} library sounds fit a pedal with everything`);
  const old = files[0].map((p) => fitSound(p, { ...full, fxAvail: 1 })); ok(old.some((r) => r.missing.length) && old.every((r) => r.sound.fx.every((x, b) => !FX_BLOCKS[b].types[x.type].need)), 'older DSP firmware: the new effects are left out, and it is said');
  for (const avail of [0, 1, 2]) ok(files.slice(3).flat().every((p) => { const r = fitSound(p, { ...full, fxAvail: avail }), n = p.fx && FX_BLOCKS.some((b) => p.fx[b.key]?.on && (b.types[p.fx[b.key].type].need ?? 0) > avail); return !n || r.missing.length; }), `the v0.15 sounds say what is missing (pedal level ${avail})`);
  ok(new Set(all.map((p) => p.name)).size >= 172, `${new Set(all.map((p) => p.name)).size} different names`);
  ok(all.every((p) => fitSound(p, { nAmp: 0, nCab: 0, hasFx: false, fxAvail: 0 }).sound.fx === null), 'pedal without effects'); ok(files[0].every((p) => kinds(p).includes('fx')) && files[0].filter((p) => kinds(p).includes('synth')).length > 20, 'kinds: effects only, synth'); }

// pictures
{ const src = readFileSync(new URL('../../firmware/src/effects.c', import.meta.url), 'utf8'), body = (n) => src.slice(src.indexOf(n), src.indexOf('};', src.indexOf(n)));
  const arp = [...body('static arp_t s_arp[11]').matchAll(/\{ (\d+), \{([^}]+)\} \}/g)].map((m) => m[2].split(',').map(Number)); ok(JSON.stringify(arp) === JSON.stringify(ARP_NOTES), 'arpeggio notes as in the DSP');
  const sl = [...body('s_slice[11][2]').matchAll(/0x(..), 0x(..)/g)].map((m) => [parseInt(m[1], 16), parseInt(m[2], 16)]); ok(JSON.stringify(sl) === JSON.stringify(SLICE_STEPS), 'slicer steps as in the DSP');
  const pic = readFileSync(new URL('../../firmware_gd32/src/pic.h', import.meta.url), 'utf8'), part = (n) => pic.slice(pic.indexOf(n), pic.indexOf('};', pic.indexOf(n)));      // the same tables for the pedal's screen
  const pa = [...part('pic_arp[11][9] = {').slice(18).matchAll(/\{([\d, -]+)\}/g)].map((m) => m[1].split(',').map(Number)); ok(pa.length === 11 && pa.every((r, i) => r[0] === r.length - 1 && r.slice(1).join() === arp[i].join()), "arpeggio notes on the pedal's screen as in the DSP");
  const ps = [...part('pic_slice[11][2]').matchAll(/0x(..), 0x(..)/g)].map((m) => [parseInt(m[1], 16), parseInt(m[2], 16)]); ok(JSON.stringify(ps) === JSON.stringify(sl), "slicer steps on the pedal's screen as in the DSP");
  const stf = (t, n) => t.slice(t.indexOf(n)).match(/\{ ?([\d, ]+?) ?\}/)[1].split(',').map(Number).join(); ok(stf(src, 's_stf[16]') === STEP_FILTER.join() && stf(pic, 'pic_stf[16]') === STEP_FILTER.join(), 'step filter as in the DSP, here and on the pedal');
  ok([...body('s_vw[11][2]').matchAll(/\{ (\d), (\d) \}/g)].map((m) => m[1] + m[2]).join() === VOWEL_PAIRS.map((v) => v.join('')).join(), 'vowels as in the DSP');
  ok(body('s_div48[11]').match(/\{([^}]+)$/)[1].split(',').map((n) => +n / 48).join() === STEPS_PER_BEAT.join(), 'speeds as in the DSP');
  let nan = 0, n = 0; FX_BLOCKS.forEach((def, b) => def.types.forEach((_, type) => { for (const f of [0, 0.37, 1]) for (const g of [0, 0.5, 1]) { const x = { type, p: [0, 1, 2].map((j) => padValue(b, j, [f, g, 0.5][j])) }; for (const big of [false, true]) { const o = fxScope(b, x, { bpm: 97, big }); n++; if (!o || /NaN|undefined|Infinity/.test(o) || /grip/.test(o) !== (big && fxPad(b, x))) nan++; } } if (/NaN|undefined/.test(fxScope(b, tileOf(b, type)))) nan++; }));
  ok(!nan, `${n} pictures of all effects without a gap`); ok(padValue(3, 0, -1) === fxRange(3, 2)[0] && padValue(3, 0, 2) === fxRange(3, 2)[1], 'dragging stays within the range');
  const grip = fxScope(3, { type: 0, p: [510, 50, 30] }, { big: true }).match(/grip" d="M([\d.]+) ([\d.]+)/), [x, y] = padPos(grip[1] / 400, grip[2] / 150); ok(Math.abs(padValue(3, 0, x) - 510) <= 2 && padValue(3, 1, y) === 50, 'the handle sits where a click gives the same value');
  const chain = readFileSync(new URL('../../firmware/src/chain.c', import.meta.url), 'utf8'); ok(EQ_BANDS.map((b) => b.f).join() === [...chain.matchAll(/r\.eq\[\d\] = bq_\w+\([^\d]*(?:[01], )?([\d.]+)f, p->/g)].map((m) => +m[1]).join(), 'EQ frequencies as in the DSP');
  ok(Math.abs(eqGain([50, 50, 50, 50], 1000)) < 1e-9 && Math.abs(eqGain([100, 50, 50, 50], 20) - 12) < 0.6 && Math.abs(eqGain([50, 100, 50, 50], 800) - 12) < 0.01 && Math.abs(eqGain([50, 50, 0, 50], 18000) + 12) < 0.6, 'EQ curve: flat at 50, 12 dB at the ends');
  let e = 0; for (let i = 0; i < 4; i++) for (const v of [0, 25, 50, 90, 100]) { const k = [50, 50, 50, 50]; k[i] = v; const g = [...eqScope(k, true).matchAll(/grip" d="M([\d.]+) ([\d.]+)/g)][i]; if (eqBand(g[1] / 400) !== i || Math.abs(eqValue(g[2] / 150) - v) > 1) e++; } ok(!e, 'EQ points: a click on a point changes nothing');
  let q = 0; for (let v = 0; v <= 100; v++) { const g = gateScope([-60, -30], v).match(/grip" d="M([\d.]+) ([\d.]+)/); if (Math.abs(gateValue(g[2] / 150) - v) > 1) q++; } ok(!q && gateDb(0) === -80 && gateDb(100) === -20 && !/NaN/.test(gateScope([], 40)), 'gate line: position and threshold agree');
  ok([['combo-1x12', 1], ['twin-2x12', 2], ['mesa 4x12', 4], ['bass-abm', 1], ['flat-no-cab', 0]].every(([name, k]) => (cabFace(name).match(/class="sl" cx/g) ?? []).length === k), 'cab pictures: number of speakers from the name'); }
console.log(fails ? `${fails} FEHLER` : 'ok   sound_test'); process.exit(fails ? 1 : 0);
