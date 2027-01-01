// Drum machine: names, tap tempo and the audible browser preview of the demo mode. The pedal makes its own sounds, see docs/DRUMS.md.
import { DRUM } from './midi.js';

export const PATTERNS = ['Metronome', 'Rock', 'Hard Rock', 'Blues Shuffle', 'Metal', 'Funk', 'Ballad', 'Punk'];
export const clampBpm = (v) => Math.max(DRUM.BPM_MIN, Math.min(DRUM.BPM_MAX, Math.round(v)));

/** Tempo from taps: average of the last intervals. A pause of more than two seconds starts again (40 BPM = 1.5 s). */
export class TapTempo {
  constructor() { this.taps = []; }
  /** now in ms; returns the average interval in ms, or null after the first tap */
  interval(now) {
    if (this.taps.length && now - this.taps[this.taps.length - 1] > 2000) this.taps = [];
    this.taps.push(now); this.taps = this.taps.slice(-6);
    const n = this.taps.length - 1;
    return n > 0 && this.taps[n] > this.taps[0] ? (this.taps[n] - this.taps[0]) / n : null;
  }
  tap(now) { const ms = this.interval(now); return ms ? clampBpm(60000 / ms) : null; }
}

// The first bar of each pattern as the pedal plays it (firmware/src/drums.c): 16 steps, or 12 for the shuffle. X accent, x normal, o soft, - ghost.
// k kick, s snare, h closed hat, o open hat, c click.
const G = {
  0: { c: 'X...x...x...x...' },
  1: { k: 'X.......X.x.....', s: '....X.......X...', h: 'x.o.x.o.x.o.x.o.' },
  2: { k: 'X.....x.X.x.....', s: '....X.......X...', o: 'x...x...x...x...' },
  3: { k: 'X.....X....o', s: '...X.....X..', h: 'x.ox.ox.ox.o' },
  4: { k: 'X.xxX.xxX.xxX.xx', s: '....X.......X...', h: '..o...o...o...o.', o: 'x...x...x...x...' },
  5: { k: 'X..x......x..x..', s: '....X..-.-..X..-', h: 'x-o-x-o-x-o-x-..', o: '..............o.' },
  6: { k: 'X.........o.....', s: '........x.......', h: 'o.-.o.-.o.-.o.-.' },
  7: { k: 'X.....x.X.....x.', s: '....X.......X...', h: 'x.x.x.x.x.x.x.x.' },
};
/** Rows of the pattern picture, from top to bottom: strings of steps, '.' = silent */
export const patternRows = (pattern) => { const g = G[pattern]; return g ? ['o', 'h', 'c', 's', 'k'].filter((v) => g[v]).map((v) => g[v]) : []; };
export const previewSteps = (pattern) => Object.values(G[pattern] ?? G[0])[0].length;

/** WebAudio preview. get() returns the current { pattern, bpm, level }; changes apply from the next step. */
export class DrumPreview {
  constructor(get) { this.get = get; this.ctx = null; this.timer = null; }
  get running() { return this.timer !== null; }
  async start() {
    if (this.running) return;
    if (!this.ctx) {
      this.ctx = new AudioContext(); this.out = this.ctx.createGain(); this.out.connect(this.ctx.destination);
      const n = this.ctx.sampleRate; this.noise = this.ctx.createBuffer(1, n, n);
      const d = this.noise.getChannelData(0); for (let i = 0; i < n; i++) d[i] = Math.random() * 2 - 1;
    }
    this.step = 0; this.timer = setInterval(() => this._fill(), 25);
    await this.ctx.resume(); this.next = this.ctx.currentTime + 0.06;
  }
  stop() { clearInterval(this.timer); this.timer = null; this.next = undefined; this.out?.gain.setTargetAtTime(0, this.ctx.currentTime, 0.01); }
  _fill() {
    if (this.next === undefined) return;
    if (this.next < this.ctx.currentTime) this.next = this.ctx.currentTime + 0.03;        // the tab was in the background
    while (this.next < this.ctx.currentTime + 0.12) {
      const { pattern, bpm, level } = this.get(), g = G[pattern] ?? G[0], n = previewSteps(pattern), i = this.step % n;
      this.out.gain.setTargetAtTime((level / 100) ** 2, this.ctx.currentTime, 0.01);
      for (const v in g) if (g[v][i] !== '.') this._hit(v, this.next, g[v][i] === 'X', { X: 1, x: 0.8, o: 0.5, '-': 0.3 }[g[v][i]]);
      this.next += 240 / bpm / n; this.step = i + 1;
    }
  }
  _env(t, peak, len) { const g = this.ctx.createGain(); g.gain.setValueAtTime(peak, t); g.gain.exponentialRampToValueAtTime(0.001, t + len); g.connect(this.out); return g; }
  _tone(t, type, f0, f1, sweep, peak, len) {
    const o = this.ctx.createOscillator(); o.type = type; o.frequency.setValueAtTime(f0, t); o.frequency.exponentialRampToValueAtTime(f1, t + sweep);
    o.connect(this._env(t, peak, len)); o.start(t); o.stop(t + len);
  }
  _noise(t, hp, peak, len) {
    const s = this.ctx.createBufferSource(), f = this.ctx.createBiquadFilter(); s.buffer = this.noise; f.type = 'highpass'; f.frequency.value = hp;
    s.connect(f); f.connect(this._env(t, peak, len)); s.start(t, Math.random() * 0.5, len);
  }
  _hit(v, t, accent, k = 1) {
    if (v === 'c') this._tone(t, 'square', accent ? 1600 : 1100, accent ? 1600 : 1100, 0.01, 0.25 * k, 0.04);
    if (v === 'k') this._tone(t, 'sine', 150, 48, 0.09, 0.9 * k, 0.24);
    if (v === 's') { this._tone(t, 'triangle', 210, 160, 0.05, 0.4 * k, 0.12); this._noise(t, 1400, 0.45 * k, 0.17); }
    if (v === 'h') this._noise(t, 7500, 0.18 * k, 0.045);
    if (v === 'o') this._noise(t, 6500, 0.2 * k, 0.22);
  }
}
