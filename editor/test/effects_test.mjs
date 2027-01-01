// Effects and looper of docs/EFFECTS_LOOPER.md: bytes of every command, limits, presets with effects, backup files, looper states, old firmware.
import { readFileSync } from 'node:fs';
import * as sim from '../js/sim.js';
import { Ge150, SET, BLK } from '../js/midi.js';
import { ARP, HARMONY, KEYS, SLICE, SPEED, VOWELS, fxForOld, fxIndex, fxStep, FX_BLOCKS, FX_LIVE, LOOP, LOOP_STATE as S, LOOP_TEXT, WHAMMY, fxCopy, fxDecode, fxDefaults, fxEncode, fxPedal, fxProblem, fxSnap, fxText, fxUsed } from '../js/effects.js';
import { makeBackup, parseBackup } from '../js/backup.js';
let fails = 0; const ok = (c, m) => { console.log((c ? 'ok   ' : 'FAIL ') + m); if (!c) fails++; };
const { cfg, rxLog, looper, presetMem } = sim, same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
const rejects = async (f) => { try { await f(); return false; } catch { return true; } };
const isNew = (m) => m[0] >= 0x18 && m[0] <= 0x1b, news = () => rxLog.filter(isNew);
const fresh = async (probe = true) => { rxLog.length = 0; const g = new Ge150(); await g.connect(sim.simAccess()); if (probe) { await g.settings(); await g.probeFx(); } return g; };

// ---- record ----
const DEF = [0, 0, 0, 50, 50, 50, 0, 0, 0, 40, 50, 50, 0, 0, 0, 30, 50, 50, 0, 0, 3, 16, 30, 30, 0, 0, 0, 40, 50, 25];
ok(same(fxEncode(fxDefaults()), DEF), 'defaults are the 30 bytes of the contract (delay 400 ms = 3, 16)');
const REC = [{ on: true, type: 2, p: [10, 20, 30] }, { on: true, type: 1, p: [100, 0, 77] }, { on: false, type: 3, p: [1, 2, 3] }, { on: true, type: 2, p: [1000, 45, 55] }, { on: true, type: 1, p: [0, 100, 100] }];
ok(same(fxEncode(REC).slice(18, 24), [1, 2, 7, 104, 45, 55]) && same(fxDecode(fxEncode(REC)), REC), 'encode/decode round trip, 1000 ms = 7, 104');
ok(FX_BLOCKS.map((b) => b.types.length).join() === '18,5,11,6,6' && FX_BLOCKS[0].types[2].p.join() === 'Sensitivity,Resonance,Level', 'types and control names');
ok(!fxUsed(fxDefaults()) && fxUsed(REC) && !fxUsed(undefined), 'recognises records that differ from the defaults');
for (const [m, f] of [['p1 101', (r) => { r[1].p[1] = 101; }], ['delay 19 ms', (r) => { r[3].p[0] = 19; }], ['delay 1001 ms', (r) => { r[3].p[0] = 1001; }], ['mod type 11', (r) => { r[2].type = 11; }], ['negative', (r) => { r[0].p[0] = -1; }], ['fraction', (r) => { r[0].p[0] = 1.5; }], ['four blocks', (r) => { r.pop(); }], ['on = 1', (r) => { r[0].on = 1; }]]) { const r = fxCopy(REC); f(r); ok(fxProblem(r), `record refused: ${m}`); }

// ---- foot wah and whammy: same intervals in the editor, on the display and in the DSP ----
const src = (p) => readFileSync(new URL(`../../${p}`, import.meta.url), 'utf8'), nums = (t, re) => t.match(re)[1].split(',').map(Number).join();
ok(nums(src('firmware/src/effects.c'), /s_wh_iv\[11\][^{]*\{([^}]+)\}/) === WHAMMY.join() && nums(src('firmware_gd32/src/ui.h'), /iv\[11\] = \{([^}]+)\}/) === WHAMMY.join(), 'whammy intervals: editor, display and DSP agree');
{ const w = { on: true, type: 4, p: [50, 50, 50] }; ok(fxText(w, 0, 0, 50) === '+12' && fxText(w, 0, 0, 0) === '\u221224' && fxText(w, 0, 0, 55) === '+14' && fxText(w, 0, 1, 55) === '55' && fxText({ type: 3 }, 0, 0, 55) === '55' && fxText(w, 3, 0, 400) === '400 ms' && fxSnap(w, 0, 0, 54) === 50 && fxSnap(w, 0, 1, 54) === 54, 'whammy: values as semitones, snapped to the intervals'); }
{ const r = fxDefaults(), n = []; for (let t = 0; t < 12; t++) for (const on of [false, true]) { r[0] = { ...r[0], on, type: t }; n.push(fxPedal(r)); } ok(n.join() === `,,,,,,,Foot Wah,,Whammy${','.repeat(14)}` && fxPedal(null) === '', 'pedal belongs to the effect only while it is on'); }

// ---- names: the display shows the same ones as the editor ----
{ const ui = src('firmware_gd32/src/ui.h'), dsp = src('firmware/src/effects.c'), strs = (t) => [...t.matchAll(/"([^"]*)"/g)].map((m) => m[1]).join();
  for (const [n, l] of [['fx_arp', ARP], ['fx_speed', SPEED], ['fx_slice', SLICE], ['fx_harm', HARMONY], ['fx_key', KEYS], ['fx_vowel', VOWELS]]) ok(l.length === (n === 'fx_key' ? 24 : 11) && strs(ui.match(new RegExp(`${n}\\[${l.length}\\] = \\{([^}]+)\\}`))[1]) === l.join(), `${n}: editor and display agree`);
  ok(strs(ui.match(/fx_type\[N_FX\]\[18\] = \{([\s\S]*?)\}\};/)[1]) === FX_BLOCKS.flatMap((b) => b.types.map((t) => t.name)).join(), 'all effect names agree');
  ok(dsp.match(/last\[EFFECTS_BLOCKS\] = \{([^}]+)\}/)[1].split(',').map(Number).join() === FX_BLOCKS.map((b) => b.types.length - 1).join(), 'as many types as the DSP has');
  const beats = SPEED.map((s) => { const [, d, x] = s.match(/^1\/(\d+)([.T]?)$/); return 48 / (4 / d * (x === '.' ? 1.5 : x === 'T' ? 2 / 3 : 1)); }); ok(nums(dsp, /s_div48\[11\][^{]*\{([^}]+)\}/) === beats.map((x) => Math.round(x)).join(), 'note lengths are what they say');
  ok(fxText({ type: 7 }, 0, 0, 30) === 'Minor' && fxText({ type: 7 }, 0, 1, 80) === '1/16' && fxSnap({ type: 6 }, 2, 1, 57) === 60 && fxText({ type: 6 }, 2, 1, 60) === 'L-R' && fxText({ type: 7 }, 0, 2, 30) === '30', 'patterns and speeds as names'); }

// ---- commands ----
let g = await fresh(); ok(g.hasFx && news().length === 1 && news()[0].join() === `24,${FX_LIVE}`, 'probe: one FXGET 7F');
ok(same(await g.fxGet(), fxDefaults()), 'FXGET 7F: live state');
rxLog.length = 0; await g.fxSet(3, 2, 1000); ok(rxLog[0].join() === '25,3,2,7,104', 'FXSET delay time 1000 = 19 03 02 07 68');
await g.fxSet(3, 0, 1); await g.fxSet(3, 1, 2); await g.fxSet(3, 3, 11); await g.fxSet(3, 4, 12);
ok(same((await g.fxGet())[3], { on: true, type: 2, p: [1000, 11, 12] }) && (await g.status()).presetDirty, 'FXSET: on, type, p0, p1, p2 arrive, preset counts as modified');
rxLog.length = 0; await g.fxPut(5, REC); ok(rxLog[0].length === 32 && rxLog[0].slice(0, 2).join() === '26,5', 'FXPUT: 1A, preset, 30 bytes'); ok(same(await g.fxGet(5), REC), 'FXPUT -> FXGET of a stored preset');
rxLog.length = 0; let all = true;
for (const a of [[0, 0, 2], [0, 1, 18], [2, 1, 11], [0, 2, 101], [3, 2, 19], [3, 2, 1001], [3, 3, 101], [5, 0, 1], [0, 5, 1], [0, 2, -1], [0, 2, 0.5]]) all &&= await rejects(() => g.fxSet(...a));
ok(all, 'FXSET out of range refused'); all = await rejects(() => g.fxPut(g.slots, REC)) && await rejects(() => g.fxPut(0, REC.slice(1))) && await rejects(() => g.fxGet(g.slots)) && await rejects(() => g.loop(6)) && await rejects(() => g.loop(LOOP.LEVEL, 101)) && await rejects(() => g.loop(LOOP.LEVEL, -1));
ok(all && !rxLog.length, 'FXPUT, FXGET, LOOP out of range refused, nothing sent');
// the device refuses too: a bad field refuses the whole record
const badRec = fxEncode(REC); badRec[4] = 101; let a = await g.request(0x1a, [5, ...badRec]); ok(a[4] === 0x5a && a[5] === 1 && same(await g.fxGet(5), REC), 'simulator: FXPUT with one bad field changes nothing');
a = await g.request(0x19, [3, 2, 0, 19]); ok(a[5] === 1, 'simulator: FXSET 19 ms -> status 1');

// ---- pedal with DSP firmware v0.10: the new effects are kept away from it ----
{ cfg.fxAvail = 1; const h = await fresh(), rec = fxDefaults(); rec[0] = { on: true, type: 7, p: [30, 80, 50] }; rec[3].on = true; ok(h.hasFx && h.fxAvail === 1 && await rejects(() => h.fxSet(0, 1, 7)), 'v0.10: arpeggio refused with a reason');
  const p = { ...(await h.presetRead(14)), fx: rec }; ok(await h.presetWrite(14, p) === true && same((await h.presetRead(14)).fx, fxForOld(rec, 1)) && fxForOld(rec, 1)[3].on && !fxForOld(rec, 1)[0].on, 'preset with an arpeggio: written without it, and the caller is told');
  cfg.fxAvail = 2; g = await fresh(); ok(g.fxAvail === 2 && await g.settings().then((x) => x.hiss === null) && await rejects(() => g.fxSet(0, 1, 12)) && await g.presetWrite(14, p) === false && same((await g.presetRead(14)).fx, rec), 'v0.11: written completely'); await g.presetWrite(14, { ...p, fx: fxDefaults() });
  cfg.fxAvail = 3; g = await fresh(); await g.fxSet(0, 1, 12); ok(g.fxAvail === 3 && (await g.fxGet())[0].type === 12, 'v0.15: harmony'); await g.fxSet(0, 1, 0); await g.presetSelect(0);
  await g.setSetting(SET.HISS, 70); await g.setSetting(SET.HISS_THR, 4); ok(same((await g.settings()).hiss, { strength: 70, threshold: -5 }) && await rejects(() => g.setSetting(SET.HISS, 101)), 'hiss filter: strength and threshold'); await g.setSetting(SET.HISS, 50); await g.setSetting(SET.HISS_THR, 9);
  let st = 0; for (const n of [11, 24]) for (let i = 0; i < n; i++) if (fxIndex(fxStep(i, n), n) !== i) st++; ok(!st && fxText({ type: 12 }, 0, 1, 83) === 'Am' && fxText({ type: 12 }, 0, 0, 50) === '3rd +', 'keys and intervals: every step arrives'); }

// ---- presets carry effects ----
await g.presetSelect(5); ok(same(await g.fxGet(), REC) && !(await g.status()).presetDirty, 'preset select loads the effects');
await g.fxSet(0, 0, 0); await g.presetCapture(9); ok((await g.presetRead(9)).fx[0].on === false && same((await g.presetRead(9)).fx.slice(1), REC.slice(1)), 'capture stores the live effects');
ok((await g.presetRead(5)).fx[0].on === true, 'the original preset is unchanged'); await g.presetSelect(5); ok((await g.fxGet())[0].on === true, 'selecting again discards the edit');
const p5 = await g.presetRead(5); await g.presetWrite(5, { ...p5, name: 'New name' }); const q5 = await g.presetRead(5); ok(q5.name === 'New name' && same(q5.fx, REC) && same(q5.amp, p5.amp), 'rename keeps the effects');
ok(same(await g.fxGet(), REC), 'writing the current preset keeps the live effects'); ok(await g.presetWrite(12, { ...p5 }) === false && same((await g.presetRead(12)).fx, REC), 'copy to another slot includes the effects');
rxLog.length = 0; ok(await rejects(() => g.presetWrite(5, { ...p5, fx: REC.slice(1) })) && !rxLog.length, 'preset with damaged effects: nothing is written');

// ---- backup files ----
const list = []; for (let i = 0; i < 32; i++) list.push(await g.presetRead(i));
const file = makeBackup(list), back = parseBackup(file); ok(JSON.parse(file).version === 2 && same(back.presets, list) && back.withoutFx === 0, 'backup round trip, all 32 presets with effects');
const OLD_FILE = JSON.stringify({ format: 'OpenGE150-presets', version: 1, presets: list.map(({ fx, ...p }) => p) }, null, 1);      // exactly what the previous editor wrote
const old = parseBackup(OLD_FILE); ok(old.withoutFx === 32 && old.presets.every((p, i) => same(p.fx, fxDefaults()) && p.name === list[i].name && same(p.amp, list[i].amp)), 'old backup: presets as before, effects at their defaults');
await g.presetWrite(5, old.presets[5]); ok(same((await g.presetRead(5)).fx, fxDefaults()), 'old backup on a pedal with effects: old effects of the slot are gone, defaults written');
const mixed = JSON.parse(file); delete mixed.presets[3].fx; ok(parseBackup(JSON.stringify(mixed)).withoutFx === 1, 'single presets without effects are counted');
const mut = (f) => { const j = JSON.parse(file); f(j); try { parseBackup(JSON.stringify(j)); return false; } catch (e) { return e.message; } };
ok(/Preset 4 .*Delay/.test(mut((j) => { j.presets[3].fx.delay.p[0] = 5; })), 'damaged effects are refused with preset and block'); ok(mut((j) => { j.presets[0].amp.pop(); }) && mut((j) => { j.format = 'x'; }) && mut((j) => { delete j.presets[1].fx.mod; }), 'other damage refused');

// ---- looper, with a clock of our own ----
let now = 0; looper.clock = () => now; const L = (...x) => g.loop(...x);
let l = await L(); ok(l.ok && l.state === S.EMPTY && l.level === 80 && !l.undo && !l.redo, 'looper: empty, level 80');
ok(!(await L(LOOP.UNDO)).ok, 'undo on an empty looper: status 1'); l = await L(LOOP.STOP); ok(l.state === S.EMPTY, 'stop on empty stays empty');
l = await L(LOOP.MAIN); ok(l.ok && l.state === S.RECORD, 'main: empty -> recording'); now += 12300; l = await L(); ok(l.pos === 12.3 && l.len === 12.3, 'recording: position and length grow (12.3 s)');
l = await L(LOOP.MAIN); ok(l.state === S.PLAY && l.len === 12.3 && l.pos === 0, 'main: recording -> playing'); now += 14300; l = await L(); ok(Math.abs(l.pos - 2) < 1e-9 && l.len === 12.3, 'playing: position wraps around');
l = await L(LOOP.MAIN); ok(l.state === S.OVERDUB && l.undo, 'main: playing -> overdubbing'); l = await L(LOOP.MAIN); ok(l.state === S.PLAY && l.undo && !l.redo, 'main: overdubbing -> playing, undo possible');
l = await L(LOOP.UNDO); ok(l.ok && !l.undo && l.redo, 'undo -> redo possible'); l = await L(LOOP.UNDO); ok(l.undo && !l.redo, 'redo -> undo possible');
l = await L(LOOP.STOP); ok(l.state === S.STOPPED && l.len === 12.3, 'stop: playing -> stopped'); now += 5000; l = await L(LOOP.MAIN); ok(l.state === S.PLAY && l.pos === 0, 'main: stopped -> plays from the start');
await L(LOOP.MAIN); l = await L(LOOP.STOP); ok(l.state === S.STOPPED, 'stop: overdubbing -> stopped');
await g.presetSelect(1); l = await L(); ok(l.len === 12.3, 'the loop survives a preset change'); l = await L(LOOP.LEVEL, 0); ok(l.ok && l.level === 0 && l.state === S.STOPPED, 'level 0'); await L(LOOP.LEVEL, 100);
a = await g.request(0x1b, [5, 0, 101]); ok(a[5] === 1 && a[11] === 100, 'simulator: level 101 -> status 1, unchanged'); a = await g.request(0x1b, [6, 0, 0]); ok(a[5] === 1, 'simulator: action 6 -> status 1');
l = await L(LOOP.CLEAR); ok(l.state === S.EMPTY && l.len === 0 && !l.undo && !l.redo && l.level === 100, 'clear -> empty, level stays');
await L(LOOP.MAIN); now += 3000; l = await L(LOOP.STOP); ok(l.state === S.STOPPED && l.len === 3, 'stop while recording closes the loop'); await L(LOOP.CLEAR);
await L(LOOP.MAIN); now += 81000; l = await L(); ok(l.state === S.PLAY && l.len === 80 && l.pos === 1, '80 s: recording ends and plays (length 800 = 14 bit)'); await L(LOOP.CLEAR);
cfg.loopMem = false; l = await L(); ok(l.ok && l.state === S.NONE, 'memory test failed: state 0'); l = await L(LOOP.MAIN); ok(!l.ok && l.state === S.NONE, 'state 0: commands are refused'); await g.fxSet(0, 0, 1); ok((await g.fxGet())[0].on, 'state 0: effects still work'); cfg.loopMem = true;
ok(LOOP_TEXT.length === 6 && new Set(LOOP_TEXT.slice(1).map((x) => x.main)).size === 5, 'a label for the main button in every state');

// ---- older firmware ----
const everything = async (h) => { let n = 0; for (const f of [() => h.fxGet(), () => h.fxGet(3), () => h.fxSet(0, 0, 1), () => h.fxPut(3, REC), () => h.loop(), () => h.loop(LOOP.MAIN)]) n += await rejects(f); return n === 6; };
sim.simSetup({ version: [0, 24] }); cfg.newUi = false; g = await fresh();
ok(!g.hasFx && !news().length && await everything(g) && !news().length, 'UI v0.24: not even probed, no new command sent');
const o = await g.presetRead(2); ok(!('fx' in o), 'UI v0.24: presets are read without effects'); ok(await g.presetWrite(2, { ...o, fx: REC }) === true && !news().length, 'UI v0.24: writing reports that effects were left out'); ok(await g.presetWrite(2, { ...o, fx: fxDefaults() }) === false, 'defaults left out lose nothing');
await g.set(BLK.AMP, 0, 1); await g.setSetting(SET.INPUT_LEVEL, 20); ok(true, 'UI v0.24: everything else works');
sim.simSetup({ version: [0, 25] }); cfg.newUi = true; cfg.drumPatterns = 0; g = await fresh();
ok(!g.hasFx && !news().length && await everything(g) && !news().length, 'UI v0.25 with DSP before v0.5 (pattern count 0): nothing sent');
cfg.drumPatterns = 8; await g.settings(); ok(g.canProbeFx && await g.probeFx() && news().length === 1, 'the DSP was only starting: probed once as soon as it reports v0.5');
// says v0.25 and has drums, but does not know the new commands
for (const [mute, name] of [[false, 'answers 7F'], [true, 'does not answer']]) {
  cfg.newUi = false; cfg.mute = mute; g = new Ge150(); await g.connect(sim.simAccess()); rxLog.length = 0; g.drums = { patterns: 8 };
  await g.probeFx(); await g.probeFx(); ok(!g.hasFx && news().length === 1 && await everything(g) && news().length === 1, `firmware that ${name}: exactly one probe, no effects`); ok((await g.ping()).minor === 25, `firmware that ${name}: connection still works`);
}
Object.assign(cfg, { newUi: true, mute: false });
process.exit(fails ? 1 : 0);
