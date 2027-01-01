"""Train the amps in amps.py into .nam files (A2-Lite) for the pedal. MIT.
With --captures FOLDER it refits the real captures listed in real/captures.json instead (FOLDER holds the downloaded originals).
Usage: train_amps.py <output folder> [--steps N] [--threads N] [--captures FOLDER] [amp ...]"""
import argparse, json, os, time
import numpy as np, numba
import a2lite as A
from amps import AMPS, SR, guitar, render, training_signal

ap = argparse.ArgumentParser(); ap.add_argument('out'); ap.add_argument('amps', nargs='*'); ap.add_argument('--steps', type=int)
ap.add_argument('--threads', type=int, default=5); ap.add_argument('--captures'); ap.add_argument('--start', help='.nam file to start from'); ap.add_argument('--lr', type=float, default=4e-3)
a = ap.parse_args(); numba.set_num_threads(a.threads); os.makedirs(a.out, exist_ok=True)
esr = lambda y, r: float(np.mean((y[A.RF:] - r[A.RF:]) ** 2) / np.mean(r[A.RF:] ** 2))


def save(path, name, desc, w, loud, err, extra=None):
    lay = dict(input_size=1, condition_size=1, head=dict(out_channels=1, kernel_size=16, bias=True), channels=3, kernel_sizes=A.K.tolist(),
               dilations=A.D.tolist(), activation=[dict(type='LeakyReLU', negative_slope=0.01)] * 23, bottleneck=3,
               head1x1=dict(active=False, out_channels=1, groups=1), layer1x1=dict(active=True, groups=1), groups_input=1, groups_input_mixin=1,
               gating_mode=['none'] * 23, secondary_activation=[None] * 23, slimmable=None)
    for f in ('conv_pre', 'conv_post', 'input_mixin_pre', 'input_mixin_post', 'activation_pre', 'activation_post', 'layer1x1_post', 'head1x1_post'):
        lay[f + '_film'] = dict(active=False, shift=True, groups=1)
    meta = dict(name=name, modeled_by='OpenGE150 fork contributors', gear_make='original design', gear_type='amp', tone_type=desc, loudness=loud,
                training=dict(validation_esr=err), license='MIT'); meta.update(extra or {})
    json.dump(dict(version='0.7.0', metadata=meta, architecture='WaveNet', config=dict(layers=[lay], head=None, head_scale=float(w[-1])),
                   weights=[float(v) for v in w], sample_rate=48000.0), open(path, 'w'))


real = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'real', 'captures.json'))) if a.captures else None
todo = {c['key']: c for c in real['amps']} if real else AMPS
for key in a.amps or todo:
    c, extra, steps = todo[key], None, a.steps or 3000
    if real:
        from nam_player import Capture
        name, desc, bass, steps = c['name'], c['gear'], c.get('bass', False), a.steps or c['steps']; play = Capture(os.path.join(a.captures, c['file']))
        render_amp = lambda x: play(x) - play(np.zeros(9000, np.float32))[-1]                         # without the capture's DC offset
        extra = dict(modeled_by=c['by'] + ' (capture); refitted to A2-Lite for OpenGE150', gear_make=c['gear'], license=real['license'], source=real['source'] + ' : ' + c['file'])
    else: name, desc, bass = c[0], c[2], key == 'anchor'; render_amp = lambda x: render(key, x)
    t0 = time.time(); rng = np.random.default_rng(7)
    x = training_signal(1, 150, bass); y = render_amp(x); g = .6 / np.abs(y).max(); y = (y * g).astype(np.float32)
    xv = guitar(4242, 20, bass); yv = (render_amp(xv) * g).astype(np.float32)
    w = np.array(json.load(open(a.start))['weights'], np.float32) if a.start else A.init(rng)
    m = np.zeros(A.NW); v = np.zeros(A.NW); L = 8192; T = A.RF + L; best = (9e9, w); tr = np.ones(A.NW); tr[-1] = 0
    sc = 1 / np.std(y); hist = []
    for s in range(steps):
        i = rng.integers(0, len(x) - T, 10); X = np.stack([x[k:k + T] for k in i]); Y = np.stack([y[k:k + T] for k in i])
        lo, gr = A.loss_grad(w, X, Y, A.RF, np.float32(.85), A.K, A.D, A.OFF); gr = gr.astype(np.float64) * sc * sc * tr; hist.append(lo * sc * sc)
        nrm = np.linalg.norm(gr); gr *= min(1, 1 / (nrm + 1e-12))
        lr = a.lr * min(1, (s + 1) / 50) * (.02 + .98 * .5 * (1 + np.cos(np.pi * s / steps)))
        m = .9 * m + .1 * gr; v = .999 * v + .001 * gr * gr
        w = (w - lr * (m / (1 - .9 ** (s + 1))) / (np.sqrt(v / (1 - .999 ** (s + 1))) + 1e-8)).astype(np.float32)
        if (s + 1) % 250 == 0 or s + 1 == steps:
            e = esr(A.run(w, xv), yv); best = min(best, (e, w.copy()), key=lambda q: q[0])
            print(f'{key:8} step {s + 1:5} loss {np.mean(hist[-250:]):.4f}  validation error {100 * e:.2f} %  {time.time() - t0:.0f} s', flush=True)
    e, w = best; o = A.run(w, xv); loud = float(10 * np.log10(np.mean(o ** 2)))
    save(os.path.join(a.out, key + '.nam'), name, desc, w, loud, e, extra)
    print(f'{key:8} DONE validation error {100 * e:.2f} %, loudness {loud:.1f} dB, peak {np.abs(o).max():.2f}', flush=True)
