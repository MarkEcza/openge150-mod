// Round knobs. One setting can have several knobs on the page (on the pedal and in the panel); they move together.
// Drag up/down or left/right, wheel, arrow keys, Shift = fine, double click = default, click on the number = type it.
const ARC = 'M8.21 35.79A19.5 19.5 0 1 1 35.79 35.79';                  // -135 .. +135 degrees
const SEND_MS = 40;                                                      // while turning, a new value goes out at most this often

/** touch(id) is called with every edit. Returns { knob, ctl }. */
export function initControls({ touch }) {
  const ctl = {};
  /** c: { id, label, fmt, tip, min = 0, max = 100, def, step, onEdit(v), send(v) -> Promise }. onEdit comes with every change, send at most every 40 ms. The same id again adds another knob for the same setting. */
  function knob(host, c) {
    const k = ctl[c.id] ??= control(c);
    k.add(host); return k;
  }
  function control(c) {
    const { min = 0, max = 100 } = c, faces = [];
    let v = Math.round((min + max) / 2), label = c.label, lit = true, timer = null, sentAt = 0, waiting = false, sending = false;
    const paint = (f) => {
      const x = (v - min) / (max - min), text = c.fmt(v);
      f.out.textContent = text; f.div.title = c.tip?.(v) ?? ''; f.inp.value = v; f.inp.setAttribute('aria-valuetext', text);
      f.val.setAttribute('stroke-dasharray', `${100 * x} 200`); f.dot.setAttribute('transform', `rotate(${-135 + 270 * x} 22 22)`);
    };
    const show = (n) => { v = n; faces.forEach(paint); };
    async function flush() {                                             // the newest value, one request at a time: heard while turning, without a queue
      timer = null; if (sending) { waiting = true; return; }
      sending = true; waiting = false; sentAt = Date.now();
      try { await c.send(v); } finally { sending = false; if (waiting) plan(); }
    }
    const plan = () => { if (timer === null) timer = setTimeout(flush, Math.max(0, SEND_MS - (Date.now() - sentAt))); };
    const edit = (n) => { show(n); touch(c.id); touch('knob'); c.onEdit?.(n); plan(); };
    const turn = (n) => { n = Math.max(min, Math.min(max, Math.round(n))); if (n !== v) edit(n); };
    /** One click of the wheel or key: named values move by a whole name. */
    const nudge = (d) => { const s = c.step?.() ?? 0; turn(s ? (Math.floor((v + s / 2) / s) + d) * s : v + d * Math.max(1, Math.round((max - min) / 100))); };
    function type(f) {
      if (!/^\d+( ms)?$/.test(c.fmt(v)) || f.div.querySelector('.type')) return;      // names and dB values are not typed
      const i = document.createElement('input'); i.type = 'number'; i.className = 'type'; i.min = min; i.max = max; i.value = v; i.setAttribute('aria-label', label);
      let open = true; const close = (ok) => { if (!open) return; open = false; const n = Number(i.value); i.remove(); if (ok && i.value !== '' && Number.isFinite(n)) turn(n); f.inp.focus(); };
      i.addEventListener('keydown', (e) => { e.stopPropagation(); if (e.key === 'Enter') close(true); if (e.key === 'Escape') close(false); });
      i.addEventListener('blur', () => close(true)); i.addEventListener('pointerdown', (e) => e.stopPropagation());
      f.div.append(i); i.focus(); i.select();
    }
    function add(host) {
      const div = document.createElement('div'); div.className = 'knob';
      div.innerHTML = `<svg viewBox="0 0 44 44" aria-hidden="true"><path class="ring" d="${ARC}"/><path class="val" pathLength="100" d="${ARC}"/><path class="dot" d="M22 21V7"/></svg><span class="kl"></span><output></output><input type="range" min="${min}" max="${max}" value="${min}">`;
      host.append(div);
      const f = { div, host, inp: div.querySelector('input'), out: div.querySelector('output'), val: div.querySelector('.val'), dot: div.querySelector('.dot'), lbl: div.querySelector('.kl') };
      let drag = null;
      f.inp.addEventListener('input', () => edit(+f.inp.value));
      f.inp.addEventListener('keydown', (e) => { const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[e.key]; if (d) { e.preventDefault(); nudge(d); } });
      div.addEventListener('pointerdown', (e) => { if (e.button) return; e.preventDefault(); f.inp.focus({ preventScroll: true }); div.setPointerCapture(e.pointerId); drag = { x: e.clientX, y: e.clientY, v, moved: 0, on: e.target === f.out }; div.classList.add('turning'); });
      div.addEventListener('pointermove', (e) => {
        if (!drag) return;
        const d = drag.y - e.clientY + (e.clientX - drag.x); drag.x = e.clientX; drag.y = e.clientY; drag.moved += Math.abs(d);
        drag.v = Math.max(min, Math.min(max, drag.v + (d * (max - min)) / (e.shiftKey ? 1000 : 180))); turn(drag.v);
      });
      div.addEventListener('pointerup', () => { if (drag?.on && drag.moved < 3) type(f); });
      for (const ev of ['pointerup', 'pointercancel']) div.addEventListener(ev, () => { drag = null; div.classList.remove('turning'); });
      div.addEventListener('dblclick', (e) => { if (e.target !== f.out && c.def !== undefined) turn(c.def); });
      div.addEventListener('wheel', (e) => { e.preventDefault(); if (e.deltaY) nudge(-Math.sign(e.deltaY)); }, { passive: false });
      faces.push(f); paint(f); name(f); div.classList.toggle('dim', !lit);
    }
    const name = (f) => { f.lbl.textContent = label; f.inp.setAttribute('aria-label', label); };
    return {
      add, show, turn, nudge, value: () => v, on: (x) => { lit = x; faces.forEach((f) => f.div.classList.toggle('dim', !x)); },
      label: (t) => { if (label !== t) { label = t; faces.forEach(name); } }, hide: (host, h) => faces.forEach((f) => { if (f.host === host) f.div.hidden = h; }),
    };
  }
  return { knob, ctl };
}

/** Dragging on a picture: move(x, y, start) gets the position as 0..1. */
export function pad(el, move) {
  let on = false;
  const at = (e, start) => { const r = el.getBoundingClientRect(); move((e.clientX - r.left) / r.width, (e.clientY - r.top) / r.height, start); };
  el.addEventListener('pointerdown', (e) => { if (e.button) return; e.preventDefault(); on = true; el.setPointerCapture(e.pointerId); at(e, true); });
  el.addEventListener('pointermove', (e) => { if (on) at(e, false); });
  for (const ev of ['pointerup', 'pointercancel']) el.addEventListener(ev, () => { on = false; });
}
/** New content only when it changed: running animations go on, and nothing is drawn for nothing. */
const drawn = new Map();
export function draw(el, html) { if (drawn.get(el) !== html) { drawn.set(el, html); el.innerHTML = html; } }
