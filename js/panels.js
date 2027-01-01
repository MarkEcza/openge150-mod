// Blocks of the signal chain that need UI firmware v0.25 / DSP firmware v0.5: effect blocks, looper, drums.
// env comes from app.js: { dev, mk, markPick, knob, ctl, fail, notice, isDemo, isTunerOn, fresh(id), touch(id) }.
// fresh(id) = true while the last edit of this control is recent; the reported value is then ignored, so controls do not jump back.
import { SET, DRUM } from './midi.js';
import { FX_BLOCKS, LOOP, LOOP_STATE as S, LOOP_TEXT, fxCopy, fxHas, fxIndex, fxList, fxPedal, fxRange, fxSnap, fxStep, fxText } from './effects.js';
import { PATTERNS, TapTempo, DrumPreview, clampBpm, patternRows } from './drums.js';
import { ask } from './dialog.js';
import { draw as put, pad } from './controls.js';
import { fxPad, fxScope, padPos, padValue, svg, tileOf } from './scope.js';

const $ = (id) => document.getElementById(id);
const DELAY = 3;
/** Mouse and touch count when pressed, the keyboard sends a click without a pointer. */
export function onTap(id, fn) {
  $(id).addEventListener('pointerdown', (e) => { if (!e.button) fn(e.timeStamp); });
  $(id).addEventListener('click', (e) => { if (e.detail === 0) fn(e.timeStamp); });
}
/** Tiles with a picture and a name: [{ name, art, note, keep }], keep = round things stay round */
export function tiles(mk, host, list, empty, pick) {
  host.replaceChildren(...list.map(({ name, art, note, keep }, i) => { const b = mk('button', '', 'tile'), pic = mk('span', '', 'scope'); pic.innerHTML = svg(art, keep); b.append(pic, mk('span', name, 'n')); if (note) b.append(mk('small', note)); b.onclick = () => pick(i); return b; }));
  if (!list.length) host.append(mk('p', empty, 'hint'));
}

// ---------- effect blocks ----------
/** drums: { bpm(), setBpm(v), tap(t) }: arpeggio and slicer follow the drum tempo. */
export function initEffects({ dev, mk, markPick, knob, fail, fresh, touch, drums }) {
  let live = null, shownAvail = null; const knobs = {}, taps = new TapTempo();
  const send = (b, par, v) => dev.fxSet(b, par, v).catch(fail);
  const typeOf = (b) => FX_BLOCKS[b].types[live[b].type] ?? FX_BLOCKS[b].types[0];
  function setType(b, i) { if (!live) return; live[b].type = i; touch('xType' + b); live[b].p.forEach((v, j) => knobs[`x${b}_${j}`].show(v)); draw(); send(b, 1, i); }
  /** Next type that this pedal has */
  function stepType(b, d) { if (!live) return; const t = FX_BLOCKS[b].types, n = t.length; let i = live[b].type; do i = (i + d + n) % n; while (!fxHas(b, i, dev.fxAvail) && i !== live[b].type); setType(b, i); }
  const rows = [];                                                       // per block: chips for the values with names
  FX_BLOCKS.forEach((def, b) => {
    $('xOn' + b).addEventListener('change', () => { if (!live) return; live[b].on = $('xOn' + b).checked; touch('xOn' + b); draw(); send(b, 0, live[b].on ? 1 : 0); });
    $(`x${b}Prev`).onclick = () => stepType(b, -1); $(`x${b}Next`).onclick = () => stepType(b, 1);
    def.types[0].p.forEach((label, j) => {
      const [min, max] = fxRange(b, 2 + j), time = b === DELAY && j === 0, id = `x${b}_${j}`;
      const tip = () => time ? '20 to 1000 ms' : FX_BLOCKS[b].types[live?.[b].type]?.name === 'Whammy' && j === 0 ? 'Semitones with the pedal at the toe; 12 is one octave. At the heel you hear the guitar unchanged.' : label === 'Level' ? '50 is the same level as without the block' : label === 'Mix' ? '0 is only the dry signal' : '';
      const c = { id, label, min, max, def: def.def[j], step: () => { const n = fxList(live?.[b], b, j)?.length; return n ? 100 / (n - 1) : 0; }, fmt: (v) => fxText(live?.[b], b, j, v), tip,
        send: async (raw) => { if (live) { const v = fxSnap(live[b], b, j, raw); await send(b, 2 + j, v); } }, onEdit: (raw) => { if (live) { live[b].p[j] = fxSnap(live[b], b, j, raw); draw(); } } };
      knobs[id] = knob($('bk' + b), c); knob($('xKnobs' + b), c);
    });
    pad($('sb' + b), (x, y) => { if (!live || !fxPad(b, live[b])) return; const [px, py] = padPos(x, y); knobs[`x${b}_0`].turn(padValue(b, 0, px)); knobs[`x${b}_1`].turn(padValue(b, 1, py)); });
  });
  function setTime(v) { const [lo, hi] = fxRange(DELAY, 2); knobs[`x${DELAY}_0`].turn(Math.max(lo, Math.min(hi, Math.round(v)))); }
  onTap('delayTap', (t) => { const ms = taps.interval(t); if (ms && live) setTime(ms); });
  $('delayMs').addEventListener('change', () => { const v = Number($('delayMs').value); if (live && $('delayMs').value && Number.isFinite(v)) setTime(v); $('delayMs').value = String(knobs[`x${DELAY}_0`].value()); });
  const NOTES = [['1/4', 1], ['1/8.', 0.75], ['1/4T', 2 / 3], ['1/8', 0.5], ['1/8T', 1 / 3], ['1/16', 0.25]], noteMs = (f) => Math.round((60000 / drums.bpm()) * f);
  $('delayNotes').replaceChildren(...NOTES.map(([n, f]) => { const x = mk('button', n); x.onclick = () => { if (live) setTime(noteMs(f)); }; return x; }));
  for (const b of [0, 2]) { $('xSlow' + b).onclick = () => drums.setBpm(drums.bpm() - 1); $('xFast' + b).onclick = () => drums.setBpm(drums.bpm() + 1); onTap('xTap' + b, (t) => drums.tap(t)); }

  /** Chips for the values with names (patterns, speeds, intervals) in place of the large knob */
  function chips(b) {
    const x = live[b], t = typeOf(b), key = `${x.type}`, host = $('xPick' + b);
    if (rows[b]?.key !== key) {
      const r = { key, groups: [] };
      host.replaceChildren(...t.p.flatMap((label, j) => {
        const l = fxList(x, b, j); knobs[`x${b}_${j}`].hide($('xKnobs' + b), !!l); if (!l) return [];
        const row = mk('div', '', 'chip-row'), g = mk('div', '', 'chips'); g.setAttribute('role', 'group'); g.setAttribute('aria-label', label);
        g.append(...l.map((name, i) => { const c = mk('button', name); c.onclick = () => knobs[`x${b}_${j}`].turn(fxStep(i, l.length)); return c; })); row.append(mk('b', label), g); r.groups.push([j, g, l.length]); return [row];
      }));
      rows[b] = r;
    }
    for (const [j, g, n] of rows[b].groups) markPick(g, fxIndex(x.p[j], n));
  }
  function draw() {
    if (!live) return;
    const bpm = drums.bpm();
    if (shownAvail !== dev.fxAvail) { shownAvail = dev.fxAvail; FX_BLOCKS.forEach((def, b) => tiles(mk, $('xType' + b), def.types.map((t, i) => ({ name: t.name, art: fxScope(b, tileOf(b, i)), note: !fxHas(b, i, shownAvail) ? 'needs an update' : '' })), '', (i) => setType(b, i))); }
    live.forEach((x, b) => {
      const type = typeOf(b);
      $('nFx' + b).classList.toggle('on', x.on); $('nFx' + b + 'V').textContent = type.name; $('xOn' + b).checked = x.on;
      markPick($('xType' + b), x.type); $('panel-x' + b).classList.toggle('off', !x.on);
      type.p.forEach((label, j) => { const k = knobs[`x${b}_${j}`]; k.label(label); k.on(x.on); });
      chips(b);
      put($('sc' + b), svg(fxScope(b, x, { bpm }))); put($('sb' + b), svg(fxScope(b, x, { bpm, big: true }))); $('sb' + b).classList.toggle('drag', fxPad(b, x));
      if (b === 0) $('fxPedalHint').hidden = !type.pedal;
      if (b === 0 || b === 2) { $('xTempo' + b).hidden = !type.p.includes('Speed'); $('xBpm' + b).textContent = `${bpm} BPM`; }
    });
    markPick($('delayNotes'), NOTES.findIndex(([, f]) => Math.abs(noteMs(f) - live[DELAY].p[0]) <= 1));
    if (document.activeElement !== $('delayMs')) $('delayMs').value = String(live[DELAY].p[0]);
  }
  return {
    show(rec) {
      const old = live; live = fxCopy(rec);
      live.forEach((x, b) => {
        if (old && fresh('xOn' + b)) x.on = old[b].on;
        if (old && fresh('xType' + b)) x.type = old[b].type;
        x.p = x.p.map((v, j) => { if (old && fresh(`x${b}_${j}`)) return old[b].p[j]; if (!old || old[b].p[j] !== v) knobs[`x${b}_${j}`].show(v); return v; });
        if (!old || old[b].type !== x.type) x.p.forEach((v, j) => knobs[`x${b}_${j}`].show(v));      // the text can depend on the type
      });
      draw();
    },
    draw, record: () => (live ? fxCopy(live) : null),
    forget() { live = null; shownAvail = null; },
    pedal: () => fxPedal(live),
  };
}

// ---------- looper ----------
export function initLooper({ dev, notice, fail, fresh, touch }) {
  let l = null, at = 0, asked = 0, levelTimer = null;
  const now = () => Date.now(), active = () => l && l.state >= S.RECORD && l.state <= S.OVERDUB;
  function take(r) { const level = l && fresh('loopLevel') ? l.level : r.level; l = { ...r, level }; at = asked = now(); draw(); }
  async function act(action, value) {
    try {
      const r = await dev.loop(action, value); take(r);
      if (!r.ok && r.state !== S.NONE) notice(action === LOOP.UNDO ? 'There is no overdub to undo or redo.' : 'The pedal did not do this. Its state is shown again.', 'warn');
    } catch (e) { fail(e); }
  }
  const main = () => act(LOOP.MAIN), sec = (v) => `${v.toFixed(1)} s`;
  $('loopMain').onclick = main; $('loopMain2').onclick = main;
  $('loopStop').onclick = () => act(LOOP.STOP); $('loopUndo').onclick = () => act(LOOP.UNDO);
  $('loopClear').onclick = async () => {
    if (await ask({ title: 'Clear the loop?', text: `The recording${l?.len ? ` of ${sec(l.len)}` : ''} is deleted, with its overdubs.`, warn: 'This cannot be undone.', ok: 'Clear' })) act(LOOP.CLEAR);
  };
  $('loopLevel').addEventListener('input', () => {
    const v = +$('loopLevel').value; if (!l) return;
    l.level = v; touch('loopLevel'); draw(); clearTimeout(levelTimer); levelTimer = setTimeout(() => act(LOOP.LEVEL, v), 80);
  });
  /** Between two replies the position is carried on with the clock of the browser. */
  function position() {
    const t = (now() - at) / 1000;
    if (l.state === S.RECORD) { const p = Math.min(80, l.pos + t); return [p, p]; }
    if ((l.state === S.PLAY || l.state === S.OVERDUB) && l.len) return [(l.pos + t) % l.len, l.len];
    return [0, l.len];
  }
  function draw() {
    if (!l) return;
    const no = l.state === S.NONE, text = LOOP_TEXT[l.state] ?? LOOP_TEXT[0], [pos, len] = position();
    $('nLoop').classList.toggle('on', l.state > S.EMPTY); $('nLoop').dataset.state = String(l.state); $('nLoopV').textContent = active() ? `${text.state} ${sec(pos)}` : l.state === S.STOPPED ? `Stopped, ${sec(len)}` : text.state;
    $('loopNa').hidden = !no; $('loopBox').hidden = no; $('loopMain2').disabled = no;
    if ($('loopState').textContent !== text.state) $('loopState').textContent = text.state;      // live region
    $('loopMain').textContent = text.main; $('loopMain2Text').textContent = text.short; $('loopMain2').setAttribute('aria-label', `Looper: ${text.main}`);
    $('loopStop').disabled = !active(); $('loopClear').disabled = l.state <= S.EMPTY;
    $('loopUndo').disabled = !(l.undo || l.redo) || l.state < S.PLAY; $('loopUndo').textContent = !l.undo && l.redo ? 'Redo overdub' : 'Undo overdub';
    $('loopRing').style.setProperty('--l', `${(l.state === S.RECORD ? (pos / 80) * 100 : len ? (pos / len) * 100 : 0).toFixed(1)}`); $('loopFill').style.setProperty('--l', `${l.state === S.RECORD ? (pos / 80) * 100 : len ? (pos / len) * 100 : 0}%`); $('loopPanel').dataset.state = String(l.state);
    $('loopTime').textContent = l.state === S.RECORD ? `${sec(pos)} of at most 80 s` : len ? `${sec(pos)} of ${sec(len)}` : 'Up to 80 s';
    if (!fresh('loopLevel')) $('loopLevel').value = String(l.level); $('loopLevelV').textContent = l.level ? String(l.level) : 'silent';
  }
  return {
    /** Called by the poll of app.js, which already pauses during uploads. Asks often only while something runs and is visible. */
    async poll(visible, quiet) {
      const every = !l ? 0 : l.state === S.NONE ? 5000 : !visible ? 3000 : active() ? 500 : 1500;
      if (quiet && l) return;
      if (now() - asked >= every) { asked = now(); take(await dev.loop()); }
    },
    tick() { if (active()) draw(); },
    forget() { l = null; asked = 0; },
  };
}

// ---------- drums (docs/DRUMS.md) ----------
export function initDrums({ dev, mk, markPick, knob, fail, isDemo, isTunerOn, fresh, touch, onTempo }) {
  const picture = (p, sec) => { const rows = patternRows(p), n = rows[0]?.length ?? 1, w = 372 / n, h = 124 / Math.max(3, rows.length); return rows.map((r, y) => [...r].map((c, i) => c === '.' ? '' : `<rect class="${sec ? 'st' : 'sq'}" x="${(14 + w * i + 1.5).toFixed(1)}" y="${(13 + h * y + 2).toFixed(1)}" width="${(w - 3).toFixed(1)}" height="${(h - 4).toFixed(1)}" rx="3"${sec ? ` style="animation-duration:${sec.toFixed(3)}s;animation-delay:${(((i - n) / n) * sec).toFixed(3)}s"` : ''}/>`).join('')).join(''); };
  const kBpm = knob($('bkDrum'), { id: 'd_bpm', label: 'Tempo', min: DRUM.BPM_MIN, max: DRUM.BPM_MAX, def: 100, fmt: String, tip: () => `${DRUM.BPM_MIN} to ${DRUM.BPM_MAX} BPM. Arpeggio and slicer follow it too.`, onEdit: (v) => edit('bpm', v), send: async () => {} });
  const kLev = knob($('bkDrum'), { id: 'd_level', label: 'Level', def: 60, fmt: (v) => (v ? String(v) : 'silent'), onEdit: (v) => edit('level', v), send: async () => {} });
  let drum = null, lastBpm = 0, bpmTimer = null, levelTimer = null;
  const taps = new TapTempo(), preview = new DrumPreview(() => drum), KEYS = ['on', 'pattern', 'bpm', 'level'];
  const RANGE = `${DRUM.BPM_MIN} to ${DRUM.BPM_MAX} BPM`, HINT = `${RANGE}. Tap at least twice in time.`;
  const send = (id, v) => dev.setSetting(id, v).catch(fail);
  function draw() {
    for (const id of ['drumBtn', 'drumBtn2']) $(id).setAttribute('aria-pressed', String(drum.on));
    $('drumBtnText').textContent = drum.on ? 'Stop' : 'Start'; $('drumBtn2Text').textContent = drum.on ? 'On' : 'Off';
    $('nDrum').classList.toggle('on', drum.on); $('nDrumV').textContent = PATTERNS[drum.pattern] ?? `Pattern ${drum.pattern}`;
    put($('scDrum'), svg(picture(drum.pattern, drum.on ? 240 / drum.bpm : 0)));
    if (!fresh('d_bpm') && kBpm.value() !== drum.bpm) kBpm.show(drum.bpm); if (!fresh('d_level') && kLev.value() !== drum.level) kLev.show(drum.level); kBpm.on(true); kLev.on(drum.on);
    if (lastBpm !== drum.bpm) { lastBpm = drum.bpm; onTempo(); }
    if (document.activeElement !== $('drumBpm')) $('drumBpm').value = String(drum.bpm);
    $('drumLevel').value = String(drum.level); $('drumLevelV').textContent = drum.level ? String(drum.level) : 'silent';
    const host = $('drumPats');
    if (host.children.length !== drum.patterns) tiles(mk, host, Array.from({ length: drum.patterns }, (_, i) => ({ name: PATTERNS[i] ?? `Pattern ${i}`, art: picture(i, 0) })), '', (i) => edit('pattern', i));
    markPick(host, drum.pattern);
    $('drumMinus').disabled = drum.bpm <= DRUM.BPM_MIN; $('drumPlus').disabled = drum.bpm >= DRUM.BPM_MAX;
    sync();
  }
  function edit(key, v) {
    if (!drum) return;
    drum[key] = v; touch('drum_' + key); draw();
    if (key === 'on') send(SET.DRUM_ON, v ? 1 : 0);
    if (key === 'pattern') send(SET.DRUM_PATTERN, v);
    if (key === 'bpm') { clearTimeout(bpmTimer); bpmTimer = setTimeout(() => send(SET.DRUM_TEMPO, v), 120); }
    if (key === 'level') { clearTimeout(levelTimer); levelTimer = setTimeout(() => send(SET.DRUM_LEVEL, v), 60); }
  }
  function setBpm(v) { if (!drum) return; edit('bpm', clampBpm(v)); if (kBpm.value() !== drum.bpm) kBpm.show(drum.bpm); $('drumBpm').value = String(drum.bpm); }
  function sync() {
    $('drumPreview').hidden = !isDemo();
    const on = isDemo() && $('drumPrevOn').checked, play = on && !!drum?.on && !isTunerOn();
    if (play && !preview.running) preview.start().catch(fail); else if (!play && preview.running) preview.stop();
    $('drumPrevText').textContent = !on ? 'Off' : play ? 'Playing' : isTunerOn() ? 'Silent while the tuner runs' : 'Press Start to hear it';
  }
  $('drumBtn').onclick = $('drumBtn2').onclick = () => edit('on', !drum?.on);
  $('drumMinus').onclick = () => setBpm(drum.bpm - 1); $('drumPlus').onclick = () => setBpm(drum.bpm + 1);
  $('drumBpm').addEventListener('change', () => {
    const v = Number($('drumBpm').value); $('drumBpmHint').textContent = HINT; if (!drum) return;
    if (!$('drumBpm').value || !Number.isFinite(v)) { $('drumBpm').value = String(drum.bpm); return; }
    setBpm(v); if (drum.bpm !== v) $('drumBpmHint').textContent = `Set to ${drum.bpm}. The range is ${RANGE}, in whole numbers.`;
  });
  const tap = (t) => { const v = taps.tap(t); if (v) setBpm(v); };
  onTap('drumTap', tap);
  const stepPat = (d) => { if (drum) edit('pattern', (drum.pattern + d + drum.patterns) % drum.patterns); };
  $('drumPrev').onclick = () => stepPat(-1); $('drumNext').onclick = () => stepPat(1);
  $('drumLevel').addEventListener('input', () => edit('level', +$('drumLevel').value));
  $('drumPrevOn').addEventListener('change', sync);
  return {
    show(d) { const old = drum; drum = { ...d }; if (old) for (const k of KEYS) if (fresh('drum_' + k)) drum[k] = old[k]; draw(); },
    forget() { drum = null; sync(); }, sync, tap, setBpm, bpm: () => drum?.bpm ?? 100,
  };
}
