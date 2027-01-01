#!/usr/bin/env python3
"""Fails when code in the fast memory (.ramfunc = everything the audio runs) refers to data in flash: the data cache is off, each such read stalls for about a microsecond.
Usage: check_flash_reads.py <firmware.elf> [path prefix of the arm-none-eabi tools]"""
import re, subprocess, sys
elf, t = sys.argv[1], (sys.argv[2] if len(sys.argv) > 2 else 'arm-none-eabi-')
run = lambda *a: subprocess.run([t + a[0], *a[1:]], capture_output=True, text=True, check=True).stdout
sym = sorted((int(m[1], 16), int(m[2], 16), m[3], m[4]) for m in re.finditer(r'^(\w+) (\w+) (\w) (\S+)$', run('nm', '-S', elf), re.M))
data = [s for s in sym if 0x60002000 <= s[0] < 0x61000000 and s[2] in 'tTrR']; code = [s for s in sym if s[0] < 0x20000 and s[2] in 'tT']

bad = []; words = re.findall(r'^\s*(\w+):\s+(\w{8})\s+\.word\s+0x(\w+)', run('objdump', '-d', '-j', '.ramfunc', elf), re.M)
assert len(words) > 20 and code, 'no constants found: wrong file?'
for a, _, v in words:
    v = int(v, 16)
    for s in data:
        if s[0] <= v < s[0] + s[1] and not (v & 1):
            f = [c for c in code if c[0] <= int(a, 16) < c[0] + c[1]]; bad.append((f[0][3] if f else a, s[3]))
for f, d in sorted(set(bad)): print(f'FAIL {f} reads {d} from flash')
print('FAILED' if bad else f'flash reads: none ({len(words)} constants checked)'); sys.exit(bool(bad))
