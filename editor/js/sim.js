// Simuliertes Geraet (GD32-SysEx + RT-OTA), wie firmware_gd32/src/main.c und firmware/src/ota.c. Wird vom Demo-Modus des Editors
// und von test/sim_test.mjs benutzt. Der Zustand ist modulweit (ein simuliertes Geraet).
import { enc7, dec7, crc16, crc32 } from './codec.js';
import { PACK_ADDR } from './pack.js';
import { buildFrame } from './update.js';
import { FX_LIVE, FX_RECORD, fxDecode, fxDefaults, fxEncode, fxProblem, fxValueProblem } from './effects.js';

// ---- Geraetezustand ----
export const mem = new Uint8Array(0x280000).fill(0xff);          // Flash ab 0x60000000 (bis Ende Zwischenspeicher)
export const flash = mem.subarray(PACK_ADDR, 0x100000);          // Benutzerbereich ab PACK_ADDR
export let installed = 0;
export const dev = { amp: { on: 1, type: 0, p: [50, 50, 50, 50, 50, 80] }, cab: { on: 1, type: 0 }, ns: { on: 0, p: [40, 35, 60] }, names: ['A', 'B'], irs: ['IR1'] };
const HDR = [0xf0, 0x7d, 0x4f, 0x47];
const ascii = (t) => [...String(t)].map((c) => c.charCodeAt(0) & 0x7f);      // no Buffer: this also runs in the browser
const reply = (cmd, data = []) => Uint8Array.from([...HDR, cmd, ...data, 0xf7]);
/** APPLY: like the DSP, take the model and IR names from the pack in flash (pack.js: header 64 bytes, then 64 bytes per entry). */
function applyPack() {
  if (String.fromCharCode(...flash.subarray(0, 4)) !== 'OGPK') return;
  const nm = flash[8], ni = flash[9], name = (i) => { const b = flash.subarray(64 + 64 * i, 64 + 64 * i + 23); return String.fromCharCode(...b.subarray(0, b.includes(0) ? b.indexOf(0) : 23)); };
  dev.names = Array.from({ length: nm }, (_, i) => name(i)); dev.irs = Array.from({ length: ni }, (_, i) => name(nm + i)); cfg.nCab = ni;
}
function rtHandle(f) {
  const cmd = f[1], n = f[2] | (f[3] << 8), p = f.subarray(4, 4 + n);
  if (crc16(f.subarray(1, 4 + n)) !== (f[4 + n] | (f[5 + n] << 8))) throw new Error('CRC am RT falsch');
  const u32 = (o) => (p[o] | (p[o + 1] << 8) | (p[o + 2] << 16) | (p[o + 3] << 24)) >>> 0;
  let body = [0];
  if (cmd === 0x01) body = [0, 2, 0xef, 0x40, 0x16, 0, ...[PACK_ADDR, 0x100000].flatMap((v) => [v & 255, (v >> 8) & 255, (v >> 16) & 255, v >>> 24]), 0, 0, 0, ...[0x200000, 0x280000].flatMap((v) => [v & 255, (v >> 8) & 255, (v >> 16) & 255, v >>> 24])];
  if (cmd === 0x10) { const a = u32(0); mem.fill(0xff, a, a + 4096); }
  if (cmd === 0x11) { const a = u32(0); mem.set(p.subarray(4), a); }
  if (cmd === 0x12) { const a = u32(0), l = u32(4), c = crc32(mem.subarray(a, a + l)); body = [0, c & 255, (c >> 8) & 255, (c >> 16) & 255, c >>> 24]; }
  if (cmd === 0x14) { const l = u32(0), c = u32(4); if (crc32(mem.subarray(0x200000, 0x200000 + l)) !== c) body = [0xfa]; else { mem.set(mem.subarray(0x200000, 0x200000 + l), 0); installed = l; } }
  if (cmd === 0x13) { applyPack(); body = [0, dev.names.length, dev.irs.length]; }
  const out = [0xfd, 0x80 | cmd, body.length & 255, body.length >> 8, ...body];
  const c = crc16(out.slice(1)); out.push(c & 255, c >> 8);
  return Uint8Array.from(out);
}
// GD32-Selbstupdate: Zwischenspeicher mit Flash-Semantik (nur 1->0 Bits, Loeschen = 0xFF), wie in firmware_gd32/src/main.c
export const GD_MAX = 0x3c000, gdStage = new Uint8Array(GD_MAX).fill(0xff); export let gdApp = null, gdVer = [4, 0];
function gdFw(cmd, p) {
  const u32 = (o) => (p[o] | (p[o + 1] << 8) | (p[o + 2] << 16) | (p[o + 3] << 24)) >>> 0;
  const raw = (st) => reply(cmd + 0x40, [st]);
  const encd = (a) => reply(cmd + 0x40, [...enc7(Uint8Array.from(a))]);
  if (cmd === 0x30) return encd([0, 1, 0x00, 0x00, 0x04, 0x08, GD_MAX & 255, (GD_MAX >> 8) & 255, (GD_MAX >> 16) & 255, GD_MAX >>> 24, ...gdVer]);
  if (cmd === 0x34) { gdStage.fill(0xff, 0, Math.min(GD_MAX, Math.ceil(u32(0) / 2048) * 2048)); return raw(0); }
  if (cmd === 0x31) {
    const off = u32(0), dat = p.subarray(4);
    for (let i = 0; i < dat.length; i++) { if (gdStage[off + i] !== 0xff && gdStage[off + i] !== dat[i]) return raw(2); }
    gdStage.set(dat, off); return raw(0);
  }
  if (cmd === 0x32) { const c = crc32(gdStage.subarray(0, u32(0))); return encd([0, c & 255, (c >> 8) & 255, (c >> 16) & 255, c >>> 24]); }
  if (cmd === 0x33) {
    const l = u32(0), c = u32(4);
    if (crc32(gdStage.subarray(0, l)) !== c) return raw(4);
    gdApp = gdStage.slice(0, l); gdVer = [0, 99]; return raw(0);
  }
  return reply(0x7f, [cmd]);
}
// Settings + presets, as in firmware_gd32/src/main.c: SGET 16 / SSET 17, PGET 04 / PSET 12 / PSEL 13 / COMMIT 14 / PCAP 15.
// Drums: docs/DRUMS.md, effects and looper: docs/EFFECTS_LOOPER.md.
// Older firmware: newUi = false is UI firmware before v0.25 (13-byte SGET reply, 18..1B unknown; mute = true: no answer at all to them),
// drumPatterns = 0 is DSP firmware before v0.5. loopMem = false: the memory test of the looper failed (state 0).
export const cfg = { eq: 1, cabR: 0, pedIn: 0, flags: 0, ch: 0, pedMode: 0, view: 0, nCab: 1, tun: null, trim: 20, cur: 0, dirty: 0, newUi: true, mute: false, loopMem: true, fxAvail: 3, hiss: [50, 9], drumPatterns: 8, drum: { on: 0, pattern: 1, bpm: 100, level: 60 }, live: false, fx: fxEncode(fxDefaults()) };
/** Groups of presets, UI firmware v0.31: names, and the group of every slot (127 = free) */
export const groups = { names: ['My presets', ...Array(15).fill('')], of: Array.from({ length: 96 }, (_, i) => (i < 32 ? 0 : 127)) };
const hasGroups = () => gdVer[0] > 0 || gdVer[1] >= 31, slots = () => (hasGroups() ? 96 : 32);
export const presetMem = Array.from({ length: 96 }, (_, i) => ({ name: ('P' + i).padEnd(16, ' '), core: [1, 0, 1, 0, 0, 50, 50, 50, 50, 50, 80, 40, 35, 60], rsv: [0, 0], fx: fxEncode(fxDefaults()) }));
/** Every command the simulated device received, [cmd, ...data], for tests ("nothing is sent to old firmware"). */
export const rxLog = [];
function presetSelect(i) {                                       // preset_to_blk(); cab on/off is global
  const { core: c, rsv, fx } = presetMem[i];
  cfg.fx = [...fx];
  cfg.cur = i; cfg.dirty = 0;
  dev.amp.on = c[0]; dev.amp.type = c[1] < dev.names.length ? c[1] : 0; dev.cab.type = c[3] < dev.irs.length ? c[3] : 0; dev.ns.on = c[4];
  dev.amp.p = c.slice(5, 11); dev.ns.p = c.slice(11, 14);
  cfg.eq = rsv[0] & 1 ? 0 : 1; cfg.pedIn = (rsv[0] >> 1) & 1; cfg.pedMode = (rsv[0] >> 2) & 1; cfg.cabR = rsv[1] > cfg.nCab ? 0 : rsv[1];
}
function presetCapture(i) {                                      // blk_to_preset()
  presetMem[i] = { name: presetMem[i].name, core: [dev.amp.on, dev.amp.type, dev.cab.on, dev.cab.type, dev.ns.on, ...dev.amp.p, ...dev.ns.p], rsv: [(cfg.eq ? 0 : 1) | (cfg.pedIn << 1) | (cfg.pedMode << 2), cfg.cabR], fx: [...cfg.fx] };
  if (i === cfg.cur) cfg.dirty = 0;
}
function sset(id, v) {
  const flag = (bit) => { if (v) cfg.flags &= ~bit; else cfg.flags |= bit; };
  if (id === 0) { cfg.eq = v ? 1 : 0; cfg.dirty = 1; } else if (id === 1) { if (v > cfg.nCab) return 1; cfg.cabR = v; cfg.dirty = 1; }
  else if (id === 2) { cfg.pedIn = v ? 1 : 0; cfg.dirty = 1; } else if (id === 3) flag(1); else if (id === 4) flag(2); else if (id === 5) flag(4);
  else if (id === 6) { dev.cab.on = v ? 1 : 0; flag(8); }
  else if (id === 7) { if (v) cfg.flags |= 16; else cfg.flags &= ~16; }
  else if (id === 8) { if (v > 16) return 1; cfg.ch = v; }
  else if (id === 9) { cfg.view = v ? 2 : 0; cfg.tun = v ? { hz10: 824, conf: 120 } : null; }
  else if (id === 18 && hasGroups()) { if (v > 1) return 1; if (v) cfg.flags |= 32; else cfg.flags &= ~32; }
  else if (id === 11) { if (v > 40) return 1; cfg.trim = v; }
  else if (id >= 12 && id <= 15) {
    if (!cfg.newUi || !cfg.drumPatterns) return 1;
    const [lo, hi, key] = { 12: [0, 1, 'on'], 13: [0, cfg.drumPatterns - 1, 'pattern'], 14: [40, 240, 'bpm'], 15: [0, 100, 'level'] }[id];
    if (v < lo || v > hi) return 1;
    cfg.drum[key] = v;
  } else if (id === 16 || id === 17) { if (!cfg.newUi || cfg.fxAvail < 3 || v > (id === 16 ? 100 : 18)) return 1; cfg.hiss[id - 16] = v; }
  else if (id !== 10) return 1;
  return 0;
}
// ---- Looper: advances in real time (clock can be replaced in tests), nothing is recorded ----
export const looper = { state: 1, t0: 0, len: 0, level: 80, flags: 0, clock: () => Date.now() };
const LOOP_MAX = 80000;
function loopRun() {                                             // recording stops at 80 s and starts playing
  const l = looper, t = l.clock() - l.t0;
  if (l.state === 2 && t >= LOOP_MAX) { l.len = LOOP_MAX; l.state = 3; l.t0 += LOOP_MAX; }
}
function loopCmd(action, v) {
  const l = looper, now = l.clock();
  if (!cfg.loopMem) return action === 0 ? 0 : 1;
  loopRun();
  const close = () => { l.len = Math.max(100, now - l.t0); l.t0 = now; };
  if (action === 1) {
    if (l.state === 1) { l.state = 2; l.t0 = now; } else if (l.state === 2) { close(); l.state = 3; }
    else if (l.state === 3) { l.state = 4; l.flags = 1; } else if (l.state === 4) l.state = 3;
    else { l.state = 3; l.t0 = now; }
  } else if (action === 2) { if (l.state === 2) close(); if (l.state > 1) l.state = 5; }
  else if (action === 3) { if (!l.flags || l.state < 3) return 1; if (l.state === 4) l.state = 3; l.flags = l.flags & 1 ? 2 : 1; }
  else if (action === 4) { l.state = 1; l.len = 0; l.flags = 0; }
  else if (action === 5) { if (v > 100) return 1; l.level = v; }
  else if (action !== 0) return 1;
  return 0;
}
function loopReply(st) {
  loopRun();
  const l = looper, t = l.clock() - l.t0, len = l.state === 2 ? t : l.len, pos = l.state === 2 ? t : l.state === 3 || l.state === 4 ? t % l.len : 0, w = (ms) => { const x = Math.floor(ms / 100); return [x >> 7, x & 127]; };
  return reply(0x5b, cfg.loopMem ? [st, l.state, ...w(pos), ...w(len), l.level, l.flags] : [st, 0, 0, 0, 0, 0, l.level, 0]);
}
function fxCmd(cmd, d) {
  const dsp = cfg.drumPatterns > 0;
  if (cmd === 0x18) return d[0] < slots() || d[0] === FX_LIVE ? reply(0x58, [dsp ? cfg.fxAvail : 0, ...(d[0] === FX_LIVE ? cfg.fx : presetMem[d[0]].fx)]) : reply(0x7f, [cmd]);
  if (cmd === 0x19) {
    const [b, par, hi, lo] = d, v = (hi << 7) | lo;
    if (!dsp || fxValueProblem(b, par, v)) return reply(0x59, [1]);
    const o = 6 * b; if (par < 2) cfg.fx[o + par] = v; else if (par === 2) { cfg.fx[o + 2] = hi; cfg.fx[o + 3] = lo; } else cfg.fx[o + 1 + par] = v;
    cfg.dirty = 1; return reply(0x59, [0]);
  }
  if (cmd === 0x1a) {
    const i = d[0], rec = [...d.subarray(1)];
    if (!dsp || i >= slots() || rec.length !== FX_RECORD || fxDecode(rec).some((_, b) => rec[6 * b] > 1) || fxProblem(fxDecode(rec))) return reply(0x5a, [1]);
    presetMem[i].fx = rec; if (i === cfg.cur) presetSelect(i);
    return reply(0x5a, [0]);
  }
  return dsp ? loopReply(loopCmd(d[0], (d[1] << 7) | d[2])) : reply(0x5b, [1, 0, 0, 0, 0, 0, looper.level, 0]);
}
function gdCfg(cmd, d) {
  if (cmd >= 0x18 && cmd <= 0x1b) return cfg.newUi ? fxCmd(cmd, d) : cfg.mute ? 'mute' : reply(0x7f, [cmd]);
  if (cmd === 0x16) {
    const t = cfg.tun, m = cfg.drum, old = [cfg.eq, cfg.cabR, cfg.pedIn, cfg.flags, cfg.ch, cfg.pedMode, cfg.view, cfg.nCab, ...(t ? [(t.hz10 >> 7) & 127, t.hz10 & 127, t.conf, 1] : [0, 0, 0, 0]), cfg.trim];
    return reply(0x56, cfg.newUi ? [...old, m.on, m.pattern, m.bpm >> 7, m.bpm & 127, m.level, cfg.drumPatterns, cfg.fxAvail >= 3 ? 1 : 0, ...cfg.hiss] : old);
  }
  if (cmd === 0x17) { const [id, hi, lo] = d, v = (hi << 7) | lo; return reply(0x57, [sset(id, v)]); }
  if (cmd === 0x1c && hasGroups()) return d[0] === 127 ? reply(0x5c, [96, 16, ...groups.of]) : reply(0x5c, [d[0], ...ascii(groups.names[d[0]].padEnd(16, ' '))]);
  if (cmd === 0x1d && hasGroups()) {
    if (d[0] === 0) { const n = String.fromCharCode(...d.subarray(2)).trimEnd(); if (d[1] > 15 || (!n && groups.of.includes(d[1]))) return reply(0x5d, [1]); groups.names[d[1]] = n; return reply(0x5d, [0]); }
    if (d[1] > 95 || (d[2] !== 127 && !groups.names[d[2]])) return reply(0x5d, [1]);
    groups.of[d[1]] = d[2]; return reply(0x5d, [0]);
  }
  if (cmd === 0x04) { const p = presetMem[d[0]]; return reply(0x44, [...ascii(p.name), ...p.core, p.rsv[0], p.rsv[1]]); }
  if (cmd === 0x12) {
    const i = d[0], body = [...d.subarray(1)];
    presetMem[i] = { name: String.fromCharCode(...body.slice(0, 16)), core: body.slice(16, 30), rsv: body.length >= 32 ? [body[30], body[31]] : [0, 0], fx: presetMem[i].fx };
    if (i === cfg.cur) presetSelect(i);                          // the firmware reloads the current preset, unsaved changes are gone
    return reply(0x52, [0]);
  }
  if (cmd === 0x13) { if (d[0] >= slots()) return reply(0x53, [1]); presetSelect(d[0]); return reply(0x53, [0]); }
  if (cmd === 0x14) return reply(0x54, [0]);
  if (cmd === 0x15) { if (d[0] >= slots()) return reply(0x55, [1]); presetCapture(d[0]); return reply(0x55, [0]); }
  if (cmd === 0x11) {
    if (d[0] === 0) { cfg.pedMode = d[2] ? 1 : 0; cfg.dirty = 1; } else if (d[0] !== 1) return reply(0x51, [1]);
    return reply(0x51, [0]);
  }
  return null;
}
// ---- The memory chip with Mooer's settings: 64 KB, two used sectors ----
export const mooerMem = new Uint8Array(0x10000).fill(255);
for (const a of [0x1000, 0xd000]) for (let i = 0; i < 4096; i++) mooerMem[a + i] = (i * 7 + (i >> 8) + (a >> 12)) & 255;
export const memFault = { flips: 0 };                            // tests: so many data blocks arrive damaged
function memRead(p) {
  const a = (p[1] | (p[2] << 8) | (p[3] << 16) | (p[4] << 24)) >>> 0, out = (...b) => reply(0x75, [...enc7(Uint8Array.from(b))]);
  if (p[0] === 0) return out(0, 0xef, 0x40, 0x10);
  if (p[0] === 1 && !(a & 255)) { const b = mooerMem.slice(a, a + 256); if (memFault.flips > 0) { memFault.flips--; b[3] ^= 1; } return out(0, ...b); }
  if (p[0] === 2 && !(a & 4095)) { const c = crc32(mooerMem.subarray(a, a + 4096)); return out(0, c & 255, (c >> 8) & 255, (c >> 16) & 255, c >>> 24); }
  return out(1);
}
function gd32(msg) {
  const cmd = msg[4], d = msg.subarray(5, msg.length - 1);
  rxLog.push([cmd, ...d]); if (rxLog.length > 5000) rxLog.splice(0, 2500);
  if (cmd === 0x01) return reply(0x41, gdVer);
  if (cmd === 0x02) {
    const w = (v) => [v >> 7, v & 127];
    let lvIn = 80, lvOut = 100;
    if (cfg.live) { lvIn = Math.round(72 + 22 * Math.abs(Math.sin(Date.now() / 700)) + 6 * Math.random()); lvOut = cfg.view === 2 ? 0 : Math.max(0, Math.round(lvIn + 6 - (100 - dev.amp.p[5]) * 0.76)); }
    return reply(0x42, [1, lvIn, lvOut, 1 | (dev.names.length ? 4 : 0) | 8, dev.amp.on, dev.amp.type, dev.cab.on, dev.cab.type, dev.ns.on, dev.names.length, dev.irs.length, 100, cfg.pedMode, 31, 127, ...dev.amp.p.flatMap(w), ...dev.ns.p.flatMap(w), cfg.cur, cfg.dirty, cfg.ch]);
  }
  if (cmd === 0x03) return reply(0x43, [...ascii(d[0] === 0 ? dev.names[d[1]] : dev.irs[d[1]])]);
  if (cmd === 0x10) {
    const [b, par, hi, lo] = d, v = (hi << 7) | lo, t = b === 2 ? dev.amp : b === 3 ? dev.cab : dev.ns;
    if (b === 5) return reply(0x50, [par ? 3 : sset(0, v)]);     // EQ: on/off only
    if (b === 3 && par === 0) return reply(0x50, [sset(6, v)]);
    cfg.dirty = 1;
    if (par === 0) t.on = v; else if (par === 1) t.type = v; else t.p[par - 2] = v;
    return reply(0x50, [0]);
  }
  { const r = gdCfg(cmd, d); if (r) return r; }
  if (cmd === 0x20) { const f = dec7(d); return reply(0x21, [...enc7(rtHandle(f))]); }
  if (cmd >= 0x30 && cmd <= 0x34) return gdFw(cmd, dec7(d));
  if (cmd === 0x35 && (gdVer[0] > 0 || gdVer[1] >= 29)) return memRead(dec7(d));
  return reply(0x7f, [cmd]);
}
let listener = null;
/** Same shape as the result of navigator.requestMIDIAccess(): one input and output "OpenGE150 MIDI". */
export function simAccess() {
  return {
    inputs: new Map([['i', { name: 'OpenGE150 MIDI', open: async () => {}, set onmidimessage(f) { listener = f; } }]]),
    outputs: new Map([['o', { name: 'OpenGE150 MIDI', open: async () => {}, send: (d) => { const r = gd32(Uint8Array.from(d)); if (r !== 'mute') setTimeout(() => listener && listener({ data: r }), 1); } }]]),
  };
}

/** Demo mode: names, version and some presets for the simulated device. */
export function simSetup({ version = [0, 25], models = ['Demo Clean', 'Demo Crunch', 'Demo Lead'], irs = ['Demo Cab 1x12', 'Demo Cab 4x12'] } = {}) {
  gdVer = version; dev.names = models; dev.irs = irs; cfg.nCab = irs.length; cfg.live = true; cfg.cur = 0; cfg.flags &= ~32;
  groups.names = ['My presets', ...(hasGroups() ? ['Song X'] : []), ...Array(hasGroups() ? 14 : 15).fill('')]; groups.of = presetMem.map((_, i) => (i < 32 ? 0 : i < 35 ? 1 : 127));
  const P = [['Clean', 0, 0, 0, [46, 52, 48, 58, 54, 84]], ['Edge of breakup', 1, 0, 0, [44, 48, 56, 60, 52, 80]], ['Crunch', 1, 1, 1, [62, 54, 60, 55, 50, 74]], ['Lead', 2, 1, 1, [72, 50, 66, 58, 56, 72]], ['Tight rhythm', 2, 1, 1, [66, 58, 38, 62, 60, 70]], ['Dark jazz', 0, 0, 0, [40, 60, 50, 34, 40, 82]]];
  if (hasGroups()) { P[32] = ['Verse', 0, 0, 0, [44, 52, 50, 54, 52, 84]]; P[33] = ['Chorus', 2, 1, 1, [60, 52, 50, 58, 54, 72]]; P[34] = ['Solo', 2, 1, 1, [70, 50, 62, 56, 54, 74]]; }
  presetMem.forEach((p, i) => { const d = P[i]; p.name = (d ? d[0] : '').padEnd(16, ' '); if (d) p.core = [1, d[1], 1, d[2], d[3], ...d[4], 42, 35, 60]; });
  const FX = { 0: [[0, 0, [55, 40, 50]], [2, 0, [25, 45, 40]], [4, 1, [45, 55, 30]]], 1: [[1, 0, [35, 55, 55]], [4, 2, [40, 60, 22]]], 3: [[1, 0, [30, 60, 65]], [3, 1, [420, 35, 28]], [4, 1, [50, 50, 25]]], 4: [[1, 1, [45, 50, 50]]], 5: [[4, 0, [35, 40, 20]]] };
  if (hasGroups()) Object.assign(FX, { 32: [[2, 0, [25, 45, 40]], [4, 1, [50, 55, 28]]], 33: [[1, 1, [35, 55, 50]]], 34: [[1, 0, [40, 55, 60]], [3, 1, [420, 35, 28]], [4, 1, [50, 50, 25]]] });
  for (const i in FX) { const rec = fxDefaults(); for (const [b, type, p] of FX[i]) rec[b] = { on: true, type, p }; presetMem[i].fx = fxEncode(rec); }
  presetSelect(1);
}

/** Demo mode: a simulated pedal in update mode (same shape as a WebHID device). It accepts one session, like the real bootloader, and stores nothing. */
export function simHid(eraseMs = 2500) {
  const listeners = new Set(); let rx = [], used = false;
  const answer = (payload, ms = 0) => setTimeout(() => {
    const f = buildFrame(payload);
    for (let o = 0; o < f.length; o += 63) { const c = f.subarray(o, o + 63), r = new Uint8Array(64); r[0] = c.length; r.set(c, 1); listeners.forEach((fn) => fn({ data: new DataView(r.buffer) })); }
  }, ms);
  return {
    productName: 'GE150 Bootloader (simulated)', opened: false, async open() { this.opened = true; }, async close() { this.opened = false; },
    addEventListener(_, fn) { listeners.add(fn); }, removeEventListener(_, fn) { listeners.delete(fn); },
    async sendReport(_, d) {
      rx.push(...d.subarray(1, 1 + d[0]));
      for (;;) {
        const n = rx.length >= 4 ? rx[2] | (rx[3] << 8) : Infinity;
        if (rx.length < n + 6) return;
        const p = rx.splice(0, n + 6).slice(4, 4 + n);
        if (used) continue;                                      // one session per power-up: no answers after the first one
        if (p[0] === 0x00) { const name = new Uint8Array(57); name[0] = 1; name.set(ascii('MOOER_GE150'), 1); answer(name); }
        else if (p[0] === 0x02) answer([3, 1], eraseMs);
        else if (p[0] === 0x04 || p[0] === 0x06) answer([p[0] + 1, 1]);
        else if (p[0] === 0xff) used = true;
      }
    },
  };
}
