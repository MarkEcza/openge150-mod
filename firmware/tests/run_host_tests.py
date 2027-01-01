#!/usr/bin/env python3
"""Builds and runs all PC tests of the DSP firmware (gcc, clang or MSVC, see hostcc.py).
Usage: run_host_tests.py [--wav FOLDER] [name ...]"""
import argparse, os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, H)
import hostcc  # noqa: E402
SRC = os.path.join(H, '..', 'src'); PACK = os.path.join(H, '..', '..', 'demo', 'demo_pack.bin')
BASE = 'e8e7166'                                       # last commit before drums, effects and looper


def read(p):
    return open(p, encoding='utf-8').read()


def host(name, d):                                     # firmware source as <name>_host.c
    p = os.path.join(d, name + '_host.c')
    open(p, 'w', encoding='utf-8').write(hostcc.plain(read(os.path.join(SRC, name + '.c'))))
    return p


def base_chain(d):                                     # old chain.c, all public functions renamed to base_chain_*
    r = subprocess.run(['git', 'show', f'{BASE}:firmware/src/chain.c'], cwd=H, capture_output=True)
    if r.returncode:
        sys.exit(f'git commit {BASE} is needed for the comparison with the old signal path')
    s = hostcc.plain(r.stdout.decode('utf-8').replace('\r\n', '\n'))
    fn = sorted(set(re.findall(r'\b(chain_\w+)\(', read(os.path.join(SRC, 'chain.h')))))
    p = os.path.join(d, 'base_chain.c')
    open(p, 'w', encoding='utf-8').write(''.join(f'#define {f} base_{f}\n' for f in fn) + s)
    return p


def t_ota(d, wav):
    return hostcc.build([os.path.join(H, 'ota_test.c')], d + '/ota', includes=[SRC]), [PACK]


def t_tuner(d, wav):
    return hostcc.build([os.path.join(H, 'tuner_test.c'), os.path.join(SRC, 'tuner.c')], d + '/tuner', includes=[SRC]), []


def chain_parts(d, but=()):                            # chain.c and what it calls, without the modules a test includes itself
    return [host('chain', d), *[host(m, d) for m in ('drums', 'effects', 'looper') if m not in but],
            *[os.path.join(SRC, f) for f in ('fir.c', 'hiss.c', 'nam_a2lite.c', 'tuner.c')]]


def t_drums(d, wav):
    host('drums', d)
    return hostcc.build([os.path.join(H, 'drums_test.c'), base_chain(d), *chain_parts(d, ['drums'])], d + '/drums', includes=[SRC, d]), [PACK] + ([wav] if wav else [])


def t_effects(d, wav):
    host('effects', d)
    return hostcc.build([os.path.join(H, 'effects_test.c'), base_chain(d), *chain_parts(d, ['effects'])], d + '/effects', includes=[SRC, d]), \
        [[wav or '', *map(str, p)] for p in ((-1, 0, 0), (0, 0, 4), (0, 5, 8), (0, 9, 12), (0, 13, 17), (1, 0, 99), (2, 0, 5), (2, 6, 99), (3, 0, 99), (4, 0, 99))]


def t_synth(d, wav):
    host('effects', d)
    return hostcc.build([os.path.join(H, 'synth_test.c')], d + '/synth', includes=[SRC, d]), []


def t_hiss(d, wav):
    return hostcc.build([os.path.join(H, 'hiss_test.c'), *chain_parts(d)], d + '/hiss', includes=[SRC, d]), []


def t_switch(d, wav):
    return hostcc.build([os.path.join(H, 'switch_test.c'), *chain_parts(d)], d + '/switch', includes=[SRC, d]), [PACK]


def t_usbaudio(d, wav):
    return hostcc.build([os.path.join(H, 'usbaudio_test.c')], d + '/usbaudio', includes=[SRC]), []


def t_looper(d, wav):
    host('looper', d)
    return hostcc.build([os.path.join(H, 'looper_test.c'), *chain_parts(d, ['looper'])], d + '/looper', includes=[SRC, d]), [wav] if wav else []


def mocked(name, d):                                    # like host(), registers simulated by tests/mockreg.h
    p = host(name, d); s = read(p)
    open(p, 'w', encoding='utf-8').write(s.replace('#include "rt1052.h"', '#include "mockreg.h"\n' + ''.join(
        f'{line}\n' for line in read(os.path.join(SRC, 'rt1052.h')).splitlines() if line.startswith('#define') and not line.startswith('#define REG'))))


def t_sdram(d, wav):
    mocked('sdram', d)
    return hostcc.build([os.path.join(H, 'sdram_test.c')], d + '/sdram', includes=[SRC, H, d]), []


def t_audioclk(d, wav):
    mocked('audioclk', d)
    return hostcc.build([os.path.join(H, 'audioclk_test.c'), os.path.join(d, 'audioclk_host.c')], d + '/audioclk', includes=[H, SRC, d]), []


def t_guard(d, wav):
    mocked('guard', d)
    return hostcc.build([os.path.join(H, 'guard_test.c')], d + '/guard', includes=[SRC, H, d]), []


def t_bridge(d, wav):
    mocked('bridge', d)
    return hostcc.build([os.path.join(H, 'bridge_test.c')], d + '/bridge', includes=[SRC, H, d]), []


def t_pinfind(d, wav):                                 # test build of the pedal and the ESP32 sketch against each other
    ino = os.path.join(H, '..', '..', 'tools', 'pinfinder', 'pinfinder')
    if read(os.path.join(ino, 'pinfind_proto.h')) != read(os.path.join(SRC, 'pinfind_proto.h')):
        raise OSError('pinfind_proto.h differs between firmware/src and tools/pinfinder/pinfinder')
    host('pinfind', d)
    for f in ('pinfind_proto.h', 'pinfinder.ino'):     # one copy, so that #pragma once works
        shutil.copy(os.path.join(ino, f), d)
    h = read(os.path.join(SRC, 'rt1052.h')); line = '#define REG32(a) (*(volatile uint32_t *)(a))'
    assert line in h
    open(os.path.join(d, 'rt1052.h'), 'w', encoding='utf-8').write(h.replace(line, '#define REG32(a) (*pf_reg(a))'))
    return hostcc.build([os.path.join(H, 'pinfind_test.cpp')], d + '/pinfind', includes=[d, SRC], defines=['PINFIND=1']), []


TESTS = {k[2:]: v for k, v in list(globals().items()) if k.startswith('t_')}


def run(name, top, wav):
    d = os.path.join(top, name); os.makedirs(d)
    try:
        exe, args = TESTS[name](d, wav)
        parts = args if args and isinstance(args[0], list) else [args]                    # parts of a long test run at the same time
        with ThreadPoolExecutor(os.cpu_count()) as ex:
            rs = list(ex.map(lambda p: subprocess.run([exe, *p], capture_output=True, text=True, timeout=170, errors='replace'), parts))
        return name, ''.join(r.stdout + r.stderr for r in rs), max((r.returncode for r in rs), key=abs)
    except (subprocess.SubprocessError, OSError) as e:
        return name, f'{e}\n', 1


if __name__ == '__main__':
    a = argparse.ArgumentParser(); a.add_argument('--wav'); a.add_argument('names', nargs='*'); a = a.parse_args()
    if a.wav:
        os.makedirs(a.wav, exist_ok=True)
    hostcc.compiler()
    bad = []
    with tempfile.TemporaryDirectory() as top, ThreadPoolExecutor() as ex:
        for name, out, rc in ex.map(lambda n: run(n, top, a.wav and os.path.abspath(a.wav)), a.names or list(TESTS)):
            print(f'== {name}: {"ok" if rc == 0 else "FAILED (%s)" % rc}\n{out}')
            bad += [name] if rc else []
    print('FAILED: ' + ', '.join(bad) if bad else 'all DSP host tests ok')
    sys.exit(bool(bad))
