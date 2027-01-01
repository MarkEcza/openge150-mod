import { Ge150, BLK, SET, NotFoundError } from './midi.js';
import { parseNam } from './nam.js';
import { readWav, prepareIr } from './wav.js';
import { buildPack, MAX_PROFILES, PACK_ADDR, USER_END } from './pack.js';
import * as t3k from './tone3000.js';
import { initInstaller } from './installer.js';
import { initEffects, initLooper, initDrums, tiles } from './panels.js';
import { initControls, draw as put, pad } from './controls.js';
import { cabFace, eqBand, eqScope, eqValue, EQ_BANDS, gateScope, gateValue, svg } from './scope.js';
import { History, blocksOn, changes, fitSound, kinds, soundOf, surprise } from './sound.js';
import { makeBackup, parseBackup } from './backup.js';
import * as grp from './groups.js';
import { browserSupport, midiNotFoundHelp, midiBlockedHelp, olderThan } from './support.js';
import { ask } from './dialog.js';

const $ = (id) => document.getElementById(id);
const dev = new Ge150();
const support = browserSupport(navigator, globalThis.isSecureContext !== false);
let st = null, busy = false, namesKey = '', uploading = false, demo = false, siteFw = null;
const fwVer = () => (dev.version ? `${dev.version.major}.${dev.version.minor}` : '?');
const lastEdit = {};                                                  // control id -> time of the last edit
const fresh = (id) => Date.now() - (lastEdit[id] || 0) <= 800, touch = (id) => { lastEdit[id] = Date.now(); if (SOUND_ID.test(id)) soundEdited(id); };
const SOUND_ID = /^(x\w*\d|[ag]\d|ampOn|gateOn|eqOn|cabR|pedalOn|pedalTgt|model|ir)$/;     // controls that belong to the sound of a preset, for undo

// ---------- Messages ----------
function log(msg) {
  const el = $('log'), t = new Date().toLocaleTimeString();
  el.textContent += `${t}  ${msg}\n`;
  if (el.textContent.length > 20000) el.textContent = el.textContent.slice(-12000);
  el.scrollTop = el.scrollHeight; $('logLast').textContent = msg;
}
const mk = (tag, text = '', cls = '') => { const e = document.createElement(tag); e.textContent = text; e.className = cls; return e; };
/** Text of a live region, changed only when it differs, so that screen readers do not repeat it with every poll. */
const say = (id, text) => { if ($(id).textContent !== text) $(id).textContent = text; };
/** Message above the page. kind: error, warn or info. steps: what to try next, action: { label, run } for a button. An empty msg removes it. */
function notice(msg, kind = 'error', { steps = [], action = null } = {}) {
  const n = $('notice'), body = mk('div');
  n.hidden = !msg; n.className = kind;
  if (!msg) return n.replaceChildren();
  body.append(mk('p', msg));
  if (steps.length) { const ul = mk('ul'); ul.append(...steps.map((t) => mk('li', t))); body.append(ul); }
  if (action) { const b = mk('button', action.label, 'small-btn'); b.onclick = () => { notice(''); action.run(); }; body.append(b); }
  const x = mk('button', '\u00d7', 'close'); x.setAttribute('aria-label', 'Close message'); x.onclick = () => notice('');
  n.replaceChildren(body, x);
  log((kind === 'error' ? 'ERROR: ' : '') + msg.split('\n')[0]);
}
const fail = (e) => { console.error(e); notice(e.message || String(e)); };
/** Help from support.js, with a button to the other way of connecting where that is the likely cause. */
function showHelp({ text, steps, action }) {
  notice(text, 'error', { steps, action: { installer: { label: 'Set up my GE150', run: () => openTab('firmware') }, edit: { label: 'Connect to edit sounds', run: () => connect() } }[action] ?? null });
}

// ---------- Library (stored in this browser) ----------
const b64 = (u8) => btoa(String.fromCharCode(...u8));
const unb64 = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
let lib = { models: [], irs: [] };
try { lib = JSON.parse(localStorage.getItem('ge150_lib')) || lib; } catch { /* empty */ }
const saveLib = () => { try { localStorage.setItem('ge150_lib', JSON.stringify(lib)); } catch { notice('The library could not be saved in the browser (storage full?)'); } };

function addModel(m) {
  if (lib.models.length >= MAX_PROFILES) throw new Error(`The library holds at most ${MAX_PROFILES} models`);
  lib.models.push({ name: m.name.slice(0, 39), w: b64(new Uint8Array(m.weights.buffer)), trimDb: m.trimDb, loud: m.loudness });
}
function addIr(name, ir) {
  if (lib.irs.length >= MAX_PROFILES) throw new Error(`The library holds at most ${MAX_PROFILES} IRs`);
  lib.irs.push({ name: name.slice(0, 39), t: b64(new Uint8Array(ir.taps.buffer)), norm: ir.norm });
}

function renderLib() {
  const row = (kind, i, name, info, n) => {
    const li = mk('li'), btn = (text, label, off, run) => { const b = mk('button', text); b.setAttribute('aria-label', `${label} ${name}`); b.title = label; b.disabled = off; b.onclick = run; return b; };
    const arr = lib[kind], done = () => { saveLib(); renderLib(); }, swap = (k) => () => { [arr[i], arr[k]] = [arr[k], arr[i]]; done(); };
    const rename = async () => {
      const nn = await ask({ title: kind === 'models' ? 'Rename model' : 'Rename IR', text: 'Up to 39 characters. The pedal shows fewer.', ok: 'Rename', input: { value: name, max: 39 } });
      if (nn?.trim()) { arr[i].name = nn.trim(); done(); }
    };
    const remove = () => { const [x] = arr.splice(i, 1); done(); notice(`"${name}" removed from the library.`, 'info', { action: { label: 'Undo', run: () => { arr.splice(i, 0, x); done(); } } }); };
    li.append(mk('span', String(i + 1), 'num'), mk('span', name, 'n'), mk('small', info), btn('\u2191', 'Move up', i === 0, swap(i - 1)), btn('\u2193', 'Move down', i === n - 1, swap(i + 1)), btn('Rename', 'Rename', false, rename), btn('\u00d7', 'Remove', false, remove));
    return li;
  };
  for (const [kind, ul, cnt] of [['models', $('listModels'), $('cntModels')], ['irs', $('listIrs'), $('cntIrs')]]) {
    ul.replaceChildren(...lib[kind].map((x, i) => row(kind, i, x.name, kind === 'models' ? `${x.trimDb >= 0 ? '+' : ''}${x.trimDb.toFixed(1)} dB` : '', lib[kind].length)));
    if (!lib[kind].length) ul.append(mk('li', kind === 'models' ? 'No models yet. Add a .nam file, or the demo.' : 'No IRs yet. Add a .wav file, or the demo.', 'empty'));
    cnt.textContent = `${lib[kind].length} of ${MAX_PROFILES}`;
  }
  let size = 0;
  try { size = currentPack().length; } catch { /* too large */ }
  $('packInfo').textContent = !lib.models.length ? 'Add at least one model first.' : `${(size / 1024).toFixed(0)} of ${((USER_END - PACK_ADDR) / 1024).toFixed(0)} KB used.${dev.connected ? '' : ' Connect the pedal to upload.'}`;
  showOnPedal();
  $('btnUpload').disabled = !dev.connected || uploading || !lib.models.length;
}

function currentPack() {
  const models = lib.models.map((m) => ({ name: m.name, weights: new Float32Array(unb64(m.w).buffer), trimDb: m.trimDb }));
  const irs = lib.irs.map((r) => ({ name: r.name, taps: new Float32Array(unb64(r.t).buffer), norm: r.norm }));
  return buildPack(models, irs);
}

async function addNamText(text, name) { addModel(parseNam(text, name)); }
async function addFiles(files) {
  const errs = [];
  // by name (2 before 10): presets refer to positions, and the browser hands files over in no fixed order
  for (const f of [...files].sort((a, b) => a.name.localeCompare(b.name, 'en', { numeric: true }))) {
    try {
      if (/\.(nam|json)$/i.test(f.name)) await addNamText(await f.text(), f.name.replace(/\.nam$/i, ''));
      else addIr(f.name.replace(/\.wav$/i, ''), prepareIr(readWav(await f.arrayBuffer())));
    } catch (e) { errs.push(`${f.name}: ${e.message}`); }
  }
  saveLib(); renderLib();
  notice(errs.length ? 'Not added:' : '', 'error', { steps: errs });
}

async function loadDemo() {
  try {
    // hosted site: demo/ next to index.html; from the project folder (editor/): ../demo/
    const base = (await fetch('demo/A2.nam', { method: 'HEAD' }).catch(() => null))?.ok ? 'demo/' : '../demo/';
    const [nam, wav] = await Promise.all([fetch(base + 'A2.nam').then((r) => { if (!r.ok) throw new Error('demo/A2.nam not found (start the editor from the project folder)'); return r.text(); }), fetch(base + 'demo_cab.wav').then((r) => r.arrayBuffer())]);
    await addNamText(nam, 'NAM A2 Demo');
    addIr('Demo Cab', prepareIr(readWav(wav)));
    saveLib(); renderLib(); notice('Demo model and cab added to the library.', 'info');
  } catch (e) { fail(e); }
}

// ---------- Settings display ----------
const dB = (v, lo, span) => `${lo + Math.floor((v * span) / 100)}dB`;
// The six knobs of the device display: same order, names and values (GD32 main.c: knob_lbl, draw_knob_ex)
const KNOBS = [
  { id: 'a0', blk: BLK.AMP, par: 0, label: 'Gain', sw: 'ampOn', def: 50, fmt: String, tip: (v) => `${((v / 100 - 0.5) * 40).toFixed(1)} dB` },
  { id: 'g0', blk: BLK.NS, par: 0, label: 'Gate', sw: 'gateOn', def: 42, fmt: (v) => dB(v, -80, 60), tip: () => 'Noise gate threshold' },
  ...['Bass', 'Mid', 'Treb'].map((label, i) => ({ id: `a${i + 1}`, blk: BLK.AMP, par: i + 1, label, sw: 'eqOn', def: 50, fmt: String, tip: (v) => `${((v / 100 - 0.5) * 24).toFixed(1)} dB` })),
  { id: 'a5', blk: BLK.AMP, par: 5, label: 'Level', sw: null, def: 80, fmt: (v) => dB(v, -36, 36), tip: () => 'Level of this preset' },
];
// Stored in the preset, but without a knob on the device
const EXTRA_AMP = [{ id: 'a4', blk: BLK.AMP, par: 4, label: 'Presence', def: 50, fmt: (v) => `${((v / 100 - 0.5) * 24).toFixed(0)} dB` }];
const EXTRA_GATE = [{ id: 'g1', blk: BLK.NS, par: 1, label: 'Release', def: 35, fmt: (v) => `${(20 + 4.8 * v).toFixed(0)} ms` }, { id: 'g2', blk: BLK.NS, par: 2, label: 'Depth', def: 60, fmt: (v) => `${(10 + 0.7 * v).toFixed(0)} dB` }];
const { knob, ctl } = initControls({ touch });                         // ctl: id -> { value(), show(v), on(bool), label(text), turn(v), nudge(d) }
const setKnob = (id, v) => { if (!fresh(id)) ctl[id]?.show(v); };
const knobStates = () => { for (const c of KNOBS) ctl[c.id].on(!c.sw || $(c.sw).checked); ctl.a4.on($('eqOn').checked); for (const id of ['g1', 'g2']) ctl[id].on($('gateOn').checked); };      // grey while the block is off, like on the device

function bindToggle(id, blk) { $(id).addEventListener('change', () => { touch(id); dev.set(blk, 0, $(id).checked ? 1 : 0).catch(fail); }); }
function setToggle(id, v) { if (!fresh(id)) $(id).checked = v; }

/** Front of an amp head: six different grilles, so that neighbours in the list look different */
const ampFace = (i) => { const k = i % 6, l = []; for (let n = 0; n < 9; n++) l.push(k === 1 ? `M${40 + 40 * n} 58V128` : k === 2 ? `M30 ${60 + 9 * n}H370` : k === 3 ? `M${10 + 40 * n} 128L${50 + 40 * n} 58` : k === 4 ? `M${40 + 40 * n} 58L${20 + 40 * n} 93L${40 + 40 * n} 128` : k === 5 && n % 2 ? `M30 ${60 + 9 * n}H370` : `M30 ${64 + 7 * n}H370`); return `<rect class="sf" x="20" y="14" width="360" height="122" rx="10"/><rect class="sg" x="20" y="14" width="360" height="122" rx="10"/><path class="sg" d="${l.join('')}"/>${[0, 1, 2, 3, 4].map((n) => `<circle class="sd" cx="${70 + 65 * n}" cy="36" r="8"/>`).join('')}`; };
const markPick = (host, cur) => [...host.children].forEach((b, i) => b.setAttribute('aria-pressed', String(i === cur)));
let names = { models: [], irs: [] };                                  // on the pedal
function pickModel(i) { if (!names.models[i]) return; touch('model'); if (st) { st.ampType = i; showChain(st); } markPick($('modelList'), i); dev.set(BLK.AMP, 1, i).catch(fail); }
function pickIr(i) { if (!names.irs[i]) return; touch('ir'); if (st) { st.cabType = i; showChain(st); } markPick($('irList'), i); dev.set(BLK.CAB, 1, i).catch(fail); }
async function refreshNames(s) {
  const key = `${s.nAmp}/${s.nCab}`;
  if (key === namesKey) return;
  const get = async (kind, n) => { const a = []; for (let i = 0; i < n; i++) a.push(await dev.name(kind, i)); return a; };
  names = { models: await get(0, s.nAmp), irs: await get(1, s.nCab) }; namesKey = key;
  tiles(mk, $('modelList'), names.models.map((name, i) => ({ name, art: ampFace(i), keep: true })), 'No model on the pedal. The guitar passes through without an amp.', pickModel);
  tiles(mk, $('irList'), names.irs.map((name) => ({ name, art: cabFace(name), keep: true })), 'No impulse response on the pedal.', pickIr);
  $('cabR').replaceChildren(new Option('Same as left', '0'), ...names.irs.map((n, i) => new Option(`${i + 1}. ${n}`, String(i + 1))));
  showOnPedal();
}
function showOnPedal() {
  $('onPedal').hidden = !dev.connected || !namesKey;
  for (const [id, list] of [['devModels', names.models], ['devIrs', names.irs]]) $(id).replaceChildren(...(list.length ? list.map((n) => mk('li', n)) : [mk('li', 'None', 'empty')]));
}

// ---------- Device settings, tuner ----------
const NOTES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
let tunerOn = false, pollTick = 0, readAll = false;
const showHiss = () => { const s = +$('hiss').value, t = +$('hissThr').value; $('hissV').textContent = s ? `${s} %` : 'off'; $('hissThrV').textContent = `${t > 0 ? '+' : ''}${t} dB`; };
const showInLevel = () => { const v = +$('inLevel').value, t = `${v > 0 ? '+' : ''}${v} dB`; $('inLevelV').textContent = $('inLevelEcho').textContent = t; $('nInV').textContent = v ? `Level ${t}` : 'Guitar'; };
function showTunerState(on) {
  tunerOn = on;
  $('tunBtn').textContent = on ? 'Stop tuner' : 'Start tuner'; $('tunBox').hidden = !on;
  $('tunerDot').hidden = !on; $('tunerBar').hidden = !on || curTab === 'tuner'; drumUi.sync();
}
const setTuner = (on) => dev.setSetting(SET.TUNER, on ? 1 : 0).catch(() => notice(on ? 'The pedal did not start the tuner. Close open menus on the pedal (SYSTEM, name editor or model list) and try again.' : 'The pedal did not stop the tuner. Press any key on the pedal.'));
function showSettings(g) {
  setToggle('eqOn', g.eqOn); setToggle('midiSend', !g.midiSendOff); setToggle('midiRecv', !g.midiRecvOff); setToggle('midiCc', !g.midiCcOff); setToggle('bigDisplay', g.bigDisplay);
  if (!fresh('cabR')) $('cabR').value = String(g.cabR);
  if (!fresh('pedalTgt')) $('pedalTgt').value = g.pedalIn ? '1' : '0';
  if (!fresh('midiCh')) $('midiCh').value = String(g.midiCh);
  $('inLevel').disabled = g.inputLevel === null;
  if (g.inputLevel === null) $('inLevelV').textContent = $('inLevelEcho').textContent = 'needs UI firmware v0.24';
  else if (!fresh('inLevel')) { $('inLevel').value = String(g.inputLevel); showInLevel(); }
  for (const id of ['hiss', 'hissThr']) $(id).disabled = !g.hiss;
  if (!g.hiss) $('hissV').textContent = $('hissThrV').textContent = 'needs an update'; else { if (!fresh('hiss')) $('hiss').value = String(g.hiss.strength); if (!fresh('hissThr')) $('hissThr').value = String(g.hiss.threshold); showHiss(); }
  showFxOnly(g.fxOnly);
  if (st) showChain(st);
  showTunerState(g.view === 2);
  showFeatures();
  if (tunerOn) {
    const note = $('tunNote'), needle = $('tunNeedle');
    if (g.tuner && g.tuner.hz >= 16.4) {
      const n = Math.round(12 * Math.log2(g.tuner.hz / 440) + 57), ref = 440 * 2 ** ((n - 57) / 12), cents = 1200 * Math.log2(g.tuner.hz / ref);
      note.textContent = `${NOTES[((n % 12) + 12) % 12]}${Math.floor(n / 12)}`; note.className = Math.abs(cents) <= 4 ? 'ok' : '';
      needle.style.left = `${50 + Math.max(-50, Math.min(50, cents))}%`; needle.className = Math.abs(cents) <= 4 ? 'ok' : '';
      $('tunHz').textContent = `${g.tuner.hz.toFixed(1)} Hz · ${cents >= 0 ? '+' : ''}${cents.toFixed(1)} cents`;
    } else { note.textContent = '--'; note.className = ''; needle.style.left = '50%'; $('tunHz').textContent = ''; }
  }
}

/** Effects, looper and drums need UI firmware v0.25 and DSP firmware v0.5. Without them their blocks are hidden and the reason is shown. */
function showFeatures() {
  const d = dev.drums, drums = !!d?.patterns, fx = dev.hasFx;
  for (const b of [0, 1, 2, 3, 4]) { $('nFx' + b).hidden = !fx; if (!fx) $('panel-x' + b).hidden = true; }
  $('nLoop').hidden = !fx; $('nDrum').hidden = !drums; if (!fx) $('panel-loop').hidden = true; if (!drums) $('panel-drums').hidden = true;
  $('chain').classList.toggle('basic', !fx && !drums);
  if (selBlock && $(BLOCKS[selBlock]).hidden) selectBlock('amp');
  if (drums) drumUi.show(d); else drumUi.forget();
  if (!fx) { fxUi.forget(); loopUi.forget(); }
  let why = '';
  if (!d) why = `Effects, looper and drums need UI firmware v0.25 and DSP firmware v0.5. This pedal runs UI v${fwVer()}, so they are not shown.`;
  else if (!drums) why = st?.rtOk ? 'Effects, looper and drums need DSP firmware v0.5. The UI firmware of this pedal has them, but its DSP firmware is older.' : 'Effects, looper and drums appear when the DSP of the pedal has started.';
  else if (!fx && dev.fxProbed) why = 'This pedal has drums, but it did not answer the question about effects and looper. Connect again to repeat it.';
  if (why && !drums && st?.rtOk !== false && siteFw) why += olderThan(siteFw.gd32.version, '0.25') || olderThan(siteFw.rt.version, '0.5') ? ` The firmware offered on this page (UI v${siteFw.gd32.version}, DSP v${siteFw.rt.version}) does not have them either, so installing it does not help.` : ` This page offers UI v${siteFw.gd32.version} and DSP v${siteFw.rt.version} under Install & restore.`;
  $('missing').hidden = !why; $('missing').textContent = why;
}

const pct = (db) => `${Math.max(0, Math.min(100, ((db + 60) / 60) * 100)).toFixed(1)}%`;
function showStatus(s) {
  st = s;
  $('mIn').style.setProperty('--l', pct(s.inDb)); $('mOut').style.setProperty('--l', pct(s.outDb));
  $('tIn').textContent = s.inDb <= -59.5 ? '\u2013' : `${s.inDb.toFixed(0)} dB`; $('tOut').textContent = s.outDb <= -59.5 ? '\u2013' : `${s.outDb.toFixed(0)} dB`;
  $('chain').style.setProperty('--in', String(Math.max(0, Math.min(1, (s.inDb + 60) / 45)).toFixed(2))); $('chain').style.setProperty('--out', String(Math.max(0, Math.min(1, (s.outDb + 60) / 45)).toFixed(2)));   // light on the cables
  levels.push(s.inDb); if (levels.length > 80) levels.shift();
  $('clip').className = 'led' + (s.clip ? ' bad' : '');
  $('gateLed').textContent = s.gateOn ? (s.gateOpen ? 'open' : 'closed') : 'off'; $('gateLed').className = 'led' + (s.gateOn && s.gateOpen ? ' on' : '');
  setToggle('ampOn', s.ampOn); setToggle('gateOn', s.gateOn); setToggle('cabOn', s.cabOn); setToggle('pedalOn', s.pedalMode);
  s.amp.forEach((v, j) => setKnob(`a${j}`, v)); s.gate.forEach((v, j) => setKnob(`g${j}`, v));
  if (!fresh('model')) markPick($('modelList'), s.ampType);
  if (!fresh('ir')) markPick($('irList'), s.cabType);
  knobStates(); markCurrentPreset(); presetInfo(); showChain(s);
  const pfx = fxUi.pedal(); $('pedalFx').hidden = !pfx; $('pedalFx').textContent = pfx ? `In this preset the pedal controls the ${pfx} in the FX block. It does not change the volume.` : '';
  $('pedalVal').textContent = s.pedalMode || pfx ? `${Math.round((s.pedal / 4095) * 100)} %` : '';
  const [text, cls] = !s.rtOk ? ['Connected, DSP starting …', 'warn'] : !s.hasModel ? [s.hasPack ? 'Connected, model does not fit' : 'Connected, no model (bypass)', 'warn'] : [demo ? 'Demo' : 'Connected', 'on'];
  say('connState', text); $('connState').className = 'chip ' + cls;
}

async function poll() {
  if (dev.connected) loopUi.tick();
  if (busy || uploading || bulk || applying || !dev.connected) return;
  busy = true;
  try {
    const before = st, s = await dev.status(), changed = !before || before.preset !== s.preset || (before.presetDirty && !s.presetDirty), n = force ? 0 : ++pollTick % 5, all = force; force = false;
    if (before && before.preset >= 0 && before.preset !== s.preset) { past.clear(); endTry(); setCompare(null); }
    await refreshNames(s); showStatus(s);
    if (tunerOn || changed || n === 0) {
      await dev.settings();
      if (s.rtOk && dev.canProbeFx) { await dev.probeFx(); readAll ||= dev.hasFx; }        // the DSP firmware is known now: presets have effects
      showSettings(dev.lastSettings);
    }
    if (dev.hasFx && (changed || all || n === 2)) fxUi.show(await dev.fxGet());
    if (dev.hasFx) await loopUi.poll(curTab === 'edit', fresh('knob'));
    if (!applying) { past.rest(sound(), Date.now()); showHistory(); }
  } catch (e) { if (dev.connected) console.warn(e); } finally { busy = false; }
  if (readAll && dev.connected) { readAll = false; loadPresets(); }
}

// ---------- Pages, start screen ----------
const TABS = ['edit', 'tuner', 'files', 'settings', 'firmware'], NEEDS_DEVICE = ['edit', 'tuner', 'settings'];
let curTab = 'edit';
function showTab(t) {
  if (!TABS.includes(t)) t = 'edit';
  curTab = t;
  const start = NEEDS_DEVICE.includes(t) && !dev.connected;
  for (const x of TABS) $('page-' + x).hidden = x !== t || start;
  document.querySelectorAll('.tab').forEach((b) => { const on = b.dataset.tab === t; b.classList.toggle('active', on); if (on) { b.setAttribute('aria-current', 'page'); b.scrollIntoView({ block: 'nearest', inline: 'nearest' }); } else b.removeAttribute('aria-current'); });
  $('offlineScreen').hidden = !start;
  $('btnConnect').hidden = start || demo; $('btnConnect').textContent = dev.connected ? 'Reconnect' : 'Connect';
  $('sidebar').hidden = !(t === 'edit' && dev.connected);
  $('tunerBar').hidden = !tunerOn || t === 'tuner';
  document.body.classList.toggle('offline', !dev.connected);
  if (location.hash.slice(1) !== t) globalThis.history.replaceState(null, '', '#' + t);
}
function openTab(t) {
  if (t !== curTab && $('notice').className === 'info' && !$('notice').querySelector?.('.small-btn')) notice(''); // a confirmation belongs to the page it came from
  showTab(t); $('main').scrollTop = 0;
}
document.querySelectorAll('.tab').forEach((b) => { b.onclick = () => openTab(b.dataset.tab); });
window.addEventListener('hashchange', () => { if (location.hash.slice(1) !== 'main') openTab(location.hash.slice(1)); });

// signal chain: a block opens its panel on the work area below the board
const BLOCKS = { in: 'nIn', gate: 'nGate', x0: 'nFx0', x1: 'nFx1', amp: 'nAmp', eq: 'nEq', cab: 'nCab', x2: 'nFx2', x3: 'nFx3', x4: 'nFx4', loop: 'nLoop', drums: 'nDrum', out: 'nOut' };
let selBlock = 'amp';
function selectBlock(name) {
  selBlock = name;
  for (const [b, id] of Object.entries(BLOCKS)) {
    $('panel-' + b).hidden = b !== name; $(id).classList.toggle('sel', b === name);
    $(id).querySelector('.open').setAttribute('aria-expanded', String(b === name));
  }
}
for (const [b, id] of Object.entries(BLOCKS)) $(id).querySelector('.open').onclick = () => {
  selectBlock(b); if (st) showChain(st);
  if (window.matchMedia('(max-width: 1099px)').matches) $('bench').scrollIntoView({ block: 'nearest' });
};
function showChain(s) {
  const node = (id, on, txt) => { $(id).classList.toggle('on', !!on); $(id + 'V').textContent = txt; };
  const eq = EQ_BANDS.map((b) => ctl[b.id].value()), cab = names.irs[s.cabType];
  node('nGate', $('gateOn').checked, !$('gateOn').checked ? '' : s.gateOpen ? 'Open' : 'Muting'); $('nGate').classList.toggle('shut', $('gateOn').checked && !s.gateOpen);
  node('nAmp', $('ampOn').checked, names.models[s.ampType] ?? 'No model');
  node('nEq', $('eqOn').checked, eq.join(' / '));
  node('nCab', $('cabOn').checked, cab ?? 'No IR');
  node('nOut', true, s.pedalMode && !fxUi.pedal() ? `Pedal ${Math.round((s.pedal / 4095) * 100)} %` : '');
  put($('scAmp'), svg(ampFace(s.ampType), true)); put($('scCab'), svg(cabFace(cab), true)); put($('scEq'), svg(eqScope(eq))); put($('sbEq'), svg(eqScope(eq, true)));
  if (selBlock === 'gate') put($('sbGate'), svg(gateScope(levels, ctl.g0.value())));
}
/** FX only: amp and cab are off for all presets, the presets stay as they are. */
let fxOnly = false;
function showFxOnly(on, force) { if (!force && fresh('fxOnly')) return; fxOnly = !!on; $('fxOnly').setAttribute('aria-pressed', String(!!on)); for (const id of ['nAmp', 'nCab']) $(id).classList.toggle('muted', !!on); }
$('fxOnly').onclick = async () => {
  if (!st) return;
  if (!dev.canGroups) return toast('FX only needs UI firmware v0.31 on the pedal. You can update it under Install & restore.');
  const on = !fxOnly;
  try { await dev.setSetting(SET.FX_ONLY, on ? 1 : 0); touch('fxOnly'); showFxOnly(on, true); toast(on ? 'FX only: amp and cab are off for every preset, until you switch this back.' : 'Amp and cab are back, as each preset has them.'); } catch (e) { fail(e); }
};
const levels = [];                                                       // input level of the last seconds
pad($('sbGate'), (x, y) => ctl.g0.turn(gateValue(y)));
let eqDrag = 0;
pad($('sbEq'), (x, y, start) => { if (start) eqDrag = eqBand(x); ctl[EQ_BANDS[eqDrag].id].turn(eqValue(y)); });

// ---------- Connection ----------
async function connect(access) {
  if (!access && !support.midi) return notice('This browser cannot talk to the pedal (no WebMIDI). Open this page in Chrome or Edge on a computer.');
  notice('');
  try {
    const v = await dev.connect(access);
    log(`connected, UI firmware (GD32) v${fwVer()}`);
    $('connState').textContent = 'Connected'; $('connState').className = 'chip on'; $('connState').title = `UI firmware v${fwVer()}`; $('fwGdInfo').textContent = `on this pedal: v${fwVer()}`;
    if (v.major === 0 && v.minor < 20) notice(`UI firmware v${fwVer()}: tuner, device settings and per-preset extras need v0.20 or newer. You can update it under Install & restore, "Update a pedal that already runs OpenGE150".`, 'warn');
    for (const k in lastEdit) delete lastEdit[k];
    st = null; namesKey = ''; pollTick = 0; presets = []; renderPresets();
    showTab(NEEDS_DEVICE.includes(curTab) ? curTab : 'edit'); renderLib();
    await poll();                                                     // status, settings and the one question about effects, before the presets are read
    if (!presets.length && !bulk) loadPresets();
  } catch (e) {
    offline();
    if (e instanceof NotFoundError) { console.warn(e.message); showHelp(midiNotFoundHelp(e.ports)); }
    else if (/^(NotAllowed|Security)Error$/.test(e.name)) { console.warn(e); showHelp(midiBlockedHelp()); }
    else fail(e);
  }
}
function offline() {
  $('connState').textContent = 'Not connected'; $('connState').className = 'chip off'; $('fwGdInfo').textContent = '';
  namesKey = ''; drumUi.forget(); fxUi.forget(); loopUi.forget(); showTunerState(false); showTab(curTab); renderLib();
}
dev.onDisconnect = () => { offline(); notice('The connection to the pedal was lost.', 'error', { steps: ['Check that the pedal is on and the USB-B cable sits firmly, then connect again.'] }); };
// the names of sounds/real/, so that the sounds of the library fit
const DEMO_AMPS = ['Twin Clean', 'Magna Warm', 'AC15 Chime', 'Shirley Crunch', 'JCM Crunch', 'Splawn Lead', '5152 Lead', '6505 Boosted', 'dUg Bass'];
const DEMO_CABS = ['combo-1x12', 'open-2x12', '1960vb-4x12', 'jcm800-4x12', 'mesa-4x12', 'ex412-4x12', 'bass-abm', 'twin-2x12', 'mf280b-4x12', 'custom-4x12', 'bass-trace', 'flat-no-cab'];
async function startDemo() {
  const sim = await import('./sim.js');
  demo = true; sim.simSetup({ version: [0, 31], models: DEMO_AMPS, irs: DEMO_CABS }); $('demoBanner').hidden = false; log('demo mode: simulated device');
  await connect(sim.simAccess()); installer.refresh();
}

// ---------- Uploads ----------
async function upload() {
  if (!await ask({ title: 'Upload to pedal?', text: ['The models and IRs on the pedal are replaced by this list.', 'Audio drops out briefly while uploading.'], ok: 'Upload' })) return;
  uploading = true; $('btnUpload').disabled = true; $('prog').hidden = false; notice('');
  try {
    const pack = currentPack();
    const r = await dev.upload(pack, (phase, f) => { $('prog').value = f; $('progText').textContent = phase; });
    $('progText').textContent = `Done: ${r.nModels} models, ${r.nIrs} IRs active`;
    namesKey = ''; notice(`Pack transferred (${(pack.length / 1024).toFixed(1)} KB), CRC verified.`, 'info');
  } catch (e) { fail(e); $('progText').textContent = 'Failed'; }
  uploading = false; $('prog').hidden = true; renderLib();
}

async function updateFirmware(file) {
  const img = new Uint8Array(await file.arrayBuffer());
  const bad = Ge150.checkFirmware(img);
  if (bad) return notice('Image rejected: ' + bad);
  if (!await ask({ title: 'Install DSP firmware?', text: `${file.name} (${(img.length / 1024).toFixed(1)} KB)`, warn: 'Do not switch the device off or unplug it meanwhile.', ok: 'Install' })) return;
  uploading = true; $('fwProg').hidden = false; notice('');
  try {
    await dev.updateFirmware(img, (phase, f) => { $('fwProg').value = f; $('fwText').textContent = phase; });
    $('fwText').textContent = 'Done, the DSP is running the new image';
    namesKey = ''; notice('DSP firmware installed and confirmed by CRC. Connect again to see its features.', 'info');
  } catch (e) { fail(e); $('fwText').textContent = 'Failed'; }
  uploading = false; $('fwProg').hidden = true; renderLib();
}

async function updateGd32(file) {
  const img = new Uint8Array(await file.arrayBuffer());
  const bad = Ge150.checkGd32Firmware(img);
  if (bad) return notice('Image rejected: ' + bad);
  if (!await ask({ title: 'Install UI firmware?', text: [`${file.name} (${(img.length / 1024).toFixed(1)} KB)`, 'The device restarts afterwards.'], warn: 'Do not switch the device off or unplug it meanwhile.', ok: 'Install' })) return;
  uploading = true; $('fwGdProg').hidden = false; notice('');
  try {
    const r = await dev.updateGd32(img, (phase, f) => { $('fwGdProg').value = f; $('fwGdText').textContent = phase; });
    $('fwGdText').textContent = `Done, UI firmware v${r.version.major}.${r.version.minor} is running`; $('fwGdInfo').textContent = `on this pedal: v${fwVer()}`;
    namesKey = ''; notice('UI firmware installed and confirmed by CRC. Connect again to see its features.', 'info');
  } catch (e) { fail(e); $('fwGdText').textContent = 'Failed'; }
  uploading = false; $('fwGdProg').hidden = true; renderLib();
}

async function fromTone3000Callback() {
  let cb;
  try { cb = await t3k.handleCallback(); } catch (e) { return fail(e); }
  if (!cb || cb.canceled) return;
  showTab('files');
  try {
    const models = await t3k.listModels(cb.toneId, cb.token);
    if (!models.length) return notice('This tone has no A2 models.');
    const errs = []; let n = 0;
    for (const m of models) {
      try { await addNamText(await t3k.downloadModel(m.model_url, cb.token), m.name); n++; } catch (e) { errs.push(`${m.name}: ${e.message}`); if (e.message.startsWith('The download')) break; }
    }
    saveLib(); renderLib();
    notice(`${n} ${n === 1 ? 'model' : 'models'} added from TONE3000.`, errs.length ? 'error' : 'info', { steps: errs });
  } catch (e) { fail(e); }
}

// ---------- Presets ----------
// dev.presetRead / presetWrite carry a whole preset, with its effects if the pedal has them.
let presets = [], groups = null, uncommitted = false, bulk = false;      // groups: { names, of } (midi.js), null = this pedal has none. A free slot is null in presets.

async function readPresets() { groups = await dev.groupsGet(); const a = []; for (let i = 0; i < dev.slots; i++) a.push(!groups || groups.of[i] >= 0 ? await dev.presetRead(i) : null); return a; }
async function loadPresets() {
  bulk = true;
  try { presets = await readPresets(); renderPresets(); } catch (e) { fail(e); } finally { bulk = false; }
}
function presetInfo() {
  say('presetInfo', uncommitted ? 'Changed presets are not stored yet. They are gone when you switch off.' : '');
  $('presetCommit').disabled = !dev.connected || !uncommitted;
}
const presetNum = (i) => String(i + 1).padStart(2, '0');

async function renamePreset(i) {
  // The pedal reloads the current preset when it is written, so an unsaved sound is stored in it first.
  const dirty = () => st?.preset === i && st.presetDirty;
  const nn = await ask({ title: `Rename preset ${presetNum(i)}`, text: ['Up to 16 characters.', dirty() && 'This also stores the changes you made to its sound.'], ok: 'Rename', input: { value: presets[i].name, max: 16 } });
  if (nn === null) return;
  try {
    if (dirty()) await dev.presetCapture(i);
    const p = { ...(await dev.presetRead(i)), name: nn.slice(0, 16) };   // read again: it may have been saved on the pedal meanwhile
    await dev.presetWrite(i, p); presets[i] = p; uncommitted = true; renderPresets();
  } catch (e) { fail(e); }
}
/** Store the current sound in slot i, with its effects (not yet in the flash of the pedal). The slot keeps its name. */
async function capturePreset(i) {
  const name = presets[i].name;
  await dev.presetCapture(i); presets[i] = await dev.presetRead(i);
  if (presets[i].name !== name) { presets[i].name = name; await dev.presetWrite(i, presets[i]); }
}
async function selectPreset(i) {
  const was = st, mine = st?.presetDirty && !trying ? sound() : null;     // unsaved changes: they can be brought back
  try {
    await dev.presetSelect(i); forgetEdits(); if (st) st = { ...st, preset: -1 };
    past.clear(); endTry(); setCompare(null); force = true; togglePresets(false);
    if (mine && was.preset >= 0) toast(`Your changes to ${presetNum(was.preset)} ${presets[was.preset]?.name || ''} were not saved.`, 'Bring back', async () => { await dev.presetSelect(was.preset); forgetEdits(); await setSound(mine, soundOf(presets[was.preset])); });
  } catch (e) { fail(e); }
}
function togglePresets(open) { $('sidebar').classList.toggle('open', open); $('presetToggle').setAttribute('aria-expanded', String(open)); }

const dots = (p) => { const d = mk('span', '', 'dots'); d.setAttribute('aria-hidden', 'true'); const on = blocksOn(p); d.append(...['gate', 'fx', 'drive', 'amp', 'mod', 'delay', 'reverb'].map((k) => mk('i', '', on.includes(k) ? 'on' : ''))); d.title = `On: ${on.join(', ') || 'nothing'}`; return d; };
const KINDS = [['', 'All'], ['amp', 'With amp'], ['fx', 'Effects only'], ['synth', 'Synth'], ['foot', 'Foot pedal']];
let kind = '', library = null, libOn = false;
const wanted = (p, text) => { const q = $('search').value.trim().toLowerCase(); return (!q || text.toLowerCase().includes(q)) && (!kind || kinds(p).includes(kind)); };
$('kindBar').replaceChildren(...KINDS.map(([k, text]) => { const b = mk('button', text); b.onclick = () => { kind = k; markPick($('kindBar'), KINDS.findIndex((x) => x[0] === k)); renderPresets(); renderLibrary(); }; return b; }));
markPick($('kindBar'), 0);

const shut = new Set();                                                  // names of groups that are folded up
const rowOf = (i) => [...$('presetList').children].find((li) => +li.dataset.i === i && !li.dataset.g);
function presetRow(p, i) {
  const num = presetNum(i), li = mk('li'), pick = mk('button', '', 'pick'), cap = mk('button', '\u2913', 'act');
  li.dataset.i = i; li.draggable = true;
  pick.append(mk('span', num, 'num'), p.name ? mk('span', p.name, 'n') : mk('span', 'No name', 'n none'), dots(p));
  pick.onclick = () => selectPreset(i); pick.ondblclick = () => renamePreset(i);
  pick.onkeydown = (e) => { if (e.key === 'F2') renamePreset(i); if (e.altKey && (e.key === 'ArrowUp' || e.key === 'ArrowDown')) { e.preventDefault(); const to = grp.near(groups, i, e.key === 'ArrowUp' ? -1 : 1, presets.length); if (to !== i) swapPresets(i, to).then(() => rowOf(to)?.children[0]?.focus()); } };
  pick.title = groups ? 'Click to play it. Drag it onto another one to swap them (Alt + arrow key), or onto a group to move it there. F2 renames.' : 'Click to play it. Drag it onto another one to swap them (Alt + arrow key). F2 renames.';
  cap.title = 'Store the current sound here'; cap.setAttribute('aria-label', `Store the current sound in preset ${num}`);
  cap.onclick = async () => {
    if (i !== st?.preset && !await ask({ title: `Store the current sound in preset ${num}?`, text: `This replaces the sound of ${p.name ? `"${p.name}"` : 'that preset'}. Its name stays.`, ok: 'Replace' })) return;
    try { await capturePreset(i); uncommitted = true; renderPresets(); log(`stored the current sound in preset ${num}`); } catch (e) { fail(e); }
  };
  li.addEventListener('dragstart', (e) => { e.dataTransfer.setData('text/x-preset', String(i)); e.dataTransfer.effectAllowed = 'move'; });
  dropOn(li, 'text/x-preset', (from) => { if (from === i) return; if (groups && groups.of[from] !== groups.of[i]) moveToGroup(from, groups.of[i]); else swapPresets(from, i); });
  li.append(pick, cap);
  return li;
}
function dropOn(li, kind, run) {
  li.addEventListener('dragover', (e) => { if (e.dataTransfer.types.includes(kind)) { e.preventDefault(); li.classList.add('over'); } });
  li.addEventListener('dragleave', () => li.classList.remove('over'));
  li.addEventListener('drop', (e) => { const from = e.dataTransfer.getData(kind); li.classList.remove('over'); if (from !== '') { e.preventDefault(); run(+from); } });
}
function groupRow(g, n) {
  const name = groups.names[g], li = mk('li', '', 'group'), open = !shut.has(name), fold = mk('button', '', 'pick'), ren = mk('button', '\u270e', 'gact'), del = mk('button', '\u00d7', 'gact');
  li.dataset.g = String(g); li.draggable = true;
  fold.append(mk('span', open ? '\u25be' : '\u25b8', 'fold'), mk('span', name, 'n'), mk('span', String(n), 'num'));
  fold.setAttribute('aria-expanded', String(open)); fold.title = 'Fold or unfold. Drop presets here to move them into this group. Drag it onto another group to swap their order.';
  fold.onclick = () => { if (open) shut.add(name); else shut.delete(name); renderPresets(); };
  ren.title = 'Rename this group'; ren.setAttribute('aria-label', `Rename the group ${name}`); ren.onclick = () => renameGroup(g);
  del.title = 'Remove this group'; del.setAttribute('aria-label', `Remove the group ${name}`); del.onclick = () => removeGroup(g);
  li.addEventListener('dragstart', (e) => { e.dataTransfer.setData('text/x-group', String(g)); e.dataTransfer.effectAllowed = 'move'; });
  dropOn(li, 'text/x-preset', (i) => moveToGroup(i, g)); dropOn(li, 'text/x-group', (from) => { if (from !== g) swapGroups(from, g); });
  li.append(fold, ren, del);
  return li;
}
function renderPresets() {
  const ol = $('presetList'), rows = [], filter = $('search').value.trim() || kind, show = (p, i) => p && wanted(p, `${presetNum(i)} ${p.name} ${groups ? groups.names[groups.of[i]] : ''}`);
  if (groups) for (const g of grp.list(groups)) {
    const all = grp.members(groups, g), some = all.filter((i) => show(presets[i], i));
    if (filter && !some.length) continue;
    rows.push(groupRow(g, all.length));
    if (filter || !shut.has(groups.names[g])) rows.push(...some.map((i) => presetRow(presets[i], i)));
  } else presets.forEach((p, i) => { if (show(p, i)) rows.push(presetRow(p, i)); });
  ol.replaceChildren(...rows);
  if (!rows.length) ol.append(mk('li', presets.length ? 'No preset like this.' : 'Reading the presets \u2026', 'empty'));
  for (const id of ['groupNew', 'edSaveNew', 'edGroup', 'tryAdd']) $(id).hidden = !groups;
  if (groups) {
    say('freeInfo', `${grp.free(groups).length} of ${groups.of.length} places free`);
    $('edGroup').replaceChildren(...grp.list(groups).map((g) => new Option(groups.names[g], String(g))), new Option('New group \u2026', 'new'), new Option('Remove from pedal \u2026', 'free'));
  } else say('freeInfo', '');
  markCurrentPreset();
  presetInfo();
  renderLibrary();
}

// ---------- Groups of presets ----------
/** Runs a change of groups or presets on the pedal; afterwards the list is drawn again, also if it stopped half way. */
async function edit(run) {
  if (bulk) return false;
  bulk = true;
  try { await run(); return true; } catch (e) { fail(e); return false; } finally { bulk = false; renderPresets(); }
}
const putInto = async (i, g) => { await dev.groupPut(i, g); groups.of[i] = g; uncommitted = true; };
const nameIt = async (g, name) => { await dev.groupName(g, name); groups.names[g] = name; uncommitted = true; };
async function askGroupName(title, ok, value = '', text = 'Up to 16 characters, for example the name of a song, "Fuzz" or "Covers".') {
  const nn = await ask({ title, text, ok, input: { value, max: 16 } });
  return nn === null ? null : grp.clean(nn);
}
/** Makes a group and returns its number, or -1 */
async function newGroup() {
  const g = groups.names.indexOf('');
  if (g < 0) { toast('The pedal holds 16 groups. Remove or rename one first.'); return -1; }
  const name = await askGroupName('New group', 'Create');
  if (!name) return -1;
  return await edit(() => nameIt(g, name)) ? g : -1;
}
async function renameGroup(g) {
  const name = await askGroupName(`Rename "${groups.names[g]}"`, 'Rename', groups.names[g]);
  if (name && name !== groups.names[g]) await edit(() => nameIt(g, name));
}
async function moveToGroup(i, g) {
  const was = groups.of[i];
  if (was === g || !presets[i]) return;
  if (await edit(() => putInto(i, g))) toast(`${presets[i].name || presetNum(i)} is in "${groups.names[g]}" now.`, 'Undo', () => edit(() => putInto(i, was)));
}
async function swapGroups(a, b) {                                        // the order of groups is the order on the pedal
  const A = grp.members(groups, a), B = grp.members(groups, b), [na, nb] = [groups.names[a], groups.names[b]];
  await edit(async () => { await nameIt(a, nb); await nameIt(b, na); for (const i of A) await putInto(i, b); for (const i of B) await putInto(i, a); });
}
/** Frees slots. Their sounds stay in the pedal until something else is stored there, so this can be undone. */
async function freeSlots(list, g, what) {
  const name = groups.names[g], empty = list.length === grp.members(groups, g).length && what === 'group', kept = list.map((i) => presets[i]);
  const left = groups.of.findIndex((x, i) => x >= 0 && !list.includes(i));
  if (left < 0) return toast('At least one preset has to stay on the pedal.');
  const play = list.includes(st?.preset);
  if (play) await selectPreset(grp.near(groups, st.preset, -1, presets.length, list) ?? left);
  if (!await edit(async () => { for (const i of list) { await putInto(i, -1); presets[i] = null; } if (empty) await nameIt(g, ''); })) return;
  toast(what === 'group' ? `The group "${name}" is removed.` : `${kept[0].name || 'The preset'} is removed.`, 'Undo', () => edit(async () => { if (empty) await nameIt(g, name); for (const [k, i] of list.entries()) { await putInto(i, g); presets[i] = kept[k]; } }));
}
async function removeGroup(g) {
  const list = grp.members(groups, g);
  if (!list.length) { await edit(() => nameIt(g, '')); return; }
  if (await ask({ title: `Remove "${groups.names[g]}"?`, text: [`Its ${list.length === 1 ? 'preset goes' : `${list.length} presets go`} with it, and the places are free for others.`, 'To keep them, drag them into another group first.'], ok: 'Remove' })) await freeSlots(list, g, 'group');
}
$('groupNew').onclick = () => newGroup();
$('edGroup').onchange = async () => {
  const i = st?.preset, v = $('edGroup').value;
  if (!groups || !presets[i]) return;
  if (v === 'new') { const g = await newGroup(); if (g >= 0) await moveToGroup(i, g); }
  else if (v === 'free') { if (await ask({ title: `Remove ${presets[i].name ? `"${presets[i].name}"` : `preset ${presetNum(i)}`} from the pedal?`, text: 'Its place is free for another sound then.', ok: 'Remove' })) await freeSlots([i], groups.of[i], 'preset'); }
  else await moveToGroup(i, +v);
  markCurrentPreset();
};
/** The sound that plays as a new preset in the group of the current one */
async function saveAsNew(name) {
  const i = grp.free(groups)[0], g = Math.max(0, groups.of[st.preset]);
  if (i === undefined) return toast('All 96 places are in use. Remove a preset first.');
  const nn = await ask({ title: 'Save as a new preset', text: [`In the group "${groups.names[g]}", place ${presetNum(i)}. The preset you started from stays as it is stored.`, 'Name, up to 16 characters:'], ok: 'Save', input: { value: name, max: 16 } });
  if (nn === null) return;
  const done = await edit(async () => {
    await dev.presetCapture(i); const p = { ...(await dev.presetRead(i)), name: nn.slice(0, 16) }; await dev.presetWrite(i, p); presets[i] = p; await putInto(i, g);
    await dev.presetSelect(i); forgetEdits(); await dev.presetCommit(); uncommitted = false; force = true; past.clear(); endTry(); setCompare(null);
  });
  if (done) toast(`"${nn}" is preset ${presetNum(i)} now.`);
}
$('edSaveNew').onclick = () => { if (!applying && st) saveAsNew(presets[st.preset]?.name || ''); };
$('tryAdd').onclick = () => { if (trying && st) saveAsNew(trying.name); };
/** Presets of the library as a group on the pedal. Nothing that is there is replaced. */
async function addGroup(name, list) {
  const free = grp.free(groups); let g = groups.names.indexOf(name);
  if (list.length > free.length) return toast(`This needs ${list.length} free places, the pedal has ${free.length}. Remove a group or some presets first.`);
  if (g < 0) g = groups.names.indexOf('');
  if (g < 0) return toast('The pedal holds 16 groups. Remove one first.');
  const fits = list.map((p) => ({ p, ...fitSound(p, { nAmp: names.models.length, nCab: names.irs.length, hasFx: dev.hasFx, fxAvail: dev.fxAvail }) })), missing = [...new Set(fits.flatMap((x) => x.missing))];
  if (!await ask({ title: `Add "${name}" to the pedal?`, text: [`${list.length} presets go to free places, as a group. Nothing on the pedal is replaced.`, missing.length && `Some of them will play without ${missing.join(' and ')}, because this pedal does not have that.`], ok: 'Add' })) return;
  const done = await edit(async () => {
    if (groups.names[g] !== name) await nameIt(g, name);
    for (const [k, { p, sound: x }] of fits.entries()) {
      say('presetInfo', `Writing ${k + 1} of ${fits.length}: ${p.name}`);
      const q = { ...p, name: p.name.slice(0, 16), model: x.model, ir: x.ir, cabR: x.cabR }; delete q.group; delete q.slot;
      await dev.presetWrite(free[k], q); presets[free[k]] = q; await putInto(free[k], g);
    }
    await dev.presetCommit(); uncommitted = false;
  });
  if (done) { showLib(false); toast(`"${name}" is on the pedal: ${fits.length} presets.`, 'Play it', () => selectPreset(free[0])); }
}
async function swapPresets(a, b) {
  if (st?.presetDirty && (st.preset === a || st.preset === b)) return toast('Save your changes to this preset first, then move it.');
  if (bulk) return;
  bulk = true;
  try {
    const [pa, pb] = [await dev.presetRead(a), await dev.presetRead(b)];   // read again: they may have been saved on the pedal meanwhile
    await dev.presetWrite(a, pb); await dev.presetWrite(b, pa); presets[a] = pb; presets[b] = pa; uncommitted = true;
    if (st?.preset === a || st?.preset === b) { await dev.presetSelect(st.preset === a ? b : a); forgetEdits(); past.clear(); force = true; }   // the sound that plays moves along
    toast(`${presetNum(a)} and ${presetNum(b)} swapped. "Store all in pedal" keeps it.`, 'Undo', () => swapPresets(a, b));
  } catch (e) { fail(e); } finally { bulk = false; renderPresets(); }
}

// ---------- The sound as a whole: undo, compare, trying out ----------
const past = new History();
let applying = false, force = false, trying = null, comparing = null;       // trying: { before, name } while a library sound plays; comparing: the user's own sound while the stored one plays
const forgetEdits = () => { for (const k in lastEdit) delete lastEdit[k]; };
const sound = () => ({
  ampOn: $('ampOn').checked, model: st?.ampType ?? 0, gateOn: $('gateOn').checked, eqOn: $('eqOn').checked, ir: st?.cabType ?? 0, cabR: +$('cabR').value || 0, pedalOn: $('pedalOn').checked, pedalIn: $('pedalTgt').value === '1',
  amp: [0, 1, 2, 3, 4, 5].map((j) => ctl[`a${j}`].value()), gate: [0, 1, 2].map((j) => ctl[`g${j}`].value()), fx: fxUi.record(),
});
function soundEdited(id) { if (comparing) { past.back.push(comparing); setCompare(null); } past.edit(id, Date.now()); showHistory(); }
function showHistory() { const ok = dev.connected && !applying; $('undo').disabled = !ok || !past.back.length; $('redo').disabled = !ok || !past.forth.length; $('compare').disabled = !ok || (!st?.presetDirty && !comparing) || !presets[st?.preset]; }
/** Sends only what differs. from: what the pedal has now. */
async function setSound(to, from = sound()) {
  if (applying) return;
  applying = true;
  try {
    for (const [k, ...a] of changes(from, to)) {
      if (k === 'fx') await dev.fxSet(...a);
      else if (k === 'amp' || k === 'gate') await dev.set(k === 'amp' ? BLK.AMP : BLK.NS, 2 + a[0], a[1]);
      else if (k === 'cabR') await dev.setSetting(SET.CAB_R, a[0]); else if (k === 'pedalIn') await dev.setSetting(SET.PEDAL_TARGET, a[0] ? 1 : 0); else if (k === 'pedalOn') await dev.setPedalMode(a[0]);
      else await dev.set(...{ ampOn: [BLK.AMP, 0], model: [BLK.AMP, 1], gateOn: [BLK.NS, 0], eqOn: [BLK.EQ, 0], ir: [BLK.CAB, 1] }[k], +a[0]);
    }
  } catch (e) { fail(e); } finally { applying = false; force = true; forgetEdits(); }
}
const stepBack = async (redo) => { if (applying) return; if (comparing) setCompare(null); const s = past[redo ? 'redo' : 'undo'](sound(), Date.now()); if (s) await setSound(s); showHistory(); };
function setCompare(mine) { comparing = mine; $('compare').setAttribute('aria-pressed', String(!!mine)); $('compare').textContent = mine ? 'Back to mine' : 'Hear stored'; }
async function compare() {
  if (applying || $('compare').disabled) return;
  const mine = comparing; if (mine) { setCompare(null); return setSound(mine); }
  const now = sound(); setCompare(now); await setSound(soundOf(presets[st.preset]));
}
async function useSound(next) { const now = sound(); setCompare(null); past.mark(now, next, Date.now()); await setSound(next, now); }
$('undo').onclick = () => stepBack(false); $('redo').onclick = () => stepBack(true); $('compare').onclick = compare;
$('surprise').onclick = () => {
  if (applying || !st) return;
  if (!dev.hasFx) return toast('This needs a pedal with effects (DSP firmware v0.5).');
  return useSound({ ...sound(), fx: surprise(dev.fxAvail) });
};

// ---------- Sound library: play a sound without storing it ----------
const endTry = () => { trying = null; $('tryBar').hidden = true; for (const li of $('libList').children) li.classList.remove('cur'); };
// [file, title, name as a group on the pedal]. A file whose presets name their group is shown group by group.
const LIB = [['presets-groups.json'], ['presets-harmony-synths.json', 'Harmonies, octaves and synths, effects only', 'Harmony Synths'], ['presets-harmony-amps.json', 'Harmonies, octaves and synths with an amp', 'Harmony Amps'], ['presets-synth-bank.json', 'Synths, arpeggios and textures', 'Synth Bank'], ['presets-all.json', 'Amps', 'Amps'], ['presets-effects-only.json', 'Effects only, for a real amp', 'Effects Only']];
async function loadLibrary() {
  if (library) return;
  $('libList').replaceChildren(mk('li', 'Reading the library \u2026', 'empty'));
  const got = [];
  for (const [file, title, add] of LIB) for (const base of ['sounds/', '../sounds/real/']) { const r = await fetch(base + file).catch(() => null); if (r?.ok) { const { presets: list } = parseBackup(JSON.stringify(await r.json())); got.push(...(title ? [{ title, add, list }] : grp.byName(list))); break; } }   // website: sounds/, project folder: ../sounds/real/
  library = got; renderLibrary();
}
function renderLibrary() {
  if (!library) return;
  const rows = [], seen = new Set();
  for (const g of library) {
    const list = g.list.filter((p) => !seen.has(p.name) && wanted(p, p.name)); for (const p of g.list) seen.add(p.name);
    if (list.length) {
      const li = mk('li', '', 'group'), b = mk('button', `Add ${g.list.length}`, 'gadd'); li.append(mk('span', g.title, 'n'));
      if (groups) { b.title = `Put these ${g.list.length} presets on the pedal as the group "${g.add}"`; b.onclick = () => addGroup(g.add, g.list); li.append(b); }
      rows.push(li);
    }
    for (const p of list) { const li = mk('li'), b = mk('button', '', 'pick'); b.append(mk('span', p.name, 'n'), dots(p)); b.title = 'Click to play it. Nothing is stored.'; b.onclick = () => trySound(p, li); li.append(b); if (trying?.name === p.name) li.classList.add('cur'); rows.push(li); }
  }
  $('libList').replaceChildren(...(rows.length ? rows : [mk('li', library.length ? 'No sound like this.' : 'The library was not found next to this page.', 'empty')]));
}
async function trySound(p, li) {
  if (applying || !st) return;
  const now = sound(), before = trying?.before ?? now, { sound: next, missing } = fitSound(p, { nAmp: names.models.length, nCab: names.irs.length, hasFx: dev.hasFx, fxAvail: dev.fxAvail });
  if (!now.fx) next.fx = null;
  endTry(); trying = { before, name: p.name }; li.classList.add('cur'); $('tryName').textContent = p.name; $('tryBar').hidden = false;
  if (missing.length) toast(`"${p.name}" plays without ${missing.join(' and ')}: this pedal does not have that yet.`);
  await useSound(next);
}
$('tryBack').onclick = async () => { const t = trying; endTry(); if (t) await useSound(t.before); };
$('tryKeep').onclick = async () => {
  const t = trying, i = st?.preset, old = presets[i]; if (!t || !old) return;
  if (!await ask({ title: `Keep "${t.name}" in preset ${presetNum(i)}?`, text: `It replaces ${old.name ? `"${old.name}"` : 'the sound there'}. To use another place, choose that preset first and try the sound again.`, ok: 'Replace' })) return;
  try {
    await dev.presetCapture(i); const p = { ...(await dev.presetRead(i)), name: t.name.slice(0, 16) }; await dev.presetWrite(i, p); presets[i] = p;
    await dev.presetCommit(); uncommitted = false; endTry(); past.clear(); renderPresets(); toast(`"${t.name}" is in preset ${presetNum(i)} now.`);
  } catch (e) { fail(e); }
};
function showLib(on) {
  libOn = on; $('presetList').hidden = on; $('libList').hidden = !on; $('tabPedal').setAttribute('aria-pressed', String(!on)); $('tabLib').setAttribute('aria-pressed', String(on));
  if (on) loadLibrary().catch(fail);
}
$('tabPedal').onclick = () => showLib(false); $('tabLib').onclick = () => showLib(true);

let toastTimer = null;
/** Short message at the bottom, with one thing to do about it */
function toast(text, label = '', run = null) {
  $('toastText').textContent = text; $('toastBtn').hidden = !run; $('toastBtn').textContent = label; $('toast').hidden = false;
  $('toastBtn').onclick = () => { $('toast').hidden = true; run?.(); };
  clearTimeout(toastTimer); toastTimer = setTimeout(() => { $('toast').hidden = true; }, run ? 9000 : 5000);
}

function markCurrentPreset() {
  if (!st || st.preset < 0) return;
  if (groups && !presets[st.preset] && !bulk && presets.length) { groups = null; loadPresets(); return; }      // made on the pedal meanwhile
  if (groups) $('edGroup').value = String(groups.of[st.preset]);
  [...$('presetList').children].forEach((li) => { if (li.dataset.g) return; const cur = +li.dataset.i === st.preset; li.classList.toggle('cur', cur); li.children[0]?.setAttribute?.('aria-current', String(cur)); });
  $('edLabel').textContent = presetNum(st.preset); $('edName').textContent = presets[st.preset]?.name || 'No name';
  $('edDirty').hidden = !st.presetDirty; $('edSave').disabled = $('edRename').disabled = $('edSaveNew').disabled = $('edGroup').disabled = !dev.connected || !presets[st.preset];
}

async function commitPresets() {
  try { await dev.presetCommit(); uncommitted = false; presetInfo(); notice('All presets and settings stored in the pedal.', 'info'); } catch (e) { fail(e); }
}

/** Copy of the memory chip with the presets and settings of Mooer's firmware. Only reads. */
async function saveOldMooer() {
  if (bulk || uploading) return;
  if (!dev.canMemory) return notice('This needs UI firmware v0.29 or newer on the pedal. You can update it under Install & restore. The old settings stay in the pedal until then.');
  bulk = true; $('memSave').disabled = true; $('memProg').hidden = false; $('memProg').value = 0; $('memText').textContent = 'Reading …';
  try {
    const { data, used } = await dev.mooerMemory((f) => { $('memProg').value = f; $('memText').textContent = `Reading, ${Math.floor(f * 100)} %`; });
    if (!used) { $('memText').textContent = 'The memory chip is empty. There are no old settings to save.'; return; }
    const a = document.createElement('a'), d = new Date();
    a.href = URL.createObjectURL(new Blob([data], { type: 'application/octet-stream' })); a.download = `GE150-mooer-settings-${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}.bin`; a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 60000);
    $('memText').textContent = `Saved as ${a.download}. Every part was read twice and compared.`; log(`old Mooer settings saved, ${Math.round(used / 1024)} KB in use`);
  } catch (e) { $('memText').textContent = 'Not saved.'; fail(e); } finally { bulk = false; $('memSave').disabled = false; $('memProg').hidden = true; }
}
$('memSave').onclick = saveOldMooer;
// a control that is held down makes one step for undo, even with a pause in the middle
document.addEventListener('pointerdown', () => { past.hold = true; }, true);
for (const ev of ['pointerup', 'pointercancel', 'blur']) window.addEventListener(ev, () => { past.hold = false; }, true);

async function exportPresets() {
  bulk = true;
  try {
    presets = await readPresets(); renderPresets();                    // read again: presets may have been saved on the pedal meanwhile
    const a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([makeBackup(presets, groups)], { type: 'application/json' })); a.download = 'ge150-presets.json'; a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 2000);
    const dirty = st?.presetDirty ? ['The current sound has unsaved changes. They are not in the file.'] : [];
    notice(groups ? `${presets.filter(Boolean).length} presets in ${grp.list(groups).length} groups saved to a file, with their effects.` : dev.hasFx ? 'All 32 presets saved to a file, with their effects.' : 'All 32 presets saved to a file. The firmware of this pedal has no effects, so the file has none.', dirty.length ? 'warn' : 'info', { steps: dirty });
  } catch (e) { fail(e); } finally { bulk = false; }
}

async function importPresets(file) {
  let list, withoutFx, whole, written = 0;
  try { ({ presets: list, withoutFx, groups: whole } = parseBackup(await file.text())); } catch (e) { return fail(e); }      // nothing is written if any preset is damaged
  const left = groups ? 0 : Math.max(0, list.length - dev.slots);
  if (left) list = list.slice(0, dev.slots);
  if (!groups) whole = null;
  const slot = (k) => (whole ? list[k].slot - 1 : k);
  if (whole) { if (!await ask({ title: `Load ${list.length} presets in ${whole.length} groups?`, text: ['They replace all presets and groups on the pedal. Save a copy first if you want to keep them.', 'Nothing is permanent until you store it in the pedal.'], ok: 'Load' })) return; }
  else if (!await ask({ title: `Load ${list.length} presets?`, text: [`They replace presets 1 to ${list.length}. Nothing is permanent until you store it in the pedal.`], ok: 'Load' })) return;
  bulk = true;
  try {
    let leftOut = 0;
    if (whole) for (const [g, name] of whole.entries()) await nameIt(g, name);
    for (const { slot: _, group, ...p } of list) {
      const i = slot(written);
      if (await dev.presetWrite(i, p)) leftOut++;
      if (groups && (whole || groups.of[i] < 0)) await putInto(i, whole ? whole.indexOf(group.trim().slice(0, 16)) : grp.list(groups)[0]);
      written++;
    }
    if (whole) {                                                          // what the file does not have goes
      const keep = new Set(list.map((p) => p.slot - 1));
      for (let i = 0; i < groups.of.length; i++) if (!keep.has(i) && groups.of[i] >= 0) await putInto(i, -1);
      for (let g = whole.length; g < groups.names.length; g++) if (groups.names[g]) await nameIt(g, '');
      if (!keep.has(st?.preset)) await dev.presetSelect(list[0].slot - 1);
    }
    const steps = [];
    if (left) steps.push(`This pedal holds ${dev.slots} presets. The last ${left} of the file were left out. With UI firmware v0.31 it holds 96.`);
    if (leftOut) steps.push(`This pedal does not have all of these effects yet. The effect settings of ${leftOut} ${leftOut === 1 ? 'preset' : 'presets'} were left out. They are still in the file, so keep it.`);
    if (withoutFx && dev.hasFx) steps.push(`${withoutFx === list.length ? 'This backup has' : `${withoutFx} presets in this backup have`} no effect settings. Their effects are at the defaults now, all off.`);
    notice(`${written} presets loaded. Use "Store all in pedal" on the Sound page to keep them.`, steps.length ? 'warn' : 'info', { steps });
  } catch (e) { console.error(e); notice(`Loading stopped at preset ${written + 1}: ${e.message}`, 'error', { steps: [`Presets 1 to ${written} are loaded, the others are unchanged. Load the file again to finish.`] }); }
  uncommitted ||= written > 0;
  await loadPresets();
}

// ---------- Start ----------
const env = { dev, mk, markPick, knob, fail, notice, fresh, touch, isDemo: () => demo, isTunerOn: () => tunerOn, onTempo: () => fxUi.draw(), drums: { bpm: () => drumUi.bpm(), setBpm: (v) => drumUi.setBpm(v), tap: (t) => drumUi.tap(t) } };
for (const [hosts, defs] of [[['bkGate'], [KNOBS[1]]], [['kGate'], [KNOBS[1], ...EXTRA_GATE]], [['bkAmp', 'kAmp'], [KNOBS[0]]], [['bkEq', 'kEq'], [KNOBS[2], KNOBS[3], KNOBS[4], ...EXTRA_AMP]], [['bkOut', 'kOut'], [KNOBS[5]]]]) for (const h of hosts) for (const d of defs) knob($(h), { ...d, send: (v) => dev.set(d.blk, 2 + d.par, v).catch(fail), onEdit: () => { if (st) showChain(st); } });
let drumUi = null, fxUi = null;
drumUi = initDrums(env); fxUi = initEffects(env); const loopUi = initLooper(env);
for (const [id, d] of [['ampPrev', -1], ['ampNext', 1]]) $(id).onclick = () => { const n = names.models.length; if (st && n) pickModel((st.ampType + d + n) % n); };
for (const [id, d] of [['cabPrev', -1], ['cabNext', 1]]) $(id).onclick = () => { const n = names.irs.length; if (st && n) pickIr((st.cabType + d + n) % n); };
bindToggle('ampOn', BLK.AMP); bindToggle('gateOn', BLK.NS); bindToggle('cabOn', BLK.CAB);
for (const id of ['ampOn', 'gateOn', 'eqOn', 'cabOn']) $(id).addEventListener('change', () => { knobStates(); if (st) showChain(st); });
$('pedalOn').addEventListener('change', () => { touch('pedalOn'); dev.setPedalMode($('pedalOn').checked).catch(fail); });
$('eqOn').addEventListener('change', () => { touch('eqOn'); dev.set(BLK.EQ, 0, $('eqOn').checked ? 1 : 0).catch(fail); });
for (let i = 0; i < 17; i++) $('midiCh').append(new Option(i === 16 ? 'Omni (all channels)' : `Channel ${i + 1}`, String(i)));
const bindSetting = (id, key, conv = (v) => +v) => $(id).addEventListener('change', () => { touch(id); dev.setSetting(key, conv($(id).type === 'checkbox' ? ($(id).checked ? 1 : 0) : $(id).value)).catch(fail); });
bindSetting('cabR', SET.CAB_R); bindSetting('pedalTgt', SET.PEDAL_TARGET); bindSetting('midiCh', SET.MIDI_CH);
bindSetting('midiSend', SET.MIDI_SEND); bindSetting('midiRecv', SET.MIDI_RECV); bindSetting('midiCc', SET.MIDI_CC); bindSetting('bigDisplay', SET.BIG_DISPLAY);
bindSetting('hiss', SET.HISS); bindSetting('hissThr', SET.HISS_THR, (v) => +v + 9);
for (const id of ['hiss', 'hissThr']) $(id).addEventListener('input', () => { touch(id); showHiss(); });
$('inLevel').addEventListener('input', () => { touch('inLevel'); showInLevel(); });
bindSetting('inLevel', SET.INPUT_LEVEL, (v) => +v + 20);
$('tunBtn').onclick = () => setTuner(!tunerOn); $('tunerBarStop').onclick = () => setTuner(false);
$('setStore').onclick = $('drumStore').onclick = () => dev.setSetting(SET.STORE, 0).then(() => { uncommitted = false; presetInfo(); notice('Settings and presets stored in the pedal.', 'info'); }).catch(fail);
$('goInput').onclick = () => { openTab('edit'); selectBlock('in'); };
$('pedalReset').onclick = () => dev.resetPedal().catch(fail);
$('btnConnect').onclick = () => { if (dev.connected) connect(); else openTab('edit'); };
$('wzToEdit').onclick = () => openTab('edit'); $('offInstall').onclick = () => openTab('firmware'); $('offConnect').onclick = () => connect(); $('offDemo').onclick = () => startDemo().catch(fail);
$('demoExit').onclick = () => location.reload();
$('search').oninput = () => { renderPresets(); renderLibrary(); }; $('presetToggle').onclick = () => togglePresets(!$('sidebar').classList.contains('open'));
const stepPreset = (d) => { if (st && st.preset >= 0) { const to = grp.near(groups, st.preset, d, dev.slots); if (to !== st.preset) selectPreset(to); } };
$('presetPrev').onclick = () => stepPreset(-1); $('presetNext').onclick = () => stepPreset(1); $('edRename').onclick = () => renamePreset(st.preset);
$('edSave').onclick = async () => {
  if (applying || !st) return;
  try {
    if (comparing) { const mine = comparing; setCompare(null); await setSound(mine); }        // Save means the user's own sound, not the stored one that plays
    const i = st.preset;
    await capturePreset(i);
    await dev.presetCommit(); uncommitted = false; endTry(); setCompare(null); renderPresets();
    toast(`Preset ${presetNum(i)} saved in the pedal.`);
  } catch (e) { fail(e); }
};
$('logToggle').onclick = () => { const h = !$('log').hidden; $('log').hidden = h; $('logToggle').setAttribute('aria-expanded', String(!h)); };
$('aboutBtn').onclick = () => $('aboutDialog').showModal(); $('aboutClose').onclick = () => $('aboutDialog').close();
$('aboutDialog').onpointerdown = (e) => { if (e.target === $('aboutDialog')) $('aboutDialog').close(); };
$('btnUpload').onclick = upload;
$('fwPick').onclick = () => { if (dev.connected) $('fileFw').click(); else notice('Connect the pedal to edit sounds first, this uses the normal connection.', 'error', { action: { label: 'Go to the start page', run: () => openTab('edit') } }); };
$('fwGdPick').onclick = () => { if (dev.connected) $('fileFwGd').click(); else notice('Connect the pedal to edit sounds first, this uses the normal connection.', 'error', { action: { label: 'Go to the start page', run: () => openTab('edit') } }); };
$('fileFwGd').onchange = (e) => { if (e.target.files[0]) updateGd32(e.target.files[0]); e.target.value = ''; };
$('fileFw').onchange = (e) => { if (e.target.files[0]) updateFirmware(e.target.files[0]); e.target.value = ''; };
$('presetCommit').onclick = commitPresets; $('presetExport').onclick = exportPresets;
$('presetImport').onclick = () => $('filePresets').click();
$('filePresets').onchange = (e) => { if (e.target.files[0]) importPresets(e.target.files[0]); e.target.value = ''; };
$('addNam').onclick = () => $('fileNam').click(); $('addIr').onclick = () => $('fileIr').click();
$('fileNam').onchange = (e) => { addFiles([...e.target.files]); e.target.value = ''; };
$('fileIr').onchange = (e) => { addFiles([...e.target.files]); e.target.value = ''; };
$('addDemo').onclick = loadDemo;
$('addT3k').onclick = () => t3k.startSelect(t3k.getClientId()).catch(fail);
$('t3kId').value = t3k.getClientId(); $('t3kId').onchange = () => t3k.setClientId($('t3kId').value);
$('redir').textContent = location.origin + location.pathname;
// files dropped on the library page
for (const ev of ['dragover', 'dragleave', 'drop']) $('page-files').addEventListener(ev, (e) => {
  e.preventDefault(); $('dropZone').classList.toggle('drop', ev === 'dragover');
  if (ev !== 'drop') return;
  const f = [...e.dataTransfer.files], nam = f.filter((x) => /\.nam$/i.test(x.name)), wav = f.filter((x) => /\.wav$/i.test(x.name));
  if (nam.length || wav.length) addFiles([...nam, ...wav]); else notice('Drop .nam or .wav files here.');
});
const installer = initInstaller({ notice, fail, log, showHelp, isDemo: () => demo, onEdit: (tab = 'edit') => openTab(tab) });
installer.manifest.then((m) => { siteFw = m; });
// keys on the Sound page: not while typing or in a dialog
const PEDAL_KEYS = ['gateOn', 'xOn0', 'xOn1', 'ampOn', 'eqOn', 'cabOn', 'xOn2', 'xOn3', 'xOn4'];
document.addEventListener('keydown', (e) => {
  const t = e.target, typing = /^(TEXTAREA|SELECT)$/.test(t.tagName) || (t.tagName === 'INPUT' && !/^(range|checkbox|radio)$/.test(t.type));
  if (curTab !== 'edit' || !dev.connected || typing || $('ask').open || $('aboutDialog').open || e.altKey) return;
  const k = e.key.toLowerCase(), done = () => e.preventDefault();
  if (e.ctrlKey || e.metaKey) { if (k === 'z') { done(); stepBack(e.shiftKey); } else if (k === 'y') { done(); stepBack(true); } else if (k === 's') { done(); if (!$('edSave').disabled) $('edSave').click(); } return; }
  if (/^[1-9]$/.test(k)) { const c = $(PEDAL_KEYS[k - 1]); if (!e.repeat && !c.closest('.stage').hidden) { done(); c.click(); } }
  else if (k === '[') stepPreset(-1); else if (k === ']') stepPreset(1); else if (k === 'c' && !e.repeat) compare(); else if (k === 't' && !e.repeat) drumUi.tap(e.timeStamp);
});
window.addEventListener('beforeunload', (e) => { if (uploading || installer.busy()) e.preventDefault(); });
if (support.problem) { $('browserWarnTitle').textContent = support.problem.title + '.'; $('browserWarnText').textContent = support.problem.text; $('browserWarn').hidden = false; }
$('offConnect').disabled = !support.midi;
renderLib(); selectBlock('amp'); showTab(location.hash.slice(1) || 'edit'); fromTone3000Callback();
setInterval(poll, 100);
