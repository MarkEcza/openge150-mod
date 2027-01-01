// Rauchtest der Editor-Oberflaeche ohne Browser: DOM-Attrappe, Demo-Modus (simuliertes Geraet) starten, Poll/Presets/Tabs/Chain durchlaufen.
// Faengt Laufzeitfehler wie unbekannte Variablen oder fehlende Element-IDs ab (kein Ersatz fuer einen Test im echten Browser).
import { readFileSync } from 'node:fs';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';
// Two runs at the same time: with the firmware versions of editor/firmware/, and (OLD_FW=1) as if it still held UI v0.24 and DSP v0.4
const OLD = !!process.env.OLD_FW, second = OLD ? null : new Promise((r) => spawn(process.execPath, [fileURLToPath(import.meta.url)], { env: { ...process.env, OLD_FW: '1' }, stdio: 'inherit' }).on('exit', (c) => r(c ?? 1)));
const site = JSON.parse(readFileSync(new URL('../firmware/manifest.json', import.meta.url))); if (OLD) { site.gd32.version = '0.24'; site.rt.version = '0.4'; }
const lacks = +site.gd32.version.split('.')[1] < 25 || +site.rt.version.split('.')[1] < 5;
const html = readFileSync(new URL('../index.html', import.meta.url), 'utf8');
const ids = new Set([...html.matchAll(/id="([^"]+)"/g)].map((m) => m[1]));
const errors = [], els = new Map();
const mk = (id) => {
  const store = { id, children: [], dataset: {}, style: { setProperty() {} }, on: {}, value: '', textContent: '', innerHTML: '', hidden: false, checked: false, className: '', files: [] };
  const cl = { _s: new Set(), add(c) { this._s.add(c); }, remove(c) { this._s.delete(c); }, toggle(c, f) { if (f === undefined ? !this._s.has(c) : f) this._s.add(c); else this._s.delete(c); }, contains(c) { return this._s.has(c); } };
  store.classList = cl;
  const fns = { append(...n) { store.children.push(...n); }, replaceChildren(...n) { store.children = n; }, addEventListener(ev, f) { (store.on[ev] ??= []).push(f); }, querySelector: () => mk('q'), querySelectorAll: () => [], click() {}, dispatchEvent() {}, setAttribute(k, v) { store['@' + k] = v; }, removeAttribute() {}, focus() {}, select() {}, scrollIntoView() {}, showModal() { store.open = true; }, close() { store.open = false; store.onclose?.(); }, appendChild(n) { store.children.push(n); }, remove() {} };
  return new Proxy(store, { get: (t, k) => (k in t ? t[k] : fns[k] ?? (k === 'options' ? [] : undefined)), set: (t, k, v) => { t[k] = v; return true; } });
};
globalThis.document = {
  getElementById: (id) => { if (!ids.has(id)) { errors.push('unknown id ' + id); } if (!els.has(id)) els.set(id, mk(id)); return els.get(id); },
  querySelectorAll: () => [], createElement: () => mk('new'), body: mk('body'), addEventListener() {},
};
globalThis.window = { addEventListener() {}, matchMedia: () => ({ matches: false }) };
globalThis.location = { hash: '', origin: 'http://x', pathname: '/', search: '', href: '' };
globalThis.history = { replaceState() {} };
const ls = new Map(); globalThis.localStorage = { getItem: (k) => ls.get(k) ?? null, setItem: (k, v) => ls.set(k, v) };
globalThis.sessionStorage = globalThis.localStorage;
globalThis.confirm = () => true; globalThis.prompt = () => 'Neu'; globalThis.Option = function (t, v) { return { text: t, value: v }; };
const origSI = globalThis.setInterval; const timers = [];
globalThis.setInterval = (f) => { timers.push(f); return 0; };
globalThis.fetch = async (u) => { try { const b = readFileSync(new URL('../' + u, import.meta.url)); return { ok: true, json: async () => (/manifest\.json$/.test(u) ? structuredClone(site) : JSON.parse(b)), arrayBuffer: async () => b.buffer.slice(b.byteOffset, b.byteOffset + b.length) }; } catch { return { ok: false }; } };
Object.defineProperty(globalThis, 'navigator', { configurable: true, value: { requestMIDIAccess: async () => { throw new Error('no midi'); } } });
process.on('unhandledRejection', (e) => errors.push('unhandled: ' + (e?.stack || e)));
const pause = (ms) => new Promise((r) => setTimeout(r, ms));
await import('../js/app.js');
els.get('offDemo').onclick();                       // Demo-Modus
const loaded = async () => { for (let i = 0; i < 200 && els.get('presetList').children.length < 32; i++) await pause(50); };
await pause(100); await loaded();
for (let i = 0; i < 12; i++) { for (const f of timers) await f(); await pause(30); }   // poll() mehrfach (Status + Einstellungen)
const connState = els.get('connState').textContent;
console.log('connState:', JSON.stringify(connState), '| Presets in Liste:', els.get('presetList').children.length, '| edName:', els.get('edName').textContent);
console.log('demoBanner hidden:', els.get('demoBanner').hidden, '| offlineScreen hidden:', els.get('offlineScreen').hidden, '| page-edit hidden:', els.get('page-edit').hidden);
els.get('tunBtn').onclick(); await pause(50); for (let i = 0; i < 8; i++) { for (const f of timers) await f(); await pause(20); }
console.log('Tuner-Note:', els.get('tunNote').textContent, '|', els.get('tunHz').textContent);
const failed = [], check = (c, m) => { console.log((c ? 'ok   ' : 'FAIL ') + m); if (!c) failed.push(m); };
const run = async (n) => { for (let i = 0; i < n; i++) { for (const f of timers) await f(); await pause(5); } }, $ = (id) => els.get(id) ?? document.getElementById(id);
const fire = (id, ev, x = {}) => { for (const f of $(id).on[ev] ?? []) f({ button: 0, timeStamp: Date.now(), preventDefault() {}, ...x }); };
const rowAt = (i) => $('presetList').children.find((li) => +li.dataset.i === i);
const okDialog = () => { $('askForm').onsubmit(); $('ask').close(); };
els.get('tunBtn').onclick(); await run(6);
const sim = await import('../js/sim.js');
// effects
check(!$('nFx3').hidden && !$('nLoop').hidden && !$('nDrum').hidden && $('missing').hidden, 'demo: effects, looper and drums are shown');
check($('nFx1V').textContent === 'Overdrive' && $('nFx1').classList.contains('on') && !$('nFx0').classList.contains('on'), 'effect blocks show type and on/off of the preset');
$('xOn3').checked = true; fire('xOn3', 'change'); $('xType3').children[2].onclick(); fire('delayTap', 'pointerdown', { timeStamp: 1000 }); fire('delayTap', 'pointerdown', { timeStamp: 1333 }); await run(12);
check(sim.cfg.fx.slice(18, 22).join() === '1,2,2,77', 'delay: on, Ping Pong and tapped 333 ms reach the device'); check(!$('edDirty').hidden, 'preset is marked as unsaved');
$('edSave').onclick(); await run(8); check(sim.presetMem[1].fx.slice(18, 22).join() === '1,2,2,77' && $('edDirty').hidden, 'Save stores the effects in the preset');
$('presetNext').onclick(); await run(8); check(sim.cfg.cur === 2 && !$('nFx3').classList.contains('on'), 'next preset: its own effects are shown');
// undo, compare, random effects, library, swapping. settle: until the simulated pedal has got nothing new for a while
const settle = async () => { for (let n = -1, i = 0; i < 100 && n !== sim.rxLog.filter((m) => m[0] === 0x10 || m[0] === 0x19 || m[0] >= 0x12 && m[0] <= 0x15).length; i++) { n = sim.rxLog.filter((m) => m[0] === 0x10 || m[0] === 0x19 || m[0] >= 0x12 && m[0] <= 0x15).length; await pause(60); } await run(8); };
$('presetPrev').onclick(); await run(8); const fxNow = () => sim.cfg.fx.join(), mine0 = fxNow(); await pause(700); await run(2);
$('xType0').children[7].onclick(); await run(8); const mine1 = fxNow(); check(mine1 !== mine0 && !$('undo').disabled && !$('edDirty').hidden, 'a change can be undone');
$('compare').onclick(); await settle(); check(fxNow() === mine0 && $('compare').textContent === 'Back to mine', 'compare: the stored sound plays'); $('compare').onclick(); await settle(); check(fxNow() === mine1, 'compare: back to the own sound');
$('undo').onclick(); await settle(); check(fxNow() === mine0 && !$('redo').disabled, 'undo'); $('redo').onclick(); await settle(); check(fxNow() === mine1, 'redo');
const ampWas = sim.dev.amp.p.join(); $('surprise').onclick(); await settle(); check(fxNow() !== mine1 && sim.dev.amp.p.join() === ampWas, 'surprise: other effects, same amp'); $('undo').onclick(); await settle(); check(fxNow() === mine1, 'surprise: undone');
$('tabLib').onclick(); for (let i = 0; i < 100 && $('libList').children.length < 60; i++) await pause(20); const memWas = JSON.stringify(sim.presetMem), rows = $('libList').children; check(rows.length > 60, `library: ${rows.length} rows`);
rows[2].children[0].onclick(); await settle(); check(!$('tryBar').hidden && $('tryName').textContent === rows[2].children[0].children[0].textContent && sim.dev.amp.on === 0 && JSON.stringify(sim.presetMem) === memWas, 'library: a sound plays, nothing is stored');
$('tryBack').onclick(); await settle(); check(fxNow() === mine1 && $('tryBar').hidden && sim.dev.amp.on === 1, 'library: back to the sound before');
rows[1].children[0].onclick(); await settle(); const libName = $('tryName').textContent; $('tryKeep').onclick(); await pause(20); check($('ask').open && JSON.stringify(sim.presetMem) === memWas, 'library: Keep asks first'); okDialog(); await settle(); check(sim.presetMem[1].name.trim() === libName && $('tryBar').hidden && $('edDirty').hidden, 'library: kept in the preset');
$('tabPedal').onclick(); const two = [sim.presetMem[3].name, sim.presetMem[4].name], key = { key: 'ArrowDown', altKey: true, preventDefault() {} }; rowAt(3).children[0].onkeydown(key); await pause(100); await run(4); check(sim.presetMem[3].name === two[1] && sim.presetMem[4].name === two[0], 'presets swapped'); $('toastBtn').onclick(); await pause(100); await run(4); check(sim.presetMem[3].name === two[0], 'swap undone');
$('presetNext').onclick(); await run(8);
// groups of presets, FX only. calm: until the simulated pedal is asked nothing more
{ const calm = async () => { const asked = () => sim.rxLog.filter((m) => [0x04, 0x10, 0x12, 0x13, 0x14, 0x15, 0x17, 0x18, 0x19, 0x1c, 0x1d].includes(m[0])).length; for (let n = -1; n !== asked();) { n = asked(); await pause(60); } await run(4); };
  const heads = () => $('presetList').children.filter((li) => li.dataset.g !== undefined).map((li) => li.children[0].children.map((x) => x.textContent).slice(1).join(' ')), typed = async (v) => { await pause(20); $('askInput').value = v; okDialog(); await calm(); };
  check(heads().join() === 'My presets 32,Song X 3' && /61 of 96/.test($('freeInfo').textContent) && !$('edGroup').hidden, 'groups: headings with their number, free places: ' + heads());
  const at = sim.cfg.cur; rowAt(32).children[0].onclick(); await calm(); check(sim.cfg.cur === 32 && $('edGroup').value === '1', 'groups: preset 33 plays, its group is shown');
  $('presetNext').onclick(); await calm(); $('presetNext').onclick(); await calm(); $('presetNext').onclick(); await calm(); check(sim.cfg.cur === 32, 'groups: next stays in the group, round and round');
  $('groupNew').onclick(); await typed('Fuzz & more, a long name'); check(sim.groups.names[2] === 'Fuzz & more, a l' && heads().length === 3, 'groups: a new one, its name fits the pedal');
  $('edGroup').value = '2'; $('edGroup').onchange(); await calm(); check(sim.groups.of[32] === 2 && heads().join().includes('Song X 2'), 'groups: preset moved'); $('toastBtn').onclick(); await calm(); check(sim.groups.of[32] === 1, 'groups: move undone');
  $('edSaveNew').onclick(); await typed('Second verse'); check(sim.cfg.cur === 35 && sim.groups.of[35] === 1 && sim.presetMem[35].name.trim() === 'Second verse' && $('edDirty').hidden, 'save as new: first free place, same group');
  $('edGroup').value = 'free'; $('edGroup').onchange(); await pause(20); okDialog(); await calm(); check(sim.groups.of[35] === 127 && sim.cfg.cur !== 35, 'remove from the pedal: the place is free, another preset plays'); $('toastBtn').onclick(); await calm(); check(sim.groups.of[35] === 1, 'and back');
  const drop = (from, li, kind = 'text/x-preset') => { for (const f of li.on.drop) f({ preventDefault() {}, dataTransfer: { types: [kind], getData: (k) => (k === kind ? String(from) : '') } }); }, head = (g) => $('presetList').children.find((li) => li.dataset.g === String(g));
  drop(33, head(2)); await calm(); check(sim.groups.of[33] === 2, 'dropped on a heading: moved'); drop(2, head(1), 'text/x-group'); await calm(); check(sim.groups.names[1].startsWith('Fuzz') && sim.groups.names[2] === 'Song X' && sim.groups.of[33] === 1 && sim.groups.of[34] === 2, 'a heading dropped on another one: order of the groups swapped');
  head(1).children[0].onclick(); check(!rowAt(33) && !!rowAt(34), 'a group folds up'); head(1).children[0].onclick(); head(1).children[1].onclick(); await typed('Fuzz'); check(sim.groups.names[1] === 'Fuzz', 'group renamed');
  $('tabLib').onclick(); await pause(50); const lib = $('libList').children.filter((li) => li.className === 'group'), arps = lib.find((li) => li.children[0].textContent === 'Arpeggios'); check(!!arps && lib.length >= 10, `library: ${lib.length} groups`); arps.children[1].onclick(); await pause(20); okDialog(); await calm();
  const g = sim.groups.names.indexOf('Arpeggios'), got = sim.groups.of.flatMap((x, i) => (x === g ? [i] : [])); check(g > 0 && got.length === 8 && got.every((i) => i > 35) && sim.presetMem[got[0]].name.trim() === 'Night Drive' && !$('presetList').hidden, 'library: a whole group is on the pedal, in free places');
  let saved = ''; const oldBlob = globalThis.Blob; globalThis.Blob = class extends oldBlob { constructor(x, o) { super(x, o); saved = x[0]; } }; $('presetExport').onclick(); await calm(); globalThis.Blob = oldBlob; const copy = JSON.stringify([sim.groups, sim.presetMem.map((p, i) => (sim.groups.of[i] < 16 ? p : 0))]);
  head(g).children[2].onclick(); await pause(20); okDialog(); await calm(); check(!sim.groups.names.includes('Arpeggios') && !sim.groups.of.includes(g), 'group removed with its presets'); await nameTest(saved, copy);
  async function nameTest(text, was) { $('filePresets').onchange({ target: { files: [{ text: async () => text }] } }); await pause(30); okDialog(); await calm(); const fix = (t) => { const [gs, mem] = JSON.parse(t), order = gs.names.filter(Boolean); return JSON.stringify([order, gs.of.map((x) => gs.names[x] ?? ''), mem]); }; const now = JSON.stringify([sim.groups, sim.presetMem.map((p, i) => (sim.groups.of[i] < 16 ? p : 0))]); check(fix(now) === fix(was), 'copy of all presets and groups loaded: everything as before'); }
  $('fxOnly').onclick(); await calm(); check((sim.cfg.flags & 32) && $('fxOnly')['@aria-pressed'] === 'true' && $('nAmp').classList.contains('muted') && $('edDirty').hidden, 'FX only: on, the preset is not changed'); await pause(1500); await run(8); $('fxOnly').onclick(); await calm(); check(!(sim.cfg.flags & 32) && !$('nAmp').classList.contains('muted'), 'FX only: off');
  sim.groups.names = ['My presets', 'Song X', ...Array(14).fill('')]; sim.groups.of = sim.groups.of.map((_, i) => (i < 32 ? 0 : i < 35 ? 1 : 127)); $('offDemo').onclick(); await pause(300); for (let i = 0; i < 80 && !rowAt(34); i++) await pause(50); await calm(); rowAt(at).children[0].onclick(); await calm(); }
// drums, looper
$('drumBtn').onclick(); $('drumPats').children[4].onclick(); $('drumBpm').value = '999'; fire('drumBpm', 'change'); await pause(200); await run(6);
check(sim.cfg.drum.on === 1 && sim.cfg.drum.pattern === 4 && sim.cfg.drum.bpm === 240 && /Set to 240/.test($('drumBpmHint').textContent) && $('drumBtnText').textContent === 'Stop', 'drums: start, pattern, tempo limited to 240'); $('drumBtn').onclick();
$('loopMain').onclick(); await pause(150); await run(3); check(sim.looper.state === 2 && $('loopMain').textContent === 'Close loop and play' && $('loopState').textContent === 'Recording', 'looper: records, button names the next step');
$('loopMain').onclick(); await pause(30); $('loopClear').onclick(); await pause(10); check(sim.looper.state === 3 && $('ask').open, 'looper: Clear asks first'); $('ask').close(); await pause(20); check(sim.looper.state === 3, 'looper: Cancel keeps the loop');
$('loopClear').onclick(); await pause(10); okDialog(); await pause(20); check(sim.looper.state === 1 && $('loopState').textContent === 'Empty', 'looper: cleared after the question');
sim.cfg.loopMem = false; $('loopStop').onclick(); await pause(20); check(!$('loopNa').hidden && $('loopBox').hidden, 'looper: state 0 is explained'); sim.cfg.loopMem = true;
// backup without effects, damaged backup
const file = (o) => ({ text: async () => JSON.stringify(o) }), old = Array.from({ length: 32 }, (_, i) => ({ name: 'Old ' + i, ampOn: true, model: 0, cabOn: true, ir: 0, nsOn: false, amp: [50, 50, 50, 50, 50, 80], gate: [40, 35, 60], eqOff: false, pedalIn: false, pedalOn: false, cabR: 0 }));
const load = async (o) => { $('filePresets').onchange({ target: { files: [file(o)] } }); await pause(20); if ($('ask').open) okDialog(); await pause(50); await loaded(); for (let i = 0; i < 100 && !/loaded|damaged|stopped/.test($('logLast').textContent); i++) await pause(50); await pause(1500); await run(3); };
await load({ format: 'OpenGE150-presets', version: 1, presets: [...old.slice(0, 5), { name: 'x' }] }); check(sim.presetMem[0].name.trim() !== 'Old 0', 'damaged backup: nothing is written');
await load({ format: 'OpenGE150-presets', version: 1, presets: old }); const said = JSON.stringify($('notice').children[0].children.map((c) => [c.textContent, c.children.map((x) => x.textContent)]));
check(sim.presetMem[31].name.trim() === 'Old 31' && /no effect settings/.test(said) && $('presetList').children.filter((li) => li.dataset.i !== undefined).length === 35, 'old backup: loaded, message about effects at their defaults');
// installer with the simulated update mode
const wz = (id, v = true) => { $(id).checked = v; fire(id, 'change'); };
await run(1); check($('updInst').disabled && $('wzn-ready').disabled && $('updVer').textContent.includes(`v${site.gd32.version} and DSP firmware v${site.rt.version}.`) && /no effects, no looper and no drums/.test($('updVer').textContent) === lacks, 'installer: locked, versions from the manifest, says what they lack');
wz('wzModel'); wz('wzRisk'); wz('wzZip'); check($('wzn-ready').disabled && $('wzh-mode').disabled, 'installer: no way on without a normal start');
wz('wzNormOk'); $('wzn-ready').onclick(); $('updConnect').onclick(); await pause(50); check(!$('updInst').disabled && !$('wzb-write').hidden, 'installer: update mode connected, install possible');
$('updInst').onclick(); await pause(100); check($('ask').open && !$('ask').hidden && JSON.stringify($('askText').children.map((c) => c.textContent)).includes(`UI v${site.gd32.version}, DSP v${site.rt.version}`), 'installer: the question before writing is still there'); $('ask').close(); await pause(20); check(!$('updInst').disabled, 'installer: Cancel writes nothing');
$('updInst').onclick(); await pause(100); okDialog(); await pause(50); check(/Erasing/.test($('updInstText').textContent) && $('updInst').disabled && $('updConnect').disabled, 'installer: erasing is explained, buttons locked');
for (let i = 0; i < 300 && $('wzb-finish').hidden; i++) await pause(100);
check(!$('wzb-finish').hidden && $('updInst').disabled, 'installer: finished, needs a new power-up for another update');
// older firmware
const reconnect = async (cfg, version) => { Object.assign(sim.cfg, cfg); $('offDemo').onclick(); sim.rxLog.length = 0; await pause(100); sim.simSetup({ version }); await loaded(); await run(12); };
for (const [cfg, name, re] of [[{ newUi: false, drumPatterns: 8 }, 'UI before v0.25', /UI firmware v0\.25/], [{ newUi: true, drumPatterns: 0 }, 'DSP before v0.5', /DSP firmware is older/]]) {
  await reconnect(cfg, [0, 25]); const sent = sim.rxLog.filter((m) => m[0] >= 0x18 && m[0] <= 0x1b || m[0] === 0x17 && m[1] >= 12).length;
  check($('nFx0').hidden && $('nLoop').hidden && $('nDrum').hidden && re.test($('missing').textContent) && (lacks ? /does not have them either/ : /This page offers UI v/).test($('missing').textContent), `${name}: blocks hidden, reason given`); check(sent === 0, `${name}: ${sent} new commands sent`);
}
// several files at once: the list follows the names, whatever order the browser hands them over in (presets refer to positions)
const wavs = ['12-flat-no-cab', '02-open-2x12', '10-custom-4x12', '01-combo-1x12'].map((n) => { const b = readFileSync(new URL('../../sounds/cabs/6-flat-no-cab.wav', import.meta.url)); return { name: n.replace(/^0/, '') + '.wav', arrayBuffer: async () => b.buffer.slice(b.byteOffset, b.byteOffset + b.length) }; });
ls.clear(); $('fileIr').onchange({ target: { files: wavs } }); await pause(200);
check(/"1-combo-1x12".*"2-open-2x12".*"10-custom-4x12".*"12-flat-no-cab"/.test([...ls.values()].join()), 'files added together are sorted by name, 2 before 10');
let bad = [...failed, ...errors.filter((e, i) => errors.indexOf(e) === i)];
if (!els.get('presetList').children.length) bad.push('preset list empty');
if (connState !== 'Demo') bad.push('not connected: ' + connState);      // the chip says Demo now instead of Connected
console.log(bad.length ? 'FEHLER:\n' + bad.join('\n') : `ok   UI-Rauchtest (UI v${site.gd32.version}, DSP v${site.rt.version})`);
process.exit(bad.length || await second ? 1 : 0);
