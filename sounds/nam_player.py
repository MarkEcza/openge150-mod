"""Plays standard NAM WaveNet captures (A1 format, .nam 0.5.x) with numpy + numba, to refit them to the pedal's A2-Lite size. MIT."""
import json
import numpy as np
from numba import njit, prange


@njit(fastmath=True, cache=True)
def _array(x, cond, head, w, p, ch, hs, ker, dil, bias):
    """One layer array. x: (in, T), head: (ch, T) or empty, -> layer output, head output, weights used"""
    T = cond.shape[0]; nin = x.shape[0]; y = np.zeros((ch, T), np.float32); h = np.zeros((ch, T), np.float32)
    if head.shape[0] == ch: h += head
    for o in range(ch):
        for i in range(nin):
            a = w[p]; p += 1
            for t in range(T): y[o, t] += a * x[i, t]
    for d in dil:
        z = np.zeros((ch, T), np.float32)
        for o in range(ch):
            for i in range(ch):
                for k in range(ker):
                    a = w[p]; p += 1; lag = (ker - 1 - k) * d; s = y[i]; q = z[o]
                    for t in range(T - lag): q[t + lag] += a * s[t]
        for o in range(ch):
            b = w[p]; p += 1
            for t in range(T): z[o, t] += b
        for o in range(ch):
            a = w[p]; p += 1
            for t in range(T): z[o, t] += a * cond[t]
        for o in range(ch):
            q = z[o]
            for t in range(T): q[t] = np.tanh(q[t])
            for t in range(T): h[o, t] += q[t]
        for o in range(ch):
            for i in range(ch):
                a = w[p]; p += 1; s = z[i]; q = y[o]
                for t in range(T): q[t] += a * s[t]
        for o in range(ch):
            b = w[p]; p += 1
            for t in range(T): y[o, t] += b
    out = np.zeros((hs, T), np.float32)
    for o in range(hs):
        for i in range(ch):
            a = w[p]; p += 1
            for t in range(T): out[o, t] += a * h[i, t]
    if bias:
        for o in range(hs):
            b = w[p]; p += 1
            for t in range(T): out[o, t] += b
    return y, out, p


@njit(parallel=True, fastmath=True, cache=True)
def _run(x, w, c1, h1, c2, h2, ker, dil, b1, b2, scale, chunk, lead):
    n = len(x); y = np.zeros(n, np.float32); used = np.zeros((n + chunk - 1) // chunk, np.int64)
    for c in prange(len(used)):
        a = c * chunk; e = min(n, a + chunk); seg = np.zeros(e - a + lead, np.float32); s = max(0, a - lead); seg[lead - (a - s):] = x[s:e]
        l1, o1, p = _array(seg.copy().reshape(1, -1), seg, np.zeros((0, 1), np.float32), w, 0, c1, h1, ker, dil, b1)
        _, o2, p = _array(l1, seg, o1, w, p, c2, h2, ker, dil, b2)
        used[c] = p; y[a:e] = o2[0, lead:] * scale
    return y, used


class Capture:
    def __init__(self, path):
        m = json.load(open(path)); L = m['config']['layers']; a, b = L
        ok = m['architecture'] == 'WaveNet' and len(L) == 2 and all(l['activation'] == 'Tanh' and not l['gated'] and l['kernel_size'] == 3 for l in L) \
            and a['dilations'] == b['dilations'] and a['head_size'] == b['channels'] and b['head_size'] == 1 and round(m.get('sample_rate') or 48000) == 48000
        if not ok: raise ValueError('capture format not supported: ' + path)
        self.w = np.array(m['weights'], np.float32); self.a, self.b = a, b; self.dil = np.array(a['dilations'], np.int64)

    def __call__(self, x):
        y, used = _run(np.ascontiguousarray(x, np.float32), self.w, self.a['channels'], self.a['head_size'], self.b['channels'], 1, 3, self.dil,
                       self.a['head_bias'], self.b['head_bias'], np.float32(self.w[-1]), 24000, 4 * int(self.dil.sum()) + 8)
        if (used != len(self.w) - 1).any(): raise ValueError('weights do not match the layout')
        return y
