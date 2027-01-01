"""Original synthetic cabinet IRs (48 kHz, 560 taps, 24-bit mono WAV): drawn frequency curves, no measured or third-party data. MIT.
Usage: cabs.py <output folder>"""
import os, sys, wave
import numpy as np

FS, N, NFFT = 48000, 560, 1 << 15
# name: (low cut Hz, high cut Hz, high-cut order, [(Hz, dB, width; higher = narrower)], cone ripple dB, seed)
CABS = {
    '1-open-1x12': ('Open 1x12', 85, 6200, 6, [(130, 3, 2.5), (420, -3, 1.8), (2600, 4, 2.2), (4200, 2, 4)], 1.6, 1),
    '2-chime-2x12': ('Chime 2x12', 75, 6800, 5, [(115, 3.5, 2.5), (600, -2, 2), (2300, 3.5, 2), (4700, 4, 4)], 1.8, 2),
    '3-vintage-4x12': ('Vintage 4x12', 80, 5200, 8, [(110, 5, 2.8), (480, -3.5, 2), (1700, 1.5, 3), (2900, 4.5, 2.6)], 1.5, 3),
    '4-modern-4x12': ('Modern 4x12', 70, 5600, 9, [(95, 5.5, 2.6), (400, -4.5, 1.7), (2100, 2.5, 3), (3600, 4.5, 3)], 1.5, 4),
    '5-bass-4x10': ('Bass 4x10', 42, 4200, 5, [(70, 4, 2), (350, -3, 1.6), (1900, 3, 2.2)], 1.0, 5),
}


def design(lo, hi, order, bumps, ripple, seed):
    f = np.maximum(np.fft.rfftfreq(NFFT, 1 / FS), 1e-3); o = np.log2(f)
    db = -10 * np.log10(1 + (lo / f) ** 4) - 10 * np.log10(1 + (f / hi) ** (2 * order))
    for f0, g, w in bumps:
        db += g * np.exp(-.5 * ((o - np.log2(f0)) * w) ** 2)
    r = np.random.default_rng(seed)                                   # small uneven resonances of a real cone, 700 Hz and up
    for f0 in np.exp(r.uniform(np.log(700), np.log(6500), 14)):
        db += r.normal(0, ripple) * np.exp(-.5 * ((o - np.log2(f0)) * r.uniform(7, 14)) ** 2)
    c = np.fft.irfft(np.maximum(db, -90) * np.log(10) / 20, NFFT)     # minimum phase through the cepstrum
    m = np.zeros(NFFT); m[0] = c[0]; m[1:NFFT // 2] = 2 * c[1:NFFT // 2]; m[NFFT // 2] = c[NFFT // 2]
    h = np.fft.irfft(np.exp(np.fft.rfft(m)), NFFT)[:N]
    h[-96:] *= .5 * (1 + np.cos(np.pi * np.arange(96) / 96))
    return h / np.abs(h).max() * .9


def all_cabs():
    d = {k: (v[0], design(*v[1:])) for k, v in CABS.items()}
    flat = np.zeros(N); flat[0] = .9
    d['6-flat-no-cab'] = ('Flat (no cab)', flat)                      # passes the sound through unchanged
    return d


if __name__ == '__main__':
    os.makedirs(sys.argv[1], exist_ok=True)
    for k, (name, h) in all_cabs().items():
        with wave.open(os.path.join(sys.argv[1], k + '.wav'), 'wb') as w:
            w.setnchannels(1); w.setsampwidth(3); w.setframerate(FS)
            w.writeframes(b''.join(int(v & 0xFFFFFF).to_bytes(3, 'little') for v in np.round(h * (2 ** 23 - 1)).astype(np.int64)))
        print(k, name)
