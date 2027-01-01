"""NAM A2-Lite network (1871 weights) with training, using only numpy and numba. MIT, like the rest of the project.

Weight order and maths follow firmware/src/nam_a2lite.c. `python sounds/a2lite.py` checks the forward pass against the
reference data in nam/ref/data and the gradients against finite differences.
"""
import json, os
import numpy as np
from numba import njit, prange

K = np.array([6] * 14 + [15, 15] + [6] * 7)
D = np.array([1, 3, 7, 17, 41, 101, 239] * 2 + [1, 13] + [1, 3, 7, 17, 41, 101, 239])
NL, C, HK, NW = 23, 3, 16, 1871
RF = int(((K - 1) * D).sum()) + HK - 1          # samples of history needed
LEAK = 0.01


def offsets():
    o, p = np.zeros(NL + 1, np.int64), 3
    for i in range(NL):
        o[i] = p
        p += 9 * K[i] + 3 + 3 + 9 + 3
    o[NL] = p
    assert p + 3 * HK + 2 == NW
    return o


OFF = offsets()


@njit(fastmath=True, cache=True)
def _forward(w, x, xs, zs, hs, y, K, D, OFF):
    """x: input (T). xs: (NL+1, 3, T) layer inputs, zs: (NL, 3, T) before the activation, hs: (3, T), y: output (T)."""
    T = x.shape[0]
    for c in range(3):
        a = w[c]
        for t in range(T):
            xs[0, c, t] = a * x[t]
            hs[c, t] = 0
    for l in range(NL):
        o = OFF[l]; k_ = K[l]; d = D[l]
        ob = o + 9 * k_; om = ob + 3; ol = om + 3; olb = ol + 9
        for i in range(3):
            z = zs[l, i]
            b = w[ob + i]; m = w[om + i]
            for t in range(T):
                z[t] = b + m * x[t]
            for j in range(3):
                src = xs[l, j]
                for k in range(k_):
                    a = w[o + (i * 3 + j) * k_ + k]; lag = (k_ - 1 - k) * d
                    for t in range(T - lag):
                        z[t + lag] += a * src[t]
        for c in range(3):
            dst = xs[l + 1, c]; src = xs[l, c]; b = w[olb + c]
            for t in range(T):
                dst[t] = src[t] + b
        for i in range(3):
            z = zs[l, i]; h = hs[i]
            w0 = w[ol + i]; w1 = w[ol + 3 + i]; w2 = w[ol + 6 + i]
            d0 = xs[l + 1, 0]; d1 = xs[l + 1, 1]; d2 = xs[l + 1, 2]
            for t in range(T):
                a = z[t] if z[t] > 0 else np.float32(LEAK) * z[t]
                h[t] += a
                d0[t] += w0 * a; d1[t] += w1 * a; d2[t] += w2 * a
    o = OFF[NL]; sc = w[NW - 1]; b = w[NW - 2] * sc
    for t in range(T):
        y[t] = b
    for j in range(3):
        for k in range(HK):
            a = w[o + j * HK + k] * sc; lag = HK - 1 - k
            h = hs[j]
            for t in range(T - lag):
                y[t + lag] += a * h[t]


@njit(fastmath=True, cache=True)
def _backward(w, x, xs, zs, hs, gy, gh, gx, gz, g, K, D, OFF):
    """gy: dLoss/dy. Adds the weight gradient to g (head_scale is kept fixed)."""
    T = x.shape[0]
    o = OFF[NL]; sc = w[NW - 1]
    s = np.float32(0)
    for t in range(T):
        s += gy[t]
    g[NW - 2] += s * sc
    for j in range(3):
        h = hs[j]; q = gh[j]
        for t in range(T):
            q[t] = 0; gx[j, t] = 0
        for k in range(HK):
            lag = HK - 1 - k; a = w[o + j * HK + k] * sc
            s = np.float32(0)
            for t in range(T - lag):
                s += gy[t + lag] * h[t]
                q[t] += a * gy[t + lag]
            g[o + j * HK + k] += s * sc
    for l in range(NL - 1, -1, -1):
        o = OFF[l]; k_ = K[l]; d = D[l]
        ob = o + 9 * k_; om = ob + 3; ol = om + 3; olb = ol + 9
        g0 = gx[0]; g1 = gx[1]; g2 = gx[2]
        for c in range(3):
            s = np.float32(0); q = gx[c]
            for t in range(T):
                s += q[t]
            g[olb + c] += s
        for i in range(3):
            z = zs[l, i]; q = gh[i]; r = gz[i]
            w0 = w[ol + i]; w1 = w[ol + 3 + i]; w2 = w[ol + 6 + i]
            s0 = np.float32(0); s1 = np.float32(0); s2 = np.float32(0); sb = np.float32(0); sm = np.float32(0)
            for t in range(T):
                p = np.float32(1) if z[t] > 0 else np.float32(LEAK)
                a = p * z[t]
                s0 += g0[t] * a; s1 += g1[t] * a; s2 += g2[t] * a
                v = (q[t] + w0 * g0[t] + w1 * g1[t] + w2 * g2[t]) * p
                r[t] = v; sb += v; sm += v * x[t]
            g[ol + i] += s0; g[ol + 3 + i] += s1; g[ol + 6 + i] += s2
            g[ob + i] += sb; g[om + i] += sm
        for i in range(3):
            r = gz[i]
            for j in range(3):
                src = xs[l, j]; q = gx[j]
                for k in range(k_):
                    n = o + (i * 3 + j) * k_ + k; a = w[n]; lag = (k_ - 1 - k) * d
                    s = np.float32(0)
                    for t in range(T - lag):
                        s += r[t + lag] * src[t]
                        q[t] += a * r[t + lag]
                    g[n] += s
    for c in range(3):
        s = np.float32(0); q = gx[c]
        for t in range(T):
            s += q[t] * x[t]
        g[c] += s


@njit(parallel=True, fastmath=True, cache=True)
def loss_grad(w, X, Y, warm, pre, K, D, OFF):
    """X, Y: (B, T). The error is measured after `warm` samples, half plain, half with pre-emphasis. -> loss, gradient"""
    B, T = X.shape
    G = np.zeros((B, NW), np.float32); Ls = np.zeros(B, np.float64)
    n = np.float32(B * (T - warm))
    for b in prange(B):
        xs = np.empty((NL + 1, 3, T), np.float32); zs = np.empty((NL, 3, T), np.float32); hs = np.empty((3, T), np.float32)
        y = np.empty(T, np.float32)
        _forward(w, X[b], xs, zs, hs, y, K, D, OFF)
        gy = np.zeros(T, np.float32); L = 0.0; e1 = np.float32(0)
        for t in range(warm, T):
            e = y[t] - Y[b, t]
            p = e - pre * e1 if t > warm else np.float32(0)
            L += e * e + p * p
            gy[t] += 2 * (e + p) / n
            if t > warm:
                gy[t - 1] -= 2 * pre * p / n
            e1 = e
        Ls[b] = L / n
        _backward(w, X[b], xs, zs, hs, gy, np.empty((3, T), np.float32), np.empty((3, T), np.float32),
                  np.empty((3, T), np.float32), G[b], K, D, OFF)
    g = np.zeros(NW, np.float32)
    for b in range(B):
        g += G[b]
    return Ls.sum(), g


def run(w, x):
    """Whole signal through the network (starting from silence, like the pedal)."""
    w = np.asarray(w, np.float32); x = np.ascontiguousarray(x, np.float32); T = len(x)
    y = np.empty(T, np.float32)
    _forward(w, x, np.empty((NL + 1, 3, T), np.float32), np.empty((NL, 3, T), np.float32), np.empty((3, T), np.float32), y, K, D, OFF)
    return y


def init(rng, head_scale=0.02):
    w = np.zeros(NW, np.float32)
    w[:3] = rng.uniform(-1, 1, 3)
    for l in range(NL):
        o, k = OFF[l], K[l]; r = 1 / np.sqrt(3 * k)
        w[o:o + 9 * k + 3] = rng.uniform(-r, r, 9 * k + 3)
        w[o + 9 * k + 3:o + 9 * k + 6] = rng.uniform(-1, 1, 3)
        r = 1 / np.sqrt(3)
        w[o + 9 * k + 6:o + 9 * k + 18] = rng.uniform(-r, r, 12)
    r = 1 / np.sqrt(3 * HK)
    w[OFF[NL]:NW - 1] = rng.uniform(-r, r, 3 * HK + 1)
    w[-1] = head_scale
    return w


if __name__ == '__main__':
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
    nam = json.load(open(os.path.join(root, 'demo', 'A2.nam')))
    w = np.array(min(nam['config']['submodels'], key=lambda s: s['max_value'])['model']['weights'], np.float32)
    x = np.fromfile(os.path.join(root, 'nam/ref/data/test_in.f32'), '<f4'); r = np.fromfile(os.path.join(root, 'nam/ref/data/ref_out_lite.f32'), '<f4')
    y = run(w, x[:len(r)]); n = min(len(y), len(r))
    err = {s: float(np.sqrt(np.mean((y[s:n] - r[s:n]) ** 2) / np.mean(r[s:n] ** 2))) for s in (0, RF)}
    print('samples', n, 'relative error to the reference (all, settled):', err)
    rng = np.random.default_rng(0); T = RF + 400
    X = rng.normal(0, .2, (2, T)).astype(np.float32); Y = np.tanh(3 * X)
    w = init(rng); _, g = loss_grad(w, X, Y, RF, np.float32(.85), K, D, OFF)
    v = g / np.linalg.norm(g)
    for e in (3e-3, 1e-3):
        a = loss_grad((w + e * v).astype(np.float32), X, Y, RF, np.float32(.85), K, D, OFF)[0]
        b = loss_grad((w - e * v).astype(np.float32), X, Y, RF, np.float32(.85), K, D, OFF)[0]
        print('slope along the gradient: numeric %.6g, analytic %.6g' % ((a - b) / (2 * e), np.linalg.norm(g)))
