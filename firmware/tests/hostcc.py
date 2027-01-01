"""Builds a C test for the PC with whatever compiler there is: $CC, gcc, clang, or MSVC (Visual Studio 2017 or newer).
The firmware sources stay as they are; what MSVC cannot read (inline assembler, GCC attributes) is replaced in a copy.
Used by firmware/tests and firmware_gd32/tests."""
import functools, glob, os, re, shutil, subprocess, sys

SHIM = """#define __attribute__(x)
#include <math.h>
#define __builtin_sqrtf(x) ((float)sqrt((double)(x)))
#define __builtin_fmaxf fmaxf
#define __builtin_fminf fminf
"""


@functools.lru_cache(None)
def _msvc_env():
    pats = [os.path.join(os.environ.get(v, ''), 'Microsoft Visual Studio', '*', '*', 'VC', 'Auxiliary', 'Build', 'vcvars64.bat')
            for v in ('ProgramFiles', 'ProgramFiles(x86)')]
    found = sorted(p for q in pats for p in glob.glob(q))
    if not found:
        return None
    out = subprocess.run(f'"{found[-1]}" >nul 2>&1 && set', shell=True, capture_output=True, text=True, errors='replace').stdout
    return dict(line.split('=', 1) for line in out.splitlines() if '=' in line)


@functools.lru_cache(None)
def compiler():
    """-> ('gnu', path) or ('msvc', path)"""
    for c in (os.environ.get('CC'), 'gcc', 'clang', 'cc'):
        if c and shutil.which(c):
            return 'gnu', shutil.which(c)
    env = _msvc_env()
    cl = env and shutil.which('cl', path=env.get('Path') or env.get('PATH'))
    if not cl:
        sys.exit('no host C compiler found (gcc, clang or MSVC)')
    return 'msvc', cl


def plain(src):
    """Remove inline assembler from firmware source text (interrupt locks, barriers): the PC tests run in one thread."""
    return re.sub(r'__asm__? *(?:volatile)? *\((?:[^()"]|"(?:[^"\\]|\\.)*")*\);', ';', src)


def build(sources, exe, defines=(), includes=()):
    """sources: paths. Returns the path of the program; raises when the build fails."""
    kind, cc = compiler()
    exe = os.path.abspath(exe)
    if kind == 'gnu':
        subprocess.run([cc, '-O2', '-w', '-std=gnu11', *['-D' + d for d in defines], *['-I' + i for i in includes],
                        *sources, '-o', exe, '-lm'], check=True)
        return exe
    work = exe + '_o'
    os.makedirs(work, exist_ok=True)
    shim = os.path.join(work, 'shim.h')
    with open(shim, 'w') as f:
        f.write(SHIM)
    exe += '' if exe.endswith('.exe') else '.exe'
    cmd = [cc, '/nologo', '/O2', '/std:c11', '/utf-8', '/w', '/D_USE_MATH_DEFINES', '/D_CRT_SECURE_NO_WARNINGS', '/FI' + shim,
           *['/D' + d for d in defines], *['/I' + os.path.abspath(i) for i in includes], *[os.path.abspath(s) for s in sources],
           '/Fe:' + exe, '/Fo' + work + os.sep, '/link', '/DYNAMICBASE:NO', '/INCREMENTAL:NO']
    r = subprocess.run(cmd, env=_msvc_env(), capture_output=True, text=True, errors='replace')
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise subprocess.CalledProcessError(r.returncode, 'cl')
    return exe
