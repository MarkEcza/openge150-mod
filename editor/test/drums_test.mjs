// Drum protocol of docs/DRUMS.md: replies old and new, limits, nothing to old firmware; tap tempo.
import { readFileSync } from 'node:fs';
import * as sim from '../js/sim.js';
import { Ge150, SET } from '../js/midi.js';
import { PATTERNS, TapTempo, clampBpm, patternRows, previewSteps } from '../js/drums.js';
let fails = 0; const ok = (c, m) => { console.log((c ? 'ok   ' : 'FAIL ') + m); if (!c) fails++; };
const { cfg, rxLog } = sim, IDS = [SET.DRUM_ON, SET.DRUM_PATTERN, SET.DRUM_TEMPO, SET.DRUM_LEVEL];
ok(IDS.join() === '12,13,14,15', 'SSET ids 12..15');
const rejects = async (f) => { try { await f(); return false; } catch { return true; } };
const drumSends = () => rxLog.filter((m) => m[0] === 0x17 && m[1] >= 12).length;
const fresh = async () => { rxLog.length = 0; const g = new Ge150(); await g.connect(sim.simAccess()); return g; };

// ---- raw replies, byte by byte (not from the simulator) ----
const OLD = [1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 20];
const parse = async (data) => {
  const inp = { name: 'OpenGE150 MIDI' }, sent = [];
  const out = { name: 'OpenGE150 MIDI', send(d) { sent.push([...d]); const r = d[4] === 1 ? [0x41, 0, 25] : d[4] === 0x16 ? [0x56, ...data] : [0x57, 0]; setTimeout(() => inp.onmidimessage({ data: Uint8Array.from([0xf0, 0x7d, 0x4f, 0x47, ...r, 0xf7]) })); } };
  const g = new Ge150(); await g.connect({ inputs: new Map([[1, inp]]), outputs: new Map([[1, out]]) });
  return { s: await g.settings(), g, sent };
};
let r = await parse([...OLD, 1, 5, 1, 72, 35, 8]);
ok(JSON.stringify(r.s.drums) === JSON.stringify({ on: true, pattern: 5, bpm: 200, level: 35, patterns: 8 }) && r.s.inputLevel === 0 && r.s.nCab === 1, 'new reply (19 bytes): on, pattern 5, 200 BPM = 1<<7 | 72, level 35, count 8');
await r.g.setSetting(SET.DRUM_TEMPO, 240);
ok(r.sent.at(-1).join() === [0xf0, 0x7d, 0x4f, 0x47, 0x17, 14, 1, 112, 0xf7].join(), 'SSET tempo 240 = id 14, hi 1, lo 112');
for (const [n, data] of [[13, OLD], [12, OLD.slice(0, 12)], [16, [...OLD, 1, 1, 0]]]) {
  r = await parse(data); const before = r.sent.length;
  ok(r.s.drums === null && await rejects(() => r.g.setSetting(SET.DRUM_ON, 1)) && r.sent.length === before, `reply of ${n} bytes: no drums, nothing sent`);
}

// ---- simulator ----
let g = await fresh(), s = await g.settings();
ok(!s.drums.on && s.drums.pattern === 1 && s.drums.bpm === 100 && s.drums.level === 60 && s.drums.patterns === 8, 'defaults of the contract');
await g.setSetting(SET.DRUM_ON, 1); await g.setSetting(SET.DRUM_PATTERN, 7); await g.setSetting(SET.DRUM_TEMPO, 173); await g.setSetting(SET.DRUM_LEVEL, 0);
s = await g.settings(); ok(s.drums.on && s.drums.pattern === 7 && s.drums.bpm === 173 && s.drums.level === 0, 'SSET -> SGET round trip');
for (const [id, good, bad] of [[SET.DRUM_ON, [0, 1], [-1, 2]], [SET.DRUM_PATTERN, [0, 7], [-1, 8]], [SET.DRUM_TEMPO, [40, 240], [39, 241, 100.5, NaN]], [SET.DRUM_LEVEL, [0, 100], [-1, 101]]]) {
  let n = drumSends(), all = true;
  for (const v of bad) all &&= await rejects(() => g.setSetting(id, v));
  ok(all && drumSends() === n, `id ${id}: ${bad} refused and not sent`);
  n = drumSends(); for (const v of good) await g.setSetting(id, v); ok(drumSends() === n + good.length, `id ${id}: limits ${good} accepted`);
}
// the device itself refuses out-of-range values too, and changes nothing
const before = JSON.stringify(cfg.drum);
for (const [id, v] of [[12, 2], [13, 8], [14, 39], [14, 241], [15, 101]]) { const a = await g.request(0x17, [id, v >> 7, v & 127]); ok(a[4] === 0x57 && a[5] === 1, `simulator: id ${id} = ${v} -> status 1`); }
ok(JSON.stringify(cfg.drum) === before, 'simulator: refused values change nothing');

// ---- old firmware ----
for (const [name, set] of [['UI before v0.25', { newUi: false, drumPatterns: 8 }], ['DSP before v0.5 (count 0)', { newUi: true, drumPatterns: 0 }]]) {
  Object.assign(cfg, set); g = await fresh();
  let all = await rejects(() => g.setSetting(SET.DRUM_ON, 1));       // before the first SGET nothing is known: also not sent
  s = await g.settings(); ok(set.newUi ? s.drums.patterns === 0 : s.drums === null, `${name}: recognised`);
  for (const id of IDS) all &&= await rejects(() => g.setSetting(id, id === 14 ? 100 : 1));
  ok(all && drumSends() === 0, `${name}: none of the ids 12..15 sent`);
  await g.setSetting(SET.INPUT_LEVEL, 20); ok(true, `${name}: other settings still work`);
}
Object.assign(cfg, { newUi: true, drumPatterns: 8 });
g = await fresh(); await g.settings(); cfg.newUi = false; await g.connect(sim.simAccess()); ok(await rejects(() => g.setSetting(SET.DRUM_ON, 1)), 'reconnect forgets what the previous device could do');

// ---- names, tap tempo ----
ok(PATTERNS.join() === 'Metronome,Rock,Hard Rock,Blues Shuffle,Metal,Funk,Ballad,Punk', 'pattern names'); ok(PATTERNS.every((_, i) => [12, 16].includes(previewSteps(i))), 'preview has a bar for every pattern');
const t = new TapTempo(); ok(t.tap(1000) === null && t.tap(1500) === 120 && t.tap(2020) === 118, 'tap: average of the intervals');
ok(t.tap(9000) === null && t.tap(10500) === 40, 'tap: a pause starts again, 40 BPM can be tapped'); ok(new TapTempo().tap(5) === null && clampBpm(500) === 240 && clampBpm(3) === 40, 'tap: limits');
const u = new TapTempo(); u.tap(0); ok(u.tap(0) === null && u.tap(100) === 240, 'tap: two taps at the same time do not divide by zero');

// ---- pictures: the editor and the pedal's screen show what the DSP plays (first bar) ----
{ const rd = (f) => readFileSync(new URL('../../' + f, import.meta.url), 'utf8'), src = rd('firmware/src/drums.c');
  const dsp = src.slice(src.indexOf('s_src[DRUMS_PATTERNS]')).split(/\n};/)[0].split(/\n    \[\d\] = /).slice(1).map((b) => Object.fromEntries([...b.matchAll(/\[V_(\w+)\]\s*= "([^"]+)"/g)].map((m) => [m[1], m[2].slice(0, m[2].length / 2)])));
  const rows = (d) => ['OPEN', 'HAT', 'CLICK', 'SNARE', 'KICK'].map((k) => d[k]).filter((r) => r && /[^.]/.test(r));
  ok(dsp.length === 8 && dsp.every((d, p) => JSON.stringify(patternRows(p)) === JSON.stringify(rows(d))), 'editor: patterns as in the DSP');
  const pic = rd('firmware_gd32/src/pic.h'), tab = [...pic.slice(pic.indexOf('pic_drum[8]')).matchAll(/\{(\d), \{0x(\w+)u, 0x(\w+)u, 0x(\w+)u\}\}/g)].map((m) => [+m[1], ...m.slice(2).map((h) => parseInt(h, 16))]);
  const LV = { '.': 0, '-': 1, o: 1, x: 2, X: 3 }, bits = (d, ks) => { const n = Object.values(d)[0].length; let v = 0; for (let i = 0; i < n; i++) v += Math.max(...ks.map((k) => LV[d[k]?.[i] ?? '.'])) * 4 ** i; return v; };
  ok(tab.length === 8 && dsp.every((d, p) => tab[p][0] === Object.values(d)[0].length / 4 && [['HAT', 'OPEN', 'CLICK'], ['SNARE'], ['KICK']].every((ks, r) => tab[p][r + 1] === bits(d, ks))), "pedal's screen: patterns as in the DSP"); }
process.exit(fails ? 1 : 0);
