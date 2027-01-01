"""Plays the trained amps through presets on the PC: checks that presets are equally loud and writes demo WAVs. MIT.
Gain, tone controls, cab and levels as in firmware/src/chain.c. Gate and effect blocks are NOT included here.
Usage: demos.py <folder with amps/, cabs/ and presets-all.json> <output folder> [--set-loudness] [--wav]"""
import glob, json, os, sys, wave
import numpy as np
from scipy.signal import lfilter
import a2lite as A
from amps import SR, note, pluck

db = lambda x: 10 ** (x / 20)
KIND = {'Crystal Clean': 'clean', 'Honey Breakup': 'clean', 'Violet Lead': 'lead', 'Anchor Bass': 'bass', 'Twin Clean': 'clean', 'Magna Warm': 'clean', 'AC15 Chime': 'clean', 'Splawn Lead': 'lead', 'dUg Bass': 'bass'}  # others: rock
TARGET, PEAK = -23.0, .85                                                     # weighted loudness of every preset in dB, highest peak


def shelf(x, high, f0, g, S=.7):
    a = db(g / 2); w = 2 * np.pi * f0 / SR; c, s = np.cos(w), np.sin(w); al = s / 2 * np.sqrt((a + 1 / a) * (1 / S - 1) + 2); q = 2 * np.sqrt(a) * al; k = -1 if high else 1
    return lfilter([a * ((a + 1) - k * (a - 1) * c + q), 2 * k * a * ((a - 1) - k * (a + 1) * c), a * ((a + 1) - k * (a - 1) * c - q)],
                   [(a + 1) + k * (a - 1) * c + q, -2 * k * ((a - 1) + k * (a + 1) * c), (a + 1) + k * (a - 1) * c - q], x)


def peak(x, f0, g, q=.7):
    a = db(g / 2); w = 2 * np.pi * f0 / SR; al = np.sin(w) / (2 * q); c = np.cos(w)
    return lfilter([1 + al * a, -2 * c, 1 - al * a], [1 + al / a, -2 * c, 1 - al / a], x)


def riff(kind):
    rng = np.random.default_rng(5); y = np.zeros(int(9 * SR)); t = 0
    def hit(notes, d, v=1, mute=False, strum=.008, bend=0):
        nonlocal t
        for i, m in enumerate(notes):
            s = pluck(rng, note(m), min(d * 1.3, 2.2), v, mute, bend); a = int((t + i * strum) * SR); e = min(len(y), a + len(s))
            if e > a: y[a:e] += s[:e - a]
        t += d
    if kind == 'clean':
        for c in ([40, 47, 52, 55, 59, 64], [48, 52, 55, 60, 64], [43, 47, 50, 55, 59, 67], [50, 57, 62, 66]):
            hit(c, .9, .8, strum=.014)
            for m in c[1:5]: hit([m + (12 if m < 50 else 0)], .28, .6)
    elif kind == 'rock':
        for c in ([45, 52, 57], [43, 50, 55], [38, 45, 50], [45, 52, 57]):
            hit(c, .56)
            for _ in range(4): hit(c[:2], .14, .8, True)
            hit(c, .56); hit([c[0] + 3, c[0] + 10], .4)
    elif kind == 'lead':
        for m, d, b in ((69, .5, 0), (72, .25, 0), (74, 1., 2), (72, .25, 0), (69, .5, 0), (67, .25, 0), (69, 1.2, 0), (76, .5, 0), (79, .25, 0), (81, 1.6, 1), (79, .25, 0), (76, 1.6, 0)): hit([m], d, .9, bend=b)
    else:
        for m, d in ((28, .56), (28, .28), (31, .28), (33, .56), (35, .28), (33, .28), (31, .56), (28, .56), (40, .28), (38, .28), (35, .56)) * 2: hit([m], d, .9)
    return (y / np.abs(y).max() * .5)[:int(8.6 * SR)]


def read_cab(f):
    with wave.open(f) as w: a = np.frombuffer(w.readframes(w.getnframes()), np.uint8); n = w.getsampwidth(); assert w.getframerate() == SR and w.getnchannels() == 1
    a = a.reshape(-1, n).astype(np.int64); v = sum(a[:, i] << 8 * i for i in range(n)); h = np.where(v >> (8 * n - 1), v - (1 << 8 * n), v)[:560].astype(float)
    return h / np.sqrt((h ** 2).sum())


def set_loudness(folder):
    """Measure every amp with the same playing (peak 0.5) and store it as the .nam loudness, which the editor uses to level amps."""
    g = np.concatenate([riff(k) for k in ('clean', 'rock', 'lead')])
    for f in sorted(glob.glob(os.path.join(folder, 'amps', '*.nam'))):
        m = json.load(open(f)); x = riff('bass') if m['metadata']['name'] == 'dUg Bass' else g; y = A.run(np.array(m['weights']), x); m['metadata']['loudness'] = round(float(10 * np.log10((y ** 2).mean())), 2)
        json.dump(m, open(f, 'w')); print(os.path.basename(f), 'loudness', m['metadata']['loudness'], 'peak', round(float(np.abs(y).max()), 2))


def main():
    if '--set-loudness' in sys.argv: set_loudness(sys.argv[1])
    src, out = sys.argv[1], sys.argv[2]; os.makedirs(out, exist_ok=True)
    nam = [json.load(open(f)) for f in sorted(glob.glob(os.path.join(src, 'amps', '*.nam')))]; cabs = [read_cab(f) for f in sorted(glob.glob(os.path.join(src, 'cabs', '*.wav')))]
    AMP = [p for p in json.load(open(os.path.join(src, 'presets-all.json')))['presets'] if p['ampOn'] and p['model'] < len(nam)]
    R = {k: riff(k) for k in ('clean', 'rock', 'lead', 'bass')}; rows = []
    for n, p in enumerate(AMP):
        m = nam[p['model']]; a = p['amp']; k = KIND.get(m['metadata']['name'], 'rock')
        y = A.run(np.array(m['weights']), R[k] * db((a[0] - 50) * .4)).astype(float) * db(np.clip(-20 - m['metadata']['loudness'], -24, 24))
        y = shelf(peak(shelf(y, 0, 120, (a[1] - 50) * .24), 800, (a[2] - 50) * .24), 1, 3200, (a[3] - 50) * .24); y = shelf(y, 1, 6500, (a[4] - 50) * .24)
        y = np.convolve(y, cabs[p['ir']])[:len(y)] * db(-36 + a[5] * .36)
        w = shelf(lfilter([1, -1], [1, -.985], y), 1, 1500, 4)                              # rough loudness weighting
        f = w[:len(w) // 2400 * 2400].reshape(-1, 2400); e = (f ** 2).mean(1); L = 10 * np.log10(e[e > e.max() * .01].mean()); rows.append((p['name'], k, L, np.abs(y).max(), a[5]))
        if '--wav' in sys.argv:
            z = y * 1.7                                                             # same gain for all, so the levels compare as on the pedal
            with wave.open(os.path.join(out, f'{n + 1:02d} {p["name"]}.wav'), 'wb') as f: f.setnchannels(1); f.setsampwidth(2); f.setframerate(SR); f.writeframes((z * 32767).astype('<i2').tobytes())
    bad = False                                                              # same loudness, but peaks stay below full scale
    for name, k, L, pk, ms in rows:
        d = min(TARGET - L, 20 * np.log10(PEAK / pk)); want = int(np.clip(np.floor(ms + d / .36 + .5), 0, 100)); off = abs(want - ms) > 1; bad |= off
        print(f'{name:17}{k:6} loudness {L:6.1f} dB  peak {pk:.2f}  master {ms}' + (f'  -> should be {want}' if off else '  ok'))
    sys.exit(1 if bad else 0)


if __name__ == '__main__': main()
