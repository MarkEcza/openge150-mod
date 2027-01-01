"""Plays the presets through the pedal's own sound code (gate, effects, amp, EQ, cab, drums) on the PC, checks their loudness and writes WAVs.
Needs a C compiler (see firmware/tests/hostcc.py). MIT. Usage: render.py <folder with amps/, cabs/, presets-all.json> [output folder for WAVs] [--set-master]
       render.py <folder> [output folder] --bank=<preset file> [--set]: any other bank, also without amp. --set writes LEVELS in make_presets.py."""
import glob, json, os, struct, subprocess, sys, tempfile, wave
from concurrent.futures import ThreadPoolExecutor
import numpy as np
H = os.path.dirname(os.path.abspath(__file__)); T = os.path.join(H, '..', 'firmware', 'tests'); sys.path.insert(0, T)
import hostcc, run_host_tests
from demos import KIND, PEAK, TARGET, read_cab, riff, shelf
from scipy.signal import lfilter
ORDER = ('fx', 'drive', 'mod', 'delay', 'reverb')


def build(folder):
    return hostcc.build([os.path.join(H, 'render.c'), *run_host_tests.chain_parts(folder)], os.path.join(folder, 'render'), includes=[run_host_tests.SRC, folder])


def play(exe, p, model, cabs, x, drums=None, pedal=None):
    """p: preset, model: parsed .nam or None, drums: (pattern, bpm, level). Returns (n, 2) samples. Same value conversion as bridge.c, MASTER full.
    pedal: 0..100 or -1 = moving; without it, it moves for the foot wah and whammy."""
    if pedal is None: pedal = -1 if p['fx']['fx']['on'] and p['fx']['fx']['type'] in (3, 4) else 100
    x = np.pad(np.asarray(x, np.float32), (0, -len(x) % 32)); a = p['amp']; g = p['gate']; t = lambda v: (v - 50) * .24
    w = np.array(model['weights'], np.float32) if model else np.zeros(1871, np.float32)
    trim = float(np.clip(-20 - model['metadata']['loudness'], -24, 24)) if model else 0.
    q = struct.pack('<9i10f', bool(p['ampOn'] and model), p['cabOn'], not p['eqOff'], p['cabR'] > 0, p['nsOn'], *(drums or (-1, 100, 60)), pedal,
                    trim, (a[0] - 50) * .4, t(a[1]), t(a[2]), t(a[3]), t(a[4]), -36 + .36 * a[5], -80 + .6 * g[0], 20 + 4.8 * g[1], 10 + .7 * g[2])
    q += struct.pack('<25i', *[v for k in ORDER for v in (p['fx'][k]['on'], p['fx'][k]['type'], *p['fx'][k]['p'])])
    q += b''.join(np.asarray(v, np.float32).tobytes() for v in (w, cabs[p['ir']], cabs[max(p['cabR'] - 1, 0)])) + struct.pack('<i', len(x)) + x.tobytes()
    r = subprocess.run([exe], input=q, capture_output=True, check=True, timeout=120).stdout
    return np.frombuffer(r, np.float32).reshape(-1, 2)


def loudness(y):
    """rough loudness weighting, average of the parts that are played"""
    e = 0
    for c in y.T: w = shelf(lfilter([1, -1], [1, -.985], c), 1, 1500, 4); e = e + (w[:len(w) // 2400 * 2400].reshape(-1, 2400) ** 2).mean(1) / 2
    return 10 * np.log10(e[e > e.max() * .01].mean())


def write(path, y):
    with wave.open(path, 'wb') as f: f.setnchannels(2); f.setsampwidth(2); f.setframerate(48000); f.writeframes((np.clip(y, -1, 1) * 32767).astype('<i2').tobytes())


def bank(src, file, out, put):
    amps, cabs, _ = load(src); presets = json.load(open(os.path.join(src, file)))['presets']; R = {k: riff(k) for k in ('clean', 'rock', 'lead', 'bass')}; bad = False; got = {}
    def kind(p):                                                                       # harmonies and synths follow one note at a time
        if p['ampOn'] and KIND.get(amps[p['model']]['metadata']['name']) == 'bass': return 'bass'
        f, dr = p['fx']['fx'], p['fx']['drive']; return 'lead' if f['on'] and f['type'] in (5, 7, 12, 13, 14, 15, 16, 17) else 'bass' if f['on'] and f['type'] == 6 else 'rock' if dr['on'] or p['model'] > 2 else 'clean'
    with tempfile.TemporaryDirectory() as d, ThreadPoolExecutor(6) as ex:
        exe = build(d); ks = [kind(p) for p in presets]
        for n, (p, k, y) in enumerate(zip(presets, ks, ex.map(lambda q: play(exe, q[0], amps[q[0]['model']] if q[0]['ampOn'] else None, cabs, R[q[1]]), zip(presets, ks)))):
            aim = TARGET if p['ampOn'] else loudness(np.stack([R[k], R[k]], 1)); L, pk = loudness(y), np.abs(y).max(); step = min(aim - L, 20 * np.log10(PEAK / pk)); m = p['amp'][5]; want = int(np.clip(np.floor(m + step / .36 + .5), 0, 100))
            short = step - (100 - m) * .36; off = abs(want - m) > 1 or short > 1.5; bad |= off or not np.isfinite(y).all(); got[p['name']] = want
            print(f"{p['name']:16}{k:6} loudness {L:6.1f} of {aim:6.1f} dB  peak {pk:.2f}  master {m}" + (f'  -> should be {want}' if abs(want - m) > 1 else '  ok') + (f'  {short:.1f} dB too quiet at 100' if short > 1.5 else ''))
            if out: os.makedirs(out, exist_ok=True); write(os.path.join(out, f"{n + 1:02d} {p['name']}.wav"), y * (1.7 if p['ampOn'] else 1))
    if put:
        import re
        f = os.path.join(H, 'make_presets.py'); s = open(f, encoding='utf-8').read(); m = re.search(r'^LEVELS = (\{.*\})$', s, re.M); lv = json.loads(m[1].replace("'", '"')) | got
        open(f, 'w', encoding='utf-8', newline='\n').write(s[:m.start(1)] + repr(lv) + s[m.end(1):]); bad = False
    return bad


def load(src):
    amps = [json.load(open(f)) for f in sorted(glob.glob(os.path.join(src, 'amps', '*.nam')))]
    return amps, [read_cab(f) for f in sorted(glob.glob(os.path.join(src, 'cabs', '*.wav')))], json.load(open(os.path.join(src, 'presets-all.json')))['presets']


if __name__ == '__main__':
    arg = [a for a in sys.argv[1:] if a[0] != '-']; b = [a[7:] for a in sys.argv if a.startswith('--bank=')]
    if b: sys.exit(bank(arg[0], b[0], arg[1] if len(arg) > 1 else None, '--set' in sys.argv))
    amps, cabs, presets = load(arg[0]); presets = [p for p in presets if p['ampOn'] and p['model'] < len(amps)]
    R = {k: riff(k) for k in ('clean', 'rock', 'lead', 'bass')}; bad = False; masters = {}
    with tempfile.TemporaryDirectory() as d, ThreadPoolExecutor(4) as ex:
        exe = build(d); kind = [KIND.get(amps[p['model']]['metadata']['name'], 'rock') for p in presets]
        for n, (p, k, y) in enumerate(zip(presets, kind, ex.map(lambda q: play(exe, q[0], amps[q[0]['model']], cabs, R[q[1]]), zip(presets, kind)))):
            L, pk = loudness(y), np.abs(y).max(); step = min(TARGET - L, 20 * np.log10(PEAK / pk)); want = int(np.clip(np.floor(p['amp'][5] + step / .36 + .5), 0, 100))
            off = abs(want - p['amp'][5]) > 1; bad |= off or not np.isfinite(y).all(); masters[p['name']] = want
            f = np.abs(np.fft.rfft(y.mean(1))) ** 2; hz = np.fft.rfftfreq(len(y), 1 / 48000); b = lambda lo, hi: 10 * np.log10(f[(hz > lo) & (hz < hi)].sum() / f[(hz > 60) & (hz < 12000)].sum())
            print(f"{p['name']:16}{k:6} loudness {L:6.1f} dB  peak {pk:.2f}  lows {b(60, 200):5.1f}  mids {b(400, 1600):5.1f}  highs {b(3000, 8000):5.1f} dB  master {p['amp'][5]}" + (f'  -> should be {want}' if off else '  ok'))
            if len(arg) > 1: os.makedirs(arg[1], exist_ok=True); write(os.path.join(arg[1], f"{n + 1:02d} {p['name']}.wav"), y * 1.7)
    if '--set-master' in sys.argv:                                                     # writes the values into make_presets.py
        import re
        f = os.path.join(H, 'make_presets.py'); s = open(f).read()
        for name, m in masters.items(): s, c = re.subn(r"(preset\('" + re.escape(name) + r"', \w+, \w+, \((?:\d+, ){5})\d+\)", lambda q: q[1] + f'{m})', s); print(name, m, c)
        open(f, 'w', newline='\n').write(s); bad = False
    sys.exit(bad)
