// Pictures of what a block does to the sound, drawn from its settings: on the pedals (small), as effect tiles, and as the large pad
// that can be dragged. Only strings are made here, no access to the page or the device.
import { FX_BLOCKS, WHAMMY, fxIndex, fxList, fxRange } from './effects.js';

export const W = 400, H = 150;
const X0 = 14, X1 = 386, Y0 = 136, Y1 = 14, MID = 75;
const f1 = (v) => (Math.round(v * 10) / 10).toString();
const at = (x) => X0 + (X1 - X0) * x, up = (y) => Y0 + (Y1 - Y0) * y;
const tenth = (v) => Math.floor((v + 5) / 10);

/** Arpeggio notes in semitones and slicer steps (left, right; lowest bit first), as in firmware/src/effects.c. */
export const ARP_NOTES = [[0, 12], [0, 7, 12, 7], [0, 4, 7, 12], [0, 3, 7, 12], [0, 3, 7, 12, 7, 3], [0, 5, 7, 12], [0, 4, 7, 11, 12, 11, 7, 4], [0, 3, 7, 10, 12, 10, 7, 3], [0, 3, 6, 9, 12, 9, 6, 3], [0, 3, 5, 7, 10, 12, 15, 12], [0, 12, 24, 12, 7, 19, 0, 24]];
export const SLICE_STEPS = [[0x55, 0x55], [0xaa, 0xaa], [0xdd, 0xdd], [0x49, 0x49], [0x5b, 0x5b], [0x6d, 0x6d], [0x55, 0xaa], [0x33, 0xcc], [0x2d, 0xd2], [0x17, 0xe8], [0x9d, 0x6b]];
/** Cutoff of the sixteen steps of the step filter, 0 .. 100; semitones of the harmony voices above the root of a major key; the two strongest tones of A E I O U in Hz; vowel pairs. */
export const STEP_FILTER = [20, 75, 45, 95, 10, 60, 85, 35, 100, 25, 70, 50, 5, 90, 40, 65];
const HARM = [[-12], [-8], [-7], [-5], [-3], [4], [5], [7], [9], [12], [4, 7]], VOWEL = [[700, 1150], [450, 1900], [300, 2300], [450, 800], [320, 700]];
export const VOWEL_PAIRS = [[3, 0], [4, 0], [0, 1], [0, 2], [1, 2], [3, 1], [4, 2], [2, 0], [0, 3], [0, 4], [2, 4]];
/** Steps per quarter note of the eleven speeds. */
export const STEPS_PER_BEAT = [24, 32, 48, 64, 72, 96, 128, 144, 192, 288, 384].map((n) => n / 48);

/** A curve through fn(0..1) = -1..1 */
function curve(fn, n = 160) { let d = ''; for (let i = 0; i <= n; i++) d += `${i ? 'L' : 'M'}${f1(at(i / n))} ${f1(MID - 56 * Math.max(-1.05, Math.min(1.05, fn(i / n))))}`; return d; }
const line = (d, cls = 'sl') => `<path class="${cls}" d="${d}"/>`;
/** The area under fn(0..1) = 0..1 */
function area(fn, n = 90) { let d = ''; for (let i = 0; i <= n; i++) d += `${i ? 'L' : 'M'}${f1(at(i / n))} ${f1(up(Math.max(0, Math.min(1, fn(i / n)))))}`; return line(`${d}L${X1} ${Y0}L${X0} ${Y0}Z`, 'sf') + line(d); }
/** Envelope around the middle, filled with a tone */
function tone(env, cycles = 26) { const d = curve((t) => env(t) * Math.sin(2 * Math.PI * cycles * t), 420); return line(d, 'sl thin') + line(curve(env), 'sg') + line(curve((t) => -env(t)), 'sg'); }
/** Steps that light up one after the other: total = seconds for one round */
const step = (i, n, sec, x, y, w, h) => `<rect class="st" x="${f1(x)}" y="${f1(y)}" width="${f1(w)}" height="${f1(h)}" rx="4" style="animation-duration:${sec.toFixed(3)}s;animation-delay:${(((i - n) / n) * sec).toFixed(3)}s"/>`;

const TAU = 2 * Math.PI, sin = Math.sin, tanh = Math.tanh;
const saw = (ph, k) => { let y = 0; for (let h = 1; h <= k; h++) y += (Math.min(1, k + 1 - h) * sin(h * ph)) / h; return y * 0.6; };

const FX = [
  ([s, a]) => area((t) => { const e = Math.exp(-3.2 * t) * 0.92, k = 1 - 0.82 * s, att = 1 - Math.exp(-t / (0.01 + 0.09 * a)); return (e * (1 - att) + (0.62 * e ** k + 0.2 * s) * att) * (1 - Math.exp(-t / 0.012)); }),
  ([d, t]) => line(curve((x) => { const y = sin(TAU * 3 * x); return (0.35 + 0.55 * t) * tanh(y * (0.8 + 2.2 * d)) + (0.45 - 0.4 * t) * y; })),
  ([s, r], st) => wah(0.15 + 0.6 * s, r, st) + `<path class="sg" d="M${f1(at(0.12))} 126H${f1(at(0.12 + 0.76 * s))}"/>`,
  ([s, r], st) => wah(0.15 + 0.65 * s, r, st),
  (p, st, v) => { const n = WHAMMY[tenth(v[0])], y = (k) => MID - (56 * k) / 24; return line(`M${X0} ${MID}H${X1}`, 'sg') + line(`M${X0} ${MID}C${at(0.45)} ${MID} ${at(0.5)} ${f1(y(n))} ${X1} ${f1(y(n))}`) + dot(X0 + 4, MID, 'end') + dot(X1 - 4, y(n), 'end'); },
  ([f, g]) => line(curve((x) => saw(TAU * (3 * x + (g > 0 ? 1.6 * Math.max(0, x - 0.5 + 0.35 * g) ** 2 / (0.2 + g) : 0)) + (x > 0.5 ? 0 : 0), 1 + 13 * f), 300)),
  ([f, r]) => line(curve((x) => { const t = (x * 2) % 1, s = t < 0.5 ? 1 : -1, u = (t % 0.5) / 0.5; return s * (0.55 * (1 - Math.exp(-u * (3 + 40 * f))) + 0.42 * r * Math.exp(-3.4 * u) * sin(TAU * u * (1.5 + 6 * f))); }, 300)),
  (p, st, v, bpm) => arp(v, bpm), (p, st, v, bpm) => arp(v, bpm),
  ([s, u]) => line(curve((x) => (0.5 * sin(TAU * 4 * x) + 0.62 * s * sin(TAU * 2 * x) + 0.42 * u * sin(TAU * 8 * x)) / (0.62 + 0.4 * s + 0.25 * u))) + line(curve((x) => 0.8 * s * sin(TAU * 2 * x)), 'sg'),
  ([a]) => tone((t) => 0.95 * (1 - Math.exp(-t / (0.02 + 0.45 * a)))),
  ([r, b]) => { const n = Math.round(70 - 58 * r), q = Math.max(1.5, 16 * (1 - b) ** 1.5); return line(curve((x) => 0.9 * sin(TAU * 1.5 * x)), 'sg') + line(curve((x) => Math.round(0.9 * q * sin((TAU * 1.5 * Math.floor(x * n)) / n)) / q, 420)); },
  (p, st, v) => harmony(v[0]), ([f, a]) => area((t) => (0.3 + 0.62 * (0.4 + 0.6 * f)) * (1 - Math.exp(-t / (0.03 + 0.3 * a)))),
  ([s, w]) => line(curve((x) => { const t = (x * 3) % 1; return 0.9 - 1.8 * ((t * (1 + 2.6 * s + 1.2 * w * (1 - x))) % 1); }, 420)),
  (p, st, v) => harmony(v[0]),
  ([d, k]) => line(curve((x) => (sin(TAU * 2 * x) + 0.8 * d * sin(TAU * 4 * x) + 0.6 * d * sin(TAU * 6 * x) + 0.9 * k * Math.exp(-5 * x) * sin(TAU * 12 * x)) / (1 + 1.1 * d + 0.5 * k), 320)),
  (p, st, v) => { const [a, b] = VOWEL_PAIRS[tenth(v[0])].map((i) => VOWEL[i]), f = ([x, y]) => (t) => { const hz = 200 * 17.5 ** t, pk = (c) => 1 / (1 + (9 * Math.log2(hz / c)) ** 2 / 4); return 0.08 + 0.84 * Math.max(pk(x), 0.8 * pk(y)); }; return area(f(b), 160) + line(wave(f(a)), 'sg'); },
];
const wave = (fn, n = 160) => { let d = ''; for (let i = 0; i <= n; i++) d += `${i ? 'L' : 'M'}${f1(at(i / n))} ${f1(up(fn(i / n)))}`; return d; };
/** A short melody (thin) and the voices that go with it */
function harmony(v) {
  const y = (k) => f1(MID - 3.4 * (k - 3)), w = (X1 - X0) / 8; let o = '';
  [0, 2, 4, 5, 7, 5, 4, 2].forEach((n, i) => { const x = f1(X0 + w * i + 4); o += line(`M${x} ${y(n)}h${f1(w - 8)}`, 'sg') + HARM[tenth(v)].map((k) => line(`M${x} ${y(n + k)}h${f1(w - 8)}`)).join(''); });
  return o;
}
function wah(f, q) { return area((x) => { const d = (x - f) * 7; return (0.24 + 0.7 * q) / (1 + d * d * (1 + 5 * q)) + 0.1 * Math.exp(-3 * x); }); }
function arp([pat, speed], bpm) {
  const s = ARP_NOTES[tenth(pat)], n = s.length, w = (X1 - X0) / n, sec = (n / STEPS_PER_BEAT[tenth(speed)]) * (60 / bpm), top = Math.max(...s);
  return s.map((k, i) => { const h = 20 + (98 * k) / Math.max(12, top); return step(i, n, sec, X0 + w * i + 3, Y0 - h, w - 6, h); }).join('');
}
const DRIVE = [
  ([g, t]) => clip(t, (y) => tanh(y * (1 + 7 * g))), ([g, t]) => clip(t, (y) => Math.max(-1, Math.min(1, y * (1.5 + 14 * g)))), ([g, t]) => clip(t, (y) => { const z = y * (2 + 24 * g); return z > 0 ? Math.min(1, z) : Math.max(-0.62, 0.7 * z); }),
  ([g, t]) => clip(t, (y) => Math.max(-0.95, Math.min(1, (2 * Math.abs(y) - 0.9) * (1.5 + 9 * g)))), ([g, t]) => clip(t, (y) => Math.max(-1, Math.min(1, y * (6 + 40 * g)))),
];
function clip(t, fn) { return line(curve((x) => 0.8 * sin(TAU * 2 * x)), 'sg') + line(curve((x) => { const a = sin(TAU * 2 * x), y = fn(a); return 0.92 * ((0.45 + 0.55 * t) * y + (0.55 - 0.55 * t) * (0.7 * y + 0.3 * a)); }, 240)); }
const lfo = (r, d, ph) => curve((x) => 0.95 * d * sin(TAU * ((1 + 7 * r) * x + ph)));
const MOD = [
  ([r, d]) => line(lfo(r, d, 0.25), 'sg') + line(lfo(r, d, 0)), ([r, d]) => line(curve((x) => { const t = ((1 + 7 * r) * x) % 1; return 0.95 * d * (4 * Math.abs(t - 0.5) - 1); }, 300)),
  ([r, d]) => [0, 0.12, 0.24, 0.36].map((ph, i) => line(lfo(r, d, ph), i ? 'sg' : 'sl')).join(''), ([r, d]) => tone((x) => 0.95 * (1 - d * (0.5 - 0.5 * sin(TAU * (1 + 7 * r) * x)))),
  ([r, d]) => line(curve((x) => 0.9 * d * sin(TAU * (1 + 7 * r) * x))) + line(curve((x) => 0.55 * d * sin(TAU * (0.8 + 5.8 * r) * x + 2)), 'sg'),
  ([f, d]) => { const m = (x) => 1 - d + d * sin(TAU * (2 + 9 * f) * x); return line(curve((x) => 0.92 * sin(TAU * 5 * x) * m(x), 420)) + line(curve((x) => 0.92 * m(x)), 'sg'); },
  (p, st, [speed, pat], bpm) => { const s = SLICE_STEPS[tenth(pat)], w = (X1 - X0) / 8, sec = (8 / STEPS_PER_BEAT[tenth(speed)]) * (60 / bpm); let o = ''; for (let i = 0; i < 8; i++) for (const c of [0, 1]) { const on = (s[c] >> i) & 1; o += on ? step(i, 8, sec, X0 + w * i + 3, 18 + 60 * c, w - 6, 52) : `<rect class="se" x="${f1(X0 + w * i + 3)}" y="${66 + 60 * c}" width="${f1(w - 6)}" height="4" rx="2"/>`; } return o; },
  ([r, d]) => line(curve((x) => 0.85 * sin(TAU * (8 * x + 0.9 * d * sin(TAU * (1 + 3 * r) * x))), 420)),
  ([r, d]) => `<text class="tx" x="${X0}" y="24">L</text><text class="tx" x="${X0}" y="140">R</text>` + line(curve((x) => 0.9 * d * Math.max(-1, Math.min(1, 1.5 * sin(TAU * (1 + 7 * r) * x))), 300)),
  ([r, d]) => line(curve((x) => 0.8 * sin(TAU * 4 * (x - 0.04 * d)) * 1), 'sg') + line(curve((x) => 0.9 * sin(TAU * (4 + 0.3 + 1.2 * r) * x))),
  (p, st, [speed], bpm) => { const w = (X1 - X0) / 16, sec = (16 / STEPS_PER_BEAT[tenth(speed)]) * (60 / bpm); return STEP_FILTER.map((v, i) => { const h = 12 + 1.06 * v; return step(i, 16, sec, X0 + w * i + 2, Y0 - h, w - 4, h); }).join(''); },
];
const DELAY = [0, 1, 2, 3, 4, 5].map((type) => ([t, f], st, [ms]) => {
  if (type === 5) { const side = (dt, h0, y, s) => { let o = ''; for (let k = 1, x = dt, h = h0; x <= 1.001 && h > 0.03 && k < 50; k++, x += dt, h *= Math.min(0.93, Math.max(0.04, f))) o += `<path class="sb${s < 0 ? '' : ' alt'}" style="stroke-width:8" d="M${f1(at(x))} ${y}v${f1(s * 56 * h)}"/>`; return o; }, d = Math.max(0.02, ms / 1000), h = Math.max(0.08, f); return `<path class="sb" d="M${X0} ${Y0}V${Y1}"/>` + side(d, h, 72, -1) + side(0.75 * d, h, 78, 1); }
  let o = `<path class="sb" d="M${X0} ${Y0}V${Y1}"/>`; const dt = Math.max(0.02, ms / 1000);
  for (let k = 1, x = dt, h = Math.max(0.04, f); x <= 1.001 && h > 0.015 && k < 40; k++, x += dt, h *= Math.min(0.93, Math.max(0.04, f))) {
    if (type === 3) { const w = Math.min(dt * 0.9, 0.3); o += `<path class="sf" d="M${f1(at(x - w))} ${Y0}L${f1(at(x))} ${f1(up(h))}V${Y0}Z"/><path class="sl" d="M${f1(at(x - w))} ${Y0}L${f1(at(x))} ${f1(up(h))}V${Y0}"/>`; }
    else o += `<path class="sb${type === 2 && k % 2 ? ' alt' : ''}" style="stroke-width:${type === 1 || type === 4 ? f1(8 + 2 * Math.min(k, 6)) : 8};opacity:${f1(type === 1 || type === 4 ? Math.max(0.3, 1 - 0.13 * k) : 1)}" d="M${f1(at(x))} ${Y0}${type === 4 ? `Q${f1(at(x) + (k % 2 ? 9 : -9))} ${f1((Y0 + up(h)) / 2)} ${f1(at(x))} ${f1(up(h))}` : `V${f1(up(h))}`}"/>`;
  }
  return o;
});
const REVERB = [0, 1, 2, 3, 4, 5].map((type) => ([d, t]) => {
  const n = 62, tau = [0.05, 0.1, 0.08, 0.13, 0.16, 9][type] + [0.16, 0.5, 0.34, 0.6, 0.7, 0][type] * d; let o = '';
  for (let i = 0; i < n; i++) {
    const x = i / n, r = Math.abs(sin(i * 12.9898 + type) * 43758.5453) % 1, build = type === 5 ? (x > 0.1 + 0.85 * d ? 0 : 0.8) : type === 1 || type === 3 || type === 4 ? 1 - Math.exp(-x / 0.05) : 1;
    const h = 0.94 * Math.exp(-x / tau) * build * (0.55 + 0.45 * r); if (h < 0.012) continue;
    o += `<path class="sh" style="opacity:${f1(0.35 + 0.65 * (type === 3 ? 0.6 : t))}" d="M${f1(at(x))} ${Y0}V${f1(up(h))}"/>`;
    if (type === 4 && i % 6 === 3) o += `<circle class="sd" cx="${f1(at(x))}" cy="${f1(up(Math.max(0.05, h * (0.7 - 0.5 * t * r))))}" r="${f1(2 + 5 * t)}"/>`;
    if (type === 3 && i % 6 === 3) o += `<circle class="sd" cx="${f1(at(x))}" cy="${f1(up(Math.min(0.96, h + 0.1 + 0.55 * t * r)))}" r="${f1(1.5 + 3 * t)}"/>`;
  }
  return o;
});
const DRAW = [FX, DRIVE, MOD, DELAY, REVERB];
const frac = (b, j, v) => { const [lo, hi] = fxRange(b, 2 + j); return (v - lo) / (hi - lo); };

/** Can the picture of this effect be dragged? Then left/right is the first value and up/down the second. */
export const fxPad = (b, x) => !fxList(x, b, 0) && !fxList(x, b, 1);
/** Picture of effect block b with the record x = { type, p }. big: with the handle for dragging. */
export function fxScope(b, x, { bpm = 100, big = false } = {}) {
  const p = x.p.map((v, j) => frac(b, j, v)), type = DRAW[b][x.type] ? x.type : 0;
  return DRAW[b][type](p, null, x.p, bpm) + (big && fxPad(b, x) ? handle(p[0], p[1]) : '');
}
/** A round dot, also where the picture is stretched: a line without length and with round ends */
const dot = (x, y, cls) => `<path class="${cls}" d="M${f1(x)} ${f1(y)}h.01"/>`, grip = (x, y) => dot(x, y, 'grip rim') + dot(x, y, 'grip');
const handle = (x, y) => `<path class="cross" d="M${f1(at(x))} 4V146M4 ${f1(up(y))}H396"/>` + grip(at(x), up(y));
/** Position 0..1 on the picture -> values of the first two settings */
export const padValue = (b, j, f) => { const [lo, hi] = fxRange(b, 2 + j); return Math.round(lo + (hi - lo) * Math.max(0, Math.min(1, f))); };
export const padPos = (px, py) => [(px * W - X0) / (X1 - X0), (Y0 - py * H) / (Y0 - Y1)];
/** Typical settings for the small pictures on the effect tiles */
export const tileOf = (b, type) => ({ type, p: [[[60, 40, 50], [70, 70, 50], [60, 60, 50], [55, 60, 50], [50, 50, 50], [70, 0, 50], [45, 70, 50], [40, 50, 50], [70, 80, 50], [70, 45, 50], [50, 50, 50], [70, 70, 50], [50, 0, 50], [60, 50, 50], [60, 60, 50], [70, 0, 50], [70, 50, 50], [30, 60, 50]][type], [[45, 60, 50], [70, 70, 50], [80, 60, 50], [70, 70, 50], [80, 60, 50]][type], [[20, 70, 50], [25, 80, 50], [15, 80, 50], [35, 85, 50], [30, 80, 50], [40, 90, 50], [50, 30, 50], [30, 60, 50], [25, 90, 50], [40, 40, 50], [50, 60, 50]][type], [250, 70, 50], [[25, 60, 50], [75, 70, 50], [55, 80, 50], [80, 70, 50], [80, 60, 50], [50, 60, 50]][type]][b] ?? FX_BLOCKS[b].def });

// ---------- EQ: the filters of firmware/src/chain.c ----------
export const EQ_BANDS = [{ id: 'a1', f: 120, label: 'Bass' }, { id: 'a2', f: 800, label: 'Mid' }, { id: 'a3', f: 3200, label: 'Treb' }, { id: 'a4', f: 6500, label: 'Presence' }];
const FS = 48000, F0 = 40, F1 = 16000, DB = 18;
const fx = (f) => Math.log(f / F0) / Math.log(F1 / F0);
function biquad(kind, f0, db, q) {
  const A = 10 ** (db / 40), w = (TAU * f0) / FS, c = Math.cos(w);
  if (kind === 'peak') { const a = sin(w) / (2 * q); return [1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A]; }
  const a = (sin(w) / 2) * Math.sqrt((A + 1 / A) * (1 / q - 1) + 2), s = 2 * Math.sqrt(A) * a, h = kind === 'high' ? -1 : 1;
  return [A * (A + 1 - h * (A - 1) * c + s), h * 2 * A * (A - 1 - h * (A + 1) * c), A * (A + 1 - h * (A - 1) * c - s), A + 1 + h * (A - 1) * c + s, h * -2 * (A - 1 + h * (A + 1) * c), A + 1 + h * (A - 1) * c - s];
}
const gainOf = ([b0, b1, b2, a0, a1, a2], f) => { const w = (TAU * f) / FS, m = (x, y, z) => (x + y * Math.cos(w) + z * Math.cos(2 * w)) ** 2 + (y * sin(w) + z * sin(2 * w)) ** 2; return 10 * Math.log10(m(b0, b1, b2) / m(a0, a1, a2)); };
/** dB at frequency f for the four knobs (0..100) */
export function eqGain(v, f) { return ['low', 'peak', 'high', 'high'].reduce((s, k, i) => s + gainOf(biquad(k, EQ_BANDS[i].f, (v[i] / 100 - 0.5) * 24, 0.7), f), 0); }
const eqY = (db) => MID - (61 * db) / DB;
export function eqScope(v, big = false) {
  let d = ''; for (let i = 0; i <= 90; i++) d += `${i ? 'L' : 'M'}${f1(at(i / 90))} ${f1(eqY(eqGain(v, F0 * (F1 / F0) ** (i / 90))))}`;
  let o = line(`M${X0} ${MID}H${X1}`, 'sg') + line(`${d}L${X1} ${MID}L${X0} ${MID}Z`, 'sf') + line(d);
  if (big) o = [100, 1000, 10000].map((f) => line(`M${f1(at(fx(f)))} 8V142`, 'sg') + `<text class="tx" x="${f1(at(fx(f)) + 4)}" y="146">${f < 1000 ? f : `${f / 1000}k`}</text>`).join('') + o
    + EQ_BANDS.map((b, i) => grip(at(fx(b.f)), eqY((v[i] / 100 - 0.5) * 24))).join('');
  return o;
}
/** Which band is nearest to the horizontal position 0..1, and the knob value of a height */
export const eqBand = (px) => { const x = (px * W - X0) / (X1 - X0); return EQ_BANDS.reduce((best, b, i) => Math.abs(fx(b.f) - x) < Math.abs(fx(EQ_BANDS[best].f) - x) ? i : best, 0); };
export const eqValue = (py) => Math.round(Math.max(0, Math.min(100, 50 + (((MID - py * H) * DB) / 61 / 24) * 100)));

// ---------- gate: the last seconds of the input level, with the threshold ----------
const G_LO = -80, gy = (db) => up((Math.max(G_LO, Math.min(0, db)) - G_LO) / -G_LO);
export const gateDb = (v) => -80 + 0.6 * v, gateValue = (py) => Math.round(Math.max(0, Math.min(100, ((((Y0 - py * H) / (Y0 - Y1)) * -G_LO + G_LO + 80) / 0.6))));
export function gateScope(levels, v) {
  const n = levels.length, y = f1(gy(gateDb(v))); let d = '';
  levels.forEach((l, i) => { d += `${i ? 'L' : 'M'}${f1(at(n > 1 ? i / (n - 1) : 0))} ${f1(gy(l))}`; });
  return [-60, -40, -20].map((l) => line(`M${X0} ${f1(gy(l))}H${X1}`, 'sg') + `<text class="tx" x="${X0 + 2}" y="${f1(gy(l) - 3)}">${l}</text>`).join('')
    + (n ? line(`${d}L${X1} ${Y0}L${X0} ${Y0}Z`, 'sf') + line(d) : '') + `<rect class="mute" x="${X0}" y="${y}" width="${X1 - X0}" height="${f1(Y0 - y)}"/>` + line(`M${X0} ${y}H${X1}`, 'thr') + grip(X1 - 12, +y);
}

// ---------- cab: the speakers named in the title ----------
export function cabFace(name = '') {
  const n = /flat|no.?cab|direct/i.test(name) ? 0 : +(name.match(/\b([1248])\s*x\s*\d+/i)?.[1] ?? 1);
  if (!n) return `<path class="sl" d="M120 75H280"/><path class="sg" d="M120 45H280M120 105H280"/>`;
  const at_ = { 1: [[200, 75, 58]], 2: [[130, 75, 52], [270, 75, 52]], 4: [[150, 41, 31], [250, 41, 31], [150, 109, 31], [250, 109, 31]], 8: [0, 1, 2, 3, 4, 5, 6, 7].map((i) => [80 + 80 * (i % 4), i < 4 ? 41 : 109, 30]) }[n];
  return at_.map(([x, y, r]) => `<circle class="sf" cx="${x}" cy="${y}" r="${r}"/><circle class="sl" cx="${x}" cy="${y}" r="${r}"/><circle class="sg" cx="${x}" cy="${y}" r="${f1(r * 0.7)}"/><circle class="sd" cx="${x}" cy="${y}" r="${f1(r * 0.3)}"/>`).join('');
}
/** keep: do not stretch (things that are round); otherwise the picture fills its place */
export const svg = (inner, keep = false) => `<svg viewBox="0 0 ${W} ${H}"${keep ? '' : ' preserveAspectRatio="none"'} aria-hidden="true">${inner}</svg>`;
