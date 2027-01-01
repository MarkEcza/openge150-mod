"""Six original amps as circuit-style simulations (own designs, not copies or captures of any product), plus a synthetic
guitar signal to train and test with. MIT."""
import numpy as np
from numba import njit
from scipy.signal import butter, lfilter, resample_poly

SR, OS = 48000, 8
FS = SR * OS


# ---- building blocks, all at the oversampled rate ----
def hp(x, f, n=1): return lfilter(*butter(n, f, 'high', fs=FS), x)
def lp(x, f, n=1): return lfilter(*butter(n, f, 'low', fs=FS), x)


def peak(x, f, db, q=0.8):
    A = 10 ** (db / 40); w = 2 * np.pi * f / FS; al = np.sin(w) / (2 * q); c = np.cos(w)
    return lfilter([1 + al * A, -2 * c, 1 - al * A], [1 + al / A, -2 * c, 1 - al / A], x)


def shelf(x, f, db, high):
    """First-order shelf."""
    g = 10 ** (db / 20)
    return x + (g - 1) * (hp(x, f) if high else lp(x, f))


def tube(x, gain, bias=0.0, asym=1.0):
    """Soft clipper; bias and asym add even harmonics. Small signals pass with `gain`."""
    v = gain * x + bias
    f = lambda u: np.where(u > 0, np.tanh(u), np.tanh(u * asym) / asym)
    s = 1 - np.tanh(bias) ** 2 if bias > 0 else 1 - np.tanh(bias * asym) ** 2
    return (f(v) - f(np.float64(bias))) / s


def crystal(x):                      # sparkling clean, compresses gently when played hard
    x = shelf(hp(x, 45), 1800, 4, True)
    x = lp(tube(x, 1.1, .15, 1.15), 14000)
    x = peak(shelf(x, 180, 2.5, False), 480, -5, .7)
    return lp(tube(peak(x, 3200, 2.5), .9), 12000)


def honey(x):                        # warm, breaks up with picking strength
    x = lp(tube(hp(x, 70), 3.2, .25, 1.4), 9000)
    x = peak(x, 650, 3, .6)
    return shelf(lp(tube(hp(x, 60), 1.7, .1, 1.2), 7500), 160, 1.5, False)


def royal(x):                        # classic rock crunch, forward mids
    x = lp(tube(shelf(hp(x, 130), 1500, 5, True), 5.5, .2, 1.3), 10000)
    x = peak(tube(hp(x, 110), 2.8, -.15, 1.3), 750, 3.5, .7)
    x = shelf(x, 140, -1.5, False)
    return peak(lp(tube(x, 1.3), 8500), 2600, 2.5)


def violet(x):                       # singing lead, long sustain, rounded top
    x = lp(tube(peak(hp(x, 170), 900, 4, .6), 9, .25, 1.3), 8000)
    x = lp(tube(hp(x, 120), 4.5, -.2, 1.3), 7000)
    x = tube(hp(x, 80), 1.8, .1, 1.2)
    return shelf(lp(peak(x, 1100, 2.5, .7), 6200), 130, 2, False)


def iron(x):                         # tight modern high gain
    x = lp(tube(shelf(hp(x, 260), 1200, 6, True), 14, .15, 1.2), 9500)
    x = lp(tube(hp(x, 180), 6, -.2, 1.25), 8500)
    x = tube(hp(x, 60), 2.5, .1, 1.1)
    x = peak(shelf(x, 110, 5, False), 520, -5.5, .6)
    return lp(peak(x, 2900, 3.5, .8), 7500)


def anchor(x):                       # bass: full low end, light grit on top
    clean = tube(hp(x, 25), 1.2, .1, 1.1)
    grit = lp(tube(hp(x, 350), 6, .2, 1.3), 4500)
    return tube(peak(shelf(clean + .22 * grit, 90, 3, False), 420, -3, .7), .9)


AMPS = {  # file name: (display name, function, description)
    'crystal': ('Crystal Clean', crystal, 'Sparkling clean'),
    'honey': ('Honey Breakup', honey, 'Warm edge of breakup'),
    'royal': ('Royal Crunch', royal, 'Classic rock crunch'),
    'violet': ('Violet Lead', violet, 'Singing lead'),
    'iron': ('Iron Rhythm', iron, 'Tight modern high gain'),
    'anchor': ('Anchor Bass', anchor, 'Bass with light grit'),
}


def render(name, x):
    """Run an amp at 48 kHz (8x oversampled inside). Output peak for a full test signal is set by training."""
    y = AMPS[name][1](resample_poly(np.asarray(x, np.float64), OS, 1))
    return resample_poly(hp(y, 20), 1, OS)[:len(x)]


# ---- synthetic guitar ----
@njit(cache=True)
def _string(noise, period, damp, decay, n, bend):
    """Plucked string (Karplus-Strong) with a fractional delay; bend = semitones reached over the note."""
    N = len(noise); buf = np.zeros(4096); out = np.zeros(n); lpv = 0.0
    for i in range(N):
        buf[i] = noise[i]
    w = N
    for i in range(n):
        p = period * 2.0 ** (-bend * min(1.0, i / 12000.0) / 12.0)
        r = w - p; k = int(np.floor(r)); f = r - k
        s = buf[k & 4095] * (1 - f) + buf[(k + 1) & 4095] * f
        lpv += (1 - damp) * (s - lpv)
        out[i] = s
        buf[w & 4095] = lpv * decay
        w += 1
    return out


def pluck(rng, freq, dur, vel=1.0, mute=False, bend=0.0):
    P = SR / freq; N = int(P) + 2
    e = rng.uniform(-1, 1, N); a = .25 + .6 * vel                       # harder picking is brighter
    e = lfilter([a], [1, a - 1], e); e -= e.mean()
    pos = max(1, int(P * rng.uniform(.1, .3))); e = e - np.roll(e, pos) * .8
    s = _string(e / (np.abs(e).max() + 1e-9), P - (.6 if mute else .2), .55 if mute else rng.uniform(.12, .3),
                .965 if mute else rng.uniform(.994, .9985), int(dur * SR), bend)
    s[-400:] *= np.linspace(1, 0, 400)
    return s * vel


def note(m): return 440 * 2 ** ((m - 69) / 12)


CHORDS = [[40, 47, 52, 55, 59, 64], [45, 52, 57, 60, 64], [43, 47, 50, 55, 59, 67], [48, 52, 55, 60, 64], [50, 57, 62, 66],
          [40, 47, 52], [45, 52, 57], [43, 50, 55], [38, 45, 50], [41, 48, 53]]


def guitar(seed, seconds, bass=False):
    """Chords, power chords, muted riffs, single notes and bends at changing strength, peak around -26..-1 dBFS."""
    rng = np.random.default_rng(seed); n = int(seconds * SR); y = np.zeros(n + 4 * SR); t = 0
    while t < n:
        kind = rng.integers(0, 4); level = 10 ** (rng.uniform(-26, -1) / 20); seg = np.zeros(4 * SR); pos = 0
        for _ in range(rng.integers(3, 9)):
            d = rng.choice([.14, .28, .55, 1.1]); v = rng.uniform(.4, 1)
            if kind == 0 and not bass: notes, mute = CHORDS[rng.integers(0, 5)], False
            elif kind == 1 and not bass: notes, mute = CHORDS[rng.integers(5, 10)], rng.random() < .6
            else: notes, mute = [int(rng.integers(28, 55) if bass else rng.integers(45, 84))], rng.random() < .15
            for i, m in enumerate(notes):
                s = pluck(rng, note(m), min(d * 1.4, 1.4), v, mute, rng.choice([0, 0, 0, 1, 2]) if kind == 3 else 0)
                a = pos + int(i * rng.uniform(.002, .012) * SR); e = min(len(seg), a + len(s))
                if a < e: seg[a:e] += s[:e - a]
            pos += int(d * SR)
            if pos > 3 * SR: break
        seg *= level / (np.abs(seg).max() + 1e-9); m = min(len(seg), len(y) - t); y[t:t + m] += seg[:m]; t += min(pos, 3 * SR)
    return np.clip(y[:n], -1, 1).astype(np.float32)


def training_signal(seed, seconds, bass=False):
    rng = np.random.default_rng(seed + 999); g = guitar(seed, seconds * .82, bass); n = int(SR * seconds * .06); t = np.arange(n) / SR
    f0, f1 = 30, 9000; T = n / SR; sweep = np.sin(2 * np.pi * f0 * T / np.log(f1 / f0) * (np.exp(t / T * np.log(f1 / f0)) - 1))
    env = np.repeat(10 ** (rng.uniform(-40, -4, n // 2400 + 1) / 20), 2400)[:n]
    noise = lfilter(*butter(1, 5000, fs=SR), rng.normal(0, .5, n)) * env
    return np.clip(np.concatenate([g, sweep * .5, noise, sweep * .05]), -1, 1).astype(np.float32)
