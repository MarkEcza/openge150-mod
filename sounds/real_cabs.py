"""Prepares measured cabinet IRs from Soundwoofer's Early Access Pack for the pedal (48 kHz, 560 taps). MIT (script only).
Mono mix, resampled, made minimum phase so that the short filter keeps the tone. Usage: real_cabs.py <pack.zip> <output folder>"""
import io, os, sys, wave, zipfile
import numpy as np
from scipy.signal import resample_poly
N, NFFT = 560, 1 << 16
CABS = [  # file, name, original recording
    ('01-combo-1x12', 'Combo 1x12', 'Bugera V55 Infinium SM57 A 6 2 0.wav'),
    ('02-open-2x12', 'Open 2x12', 'Crate GFX 212 SM57 B 4 -1 1.wav'),
    ('03-1960vb-4x12', '1960VB 4x12', 'Marshall 1960VB SM57 A -2 0 0 45.wav'),
    ('04-jcm800-4x12', 'JCM800 4x12', 'Rocksta Reactions Marshall JCM800 Lead Series SM57 C -5 0 1.wav'),
    ('05-mesa-4x12', 'Mesa 4x12', 'Rocksta Reactions Mesa Traditional SM57 C 5 -1 3 45.wav'),
    ('06-ex412-4x12', 'EX412 4x12', 'Peavey EX412 (Slant) SM7B D 5 5 0.wav'),
    ('07-bass-abm', 'Bass ABM', 'Ashdown ABM BP150 D6 C 15 15 -35.wav'),
    ('08-twin-2x12', 'Twin 2x12', 'Rocksta Reactions Fender Twin Reverb SM57 A 2 3 3 45.wav'),
    ('09-mf280b-4x12', 'MF280B 4x12', 'Rocksta Reactions Marshall MF280B SM57 A 0 -2 0 45.wav'),
    ('10-custom-4x12', 'Custom 4x12', 'Custom 412 SM57 B 8 0 0.wav'),
    ('11-bass-trace', 'Bass Trace', 'Trace Elliot 1248H D6 D 17 5 -36.wav'),
]


def read(b):
    w = wave.open(io.BytesIO(b)); a = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, 3).astype(np.int32)
    assert w.getsampwidth() == 3 and w.getframerate() == 44100
    v = a[:, 0] | a[:, 1] << 8 | a[:, 2] << 16
    return resample_poly((np.where(v & 0x800000, v - (1 << 24), v) / 2 ** 23).reshape(-1, w.getnchannels()).mean(1), 160, 147)


def prepare(h):
    m = np.abs(np.fft.rfft(h, NFFT)); c = np.fft.irfft(np.log(np.maximum(m, m.max() * 1e-5)), NFFT)
    q = np.zeros(NFFT); q[0] = c[0]; q[1:NFFT // 2] = 2 * c[1:NFFT // 2]; q[NFFT // 2] = c[NFFT // 2]
    y = np.fft.irfft(np.exp(np.fft.rfft(q)), NFFT)[:N]; y[-128:] *= .5 * (1 + np.cos(np.pi * np.arange(128) / 128))
    return y / np.abs(y).max() * .9


def bands(h):
    f = np.fft.rfftfreq(NFFT, 1 / 48000); P = np.abs(np.fft.rfft(h, NFFT)) ** 2; c = 90 * 2 ** (np.arange(0, 20) / 3)
    v = np.array([10 * np.log10(P[(f > q * .89) & (f < q * 1.12)].mean()) for q in c]); return c, v - v[6:14].mean()


if __name__ == '__main__':
    z = zipfile.ZipFile(sys.argv[1]); os.makedirs(sys.argv[2], exist_ok=True)
    flat = np.zeros(N); flat[0] = .9; done = []
    for key, name, src in CABS:
        n = [i for i in z.namelist() if i.endswith(src)]; n = [min(n, key=len)]; full = read(z.read(n[0])); h = prepare(full); c, a = bands(full); d = bands(h)[1] - a
        print(f'{name:14} tone error after shortening: average {np.abs(d).mean():.1f} dB, largest {np.abs(d).max():.1f} dB at {c[np.abs(d).argmax()]:.0f} Hz'); done.append((key, h))
    for key, h in done + [('12-flat-no-cab', flat)]:
        with wave.open(os.path.join(sys.argv[2], key + '.wav'), 'wb') as w:
            w.setnchannels(1); w.setsampwidth(3); w.setframerate(48000); w.writeframes(b''.join(int(v & 0xFFFFFF).to_bytes(3, 'little') for v in np.round(h * (2 ** 23 - 1)).astype(np.int64)))
