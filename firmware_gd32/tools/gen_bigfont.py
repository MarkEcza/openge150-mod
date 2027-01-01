#!/usr/bin/env python3
"""Writes src/bigfont.h: the large rounded font of the pedal screen in four sizes, 2 bits per pixel (smooth edges).
The letters are our own drawing: every glyph is a list of strokes (lines and arcs) below, on a grid where capitals are 10 units high,
small letters 7 and descenders -3. No other font is used. Usage: gen_bigfont.py [output] [--sheet specimen.png]"""
import math, os, sys
import numpy as np


def L(*p): return [(p[i], p[i + 1]) for i in range(0, len(p), 2)]


def E(cx, cy, rx, ry, a, b):                           # arc from angle a to b in degrees, 0 = right, 90 = up
    n = max(6, int(abs(b - a) / 7))
    return [(cx + rx * math.cos(math.radians(a + (b - a) * i / n)), cy + ry * math.sin(math.radians(a + (b - a) * i / n))) for i in range(n + 1)]


DOT = lambda x, y: [(x, y), (x + 0.01, y)]
G = {  # char: (width, strokes...)
    ' ': (3.2,), '!': (0.4, L(.2, 10, .2, 3.6), DOT(.2, .3)), '"': (2.6, L(0, 10, 0, 7.4), L(2.6, 10, 2.6, 7.4)),
    '#': (6.8, L(2.4, 9.2, 1.4, .8), L(5.4, 9.2, 4.4, .8), L(.2, 6.6, 6.8, 6.6), L(0, 3.4, 6.6, 3.4)),
    '$': (6, E(3, 7.3, 2.9, 2.0, 35, 270) + E(3, 2.9, 3, 2.4, 90, -145), L(3, 11, 3, -1)),
    '%': (8.4, E(1.7, 7.9, 1.7, 2.1, 0, 360), E(6.7, 2.1, 1.7, 2.1, 0, 360), L(6.9, 10, 1.5, 0)),
    '&': (7.4, L(7.2, 0, 1.6, 6.6) + E(2.9, 7.9, 1.9, 2.1, 200, -30) + E(3.0, 2.6, 2.9, 2.6, 125, 300) + L(7, 4.4)),
    "'": (.3, L(.1, 10, .1, 7.4)), '(': (2.2, E(3.4, 4.2, 3.4, 7, 125, 235)), ')': (2.2, E(-1.2, 4.2, 3.4, 7, 55, -55)),
    '*': (4.4, L(2.2, 10, 2.2, 5.6), L(.3, 8.9, 4.1, 6.7), L(4.1, 8.9, .3, 6.7)), '+': (6, L(3, 7.6, 3, 1.6), L(0, 4.6, 6, 4.6)),
    ',': (.8, L(.6, .4, 0, -2)), '-': (4, L(0, 4.6, 4, 4.6)), '.': (.4, DOT(.2, .2)), '/': (4.6, L(0, -1, 4.6, 10.6)),
    '0': (6.4, E(3.2, 6.6, 3.2, 3.4, 0, 180) + E(3.2, 3.4, 3.2, 3.4, 180, 360) + L(6.4, 6.6)),
    '1': (6.4, L(1, 7.9, 3.7, 10, 3.7, 0)), '2': (6.4, E(3.2, 7.0, 3.0, 3.0, 165, -25) + L(.2, 0, 6.3, 0)),
    '3': (6.4, E(3.0, 7.55, 2.7, 2.45, 150, -90) + E(3.0, 2.6, 3.2, 2.6, 88, -150)), '4': (6.4, L(4.7, 0, 4.7, 10, 0, 3, 6.6, 3)),
    '5': (6.4, L(5.7, 10, 1.1, 10, .7, 5.5) + E(3.0, 3.2, 3.3, 3.2, 128, -148)),
    '6': (6.4, E(3.2, 3.2, 3.2, 3.2, 0, 360), L(.05, 3.2) + E(5.6, 3.6, 5.6, 6.4, 175, 97)),
    '7': (6.4, L(.2, 10, 6.3, 10, 2.3, 0)), '8': (6.4, E(3.2, 7.6, 2.6, 2.4, 0, 360), E(3.2, 2.6, 3.2, 2.6, 0, 360)),
    '9': (6.4, E(3.2, 6.8, 3.2, 3.2, 0, 360), L(6.35, 6.8) + E(.8, 6.4, 5.6, 6.4, -5, -83)),
    ':': (.4, DOT(.2, .6), DOT(.2, 6)), ';': (.8, L(.6, .4, 0, -2), DOT(.6, 6)), '<': (5, L(5, 8, 0, 4.6, 5, 1.2)),
    '=': (5.6, L(0, 6.2, 5.6, 6.2), L(0, 3, 5.6, 3)), '>': (5, L(0, 8, 5, 4.6, 0, 1.2)),
    '?': (5.4, E(2.7, 7.3, 2.6, 2.7, 165, -40) + L(2.7, 4.2, 2.7, 3.2), DOT(2.7, .3)),
    '@': (9, E(4.5, 4.4, 1.9, 2.2, 0, 360), L(6.4, 6.6, 6.4, 3.2) + E(7.6, 3.4, 1.2, 1.2, 180, 330) + E(4.5, 4.4, 4.5, 4.9, -5, 290)),
    'A': (7.4, L(0, 0, 3.7, 10, 7.4, 0), L(1.3, 3.3, 6.1, 3.3)),
    'B': (6.4, L(3.4, 5.3, 0, 5.3, 0, 10, 3.4, 10) + E(3.4, 7.65, 2.5, 2.35, 90, -90), L(3.4, 5.3) + E(3.6, 2.65, 2.8, 2.65, 90, -90) + L(0, 0, 0, 5.3)),
    'C': (7, E(4.1, 5, 4.1, 5, 48, 312)), 'D': (7, L(2.4, 0, 0, 0, 0, 10, 2.4, 10) + E(2.4, 5, 4.6, 5, 90, -90)),
    'E': (5.8, L(5.8, 10, 0, 10, 0, 0, 5.8, 0), L(0, 5.2, 5, 5.2)), 'F': (5.6, L(5.6, 10, 0, 10, 0, 0), L(0, 5, 4.8, 5)),
    'G': (7.4, E(4.1, 5, 4.1, 5, 48, 322) + L(7.4, 4.6, 4.6, 4.6)), 'H': (6.8, L(0, 0, 0, 10), L(6.8, 0, 6.8, 10), L(0, 5.2, 6.8, 5.2)),
    'I': (.3, L(.1, 0, .1, 10)), 'J': (4.8, L(4.8, 10, 4.8, 2.8) + E(2.4, 2.6, 2.4, 2.6, 0, -165)),
    'K': (6.4, L(0, 0, 0, 10), L(6, 10, 0, 4), L(2.3, 6.2, 6.4, 0)), 'L': (5.4, L(0, 10, 0, 0, 5.4, 0)),
    'M': (8.4, L(0, 0, 0, 10, 4.2, 3.4, 8.4, 10, 8.4, 0)), 'N': (6.9, L(0, 0, 0, 10, 6.9, 0, 6.9, 10)), 'O': (8, E(4, 5, 4, 5, 0, 360)),
    'P': (6.2, L(0, 0, 0, 10, 3.3, 10) + E(3.3, 7.2, 2.9, 2.8, 90, -90) + L(0, 4.4)), 'Q': (8, E(4, 5, 4, 5, 0, 360), L(5, 2.6, 7.8, -.6)),
    'R': (6.4, L(0, 0, 0, 10, 3.3, 10) + E(3.3, 7.2, 2.9, 2.8, 90, -90) + L(0, 4.4), L(3.2, 4.4, 6.4, 0)),
    'S': (6.2, E(3.1, 7.55, 2.8, 2.45, 32, 250) + E(3.1, 2.65, 3.1, 2.65, 78, -148)), 'T': (7, L(0, 10, 7, 10), L(3.5, 10, 3.5, 0)),
    'U': (6.8, L(0, 10, 0, 3.4) + E(3.4, 3.4, 3.4, 3.4, 180, 360) + L(6.8, 10)), 'V': (7.2, L(0, 10, 3.6, 0, 7.2, 10)),
    'W': (10.4, L(0, 10, 2.5, 0, 5.2, 8.6, 7.9, 0, 10.4, 10)), 'X': (6.8, L(0, 0, 6.8, 10), L(0, 10, 6.8, 0)),
    'Y': (6.8, L(0, 10, 3.4, 4.6, 6.8, 10), L(3.4, 4.6, 3.4, 0)), 'Z': (6.4, L(0, 10, 6.4, 10, 0, 0, 6.4, 0)),
    '[': (2, L(2, 11, 0, 11, 0, -2, 2, -2)), '\\': (4.6, L(0, 10.6, 4.6, -1)), ']': (2, L(0, 11, 2, 11, 2, -2, 0, -2)),
    '^': (5, L(0, 6.6, 2.5, 10, 5, 6.6)), '_': (6, L(0, -1.6, 6, -1.6)), '`': (1.6, L(0, 10, 1.6, 8.2)),
    'a': (5.2, L(5.2, 0, 5.2, 7), E(2.6, 3.5, 2.6, 3.5, 0, 360)), 'b': (5.4, L(0, 0, 0, 10.4), E(2.8, 3.5, 2.6, 3.5, 0, 360)),
    'c': (4.9, E(2.8, 3.5, 2.8, 3.5, 48, 312)), 'd': (5.4, L(5.4, 0, 5.4, 10.4), E(2.6, 3.5, 2.6, 3.5, 0, 360)),
    'e': (5.4, L(.1, 3.7, 5.4, 3.7) + E(2.7, 3.5, 2.7, 3.5, 3, 318)), 'f': (3.8, E(3.4, 8.2, 2, 2.2, 80, 180) + L(1.4, 0), L(0, 6.6, 3.5, 6.6)),
    'g': (5.4, E(2.6, 3.5, 2.6, 3.5, 0, 360), L(5.4, 7, 5.4, -.6) + E(2.8, -.6, 2.6, 2.4, 0, -145)),
    'h': (5, L(0, 0, 0, 10.4), L(0, 4.4) + E(2.5, 4.4, 2.5, 2.6, 180, 0) + L(5, 0)), 'i': (.4, L(.2, 0, .2, 7), DOT(.2, 9.7)),
    'j': (2.2, L(1.9, 7, 1.9, -1) + E(.2, -1, 1.7, 2, 0, -80), DOT(1.9, 9.7)), 'k': (4.9, L(0, 0, 0, 10.4), L(4.6, 7, 0, 2.6), L(1.9, 4.3, 4.9, 0)),
    'l': (1.6, L(.1, 10.4, .1, 1.6) + E(1.6, 1.6, 1.5, 1.6, 180, 270)),
    'm': (8.6, L(0, 0, 0, 7), L(0, 4.6) + E(2.15, 4.6, 2.15, 2.4, 180, 0) + L(4.3, 0), L(4.3, 4.6) + E(6.45, 4.6, 2.15, 2.4, 180, 0) + L(8.6, 0)),
    'n': (5, L(0, 0, 0, 7), L(0, 4.4) + E(2.5, 4.4, 2.5, 2.6, 180, 0) + L(5, 0)), 'o': (5.6, E(2.8, 3.5, 2.8, 3.5, 0, 360)),
    'p': (5.4, L(0, -3, 0, 7), E(2.8, 3.5, 2.6, 3.5, 0, 360)), 'q': (5.4, L(5.4, -3, 5.4, 7), E(2.6, 3.5, 2.6, 3.5, 0, 360)),
    'r': (3.4, L(0, 0, 0, 7), L(0, 4) + E(2.8, 4, 2.8, 3, 180, 80)), 's': (4.6, E(2.3, 5.3, 2.05, 1.7, 30, 250) + E(2.3, 1.85, 2.3, 1.85, 78, -148)),
    't': (3.6, L(1.4, 9.4, 1.4, 1.8) + E(3.2, 1.8, 1.8, 1.8, 180, 275), L(0, 6.8, 3.4, 6.8)), 'u': (5, L(0, 7, 0, 2.6) + E(2.5, 2.6, 2.5, 2.6, 180, 360), L(5, 7, 5, 0)),
    'v': (5.2, L(0, 7, 2.6, 0, 5.2, 7)), 'w': (7.8, L(0, 7, 2, 0, 3.9, 6, 5.8, 0, 7.8, 7)), 'x': (5, L(0, 0, 5, 7), L(0, 7, 5, 0)),
    'y': (5.2, L(0, 7, 2.7, 0), L(5.2, 7, 2, -1.8, .2, -3)), 'z': (4.8, L(0, 7, 4.8, 7, 0, 0, 4.8, 0)),
    '{': (2.4, E(2.4, 8.9, 1.4, 2, 90, 180) + L(1, 5.8, 0, 4.4, 1, 3) + E(2.4, 0, 1.4, 2, 180, 270)), '|': (.3, L(.1, 11, .1, -2)),
    '}': (2.4, E(0, 8.9, 1.4, 2, 90, 0) + L(1.4, 5.8, 2.4, 4.4, 1.4, 3) + E(0, 0, 1.4, 2, 0, -90)),
    '~': (6, E(1.6, 4.2, 1.5, 1.2, 180, 40) + E(4.4, 5, 1.5, 1.2, 220, 360)),
}
ASCII = ''.join(chr(c) for c in range(32, 127))
# name, characters, capital height in pixels, stroke width, side bearing, rows above the capitals, rows below the base line
SIZES = [('M', ASCII, 13, 2.1, 1.3, 2, 5), ('L', ASCII, 19, 3.0, 1.8, 3, 6), ('XL', ASCII, 28, 4.3, 2.6, 4, 9), ('XXL', '0123456789ABCDEFG#-', 92, 13.5, 6.5, 0, 0)]


def glyph(c, cap, pen, side, up, down):
    w, *st = G[c]
    if c in '0123456789':
        w = 6.4                                         # all digits equally wide: numbers do not jump
    k = (cap - pen) / 10.0
    W = int(round(w * k + pen + 2 * side)) if st else int(round(w * k + 2 * side))
    H = up + cap + down
    yy, xx = np.mgrid[0:H, 0:W] + 0.5
    d = np.full((H, W), 1e9)
    x0 = (W - w * k) / 2.0; y0 = up + cap - pen / 2.0
    for s in st:
        p = [(x0 + x * k, y0 - y * k) for x, y in s]
        for (ax, ay), (bx, by) in zip(p, p[1:]):
            ux, uy = bx - ax, by - ay; n = ux * ux + uy * uy or 1e-9
            t = np.clip(((xx - ax) * ux + (yy - ay) * uy) / n, 0, 1)
            d = np.minimum(d, np.hypot(xx - ax - t * ux, yy - ay - t * uy))
    return np.rint(np.clip(pen / 2.0 - d + 0.5, 0, 1) * 3).astype(int)


def main():
    out = next((a for a in sys.argv[1:] if not a.startswith('--') and not a.endswith('.png')), os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'bigfont.h'))
    o = ['/* Written by tools/gen_bigfont.py (own drawing, no other font used). 2 bits per pixel, row by row, first pixel in the high bits. */',
         'typedef struct { const unsigned char *bits; const unsigned short *off; const unsigned char *adv; const char *set; unsigned char h, n; } Font;']
    sheets, total = [], 0
    for name, chars, cap, pen, side, up, down in SIZES:
        bits, off, adv, imgs = [], [], [], []
        for c in chars:
            g = glyph(c, cap, pen, side, up, down); imgs.append(g)
            off.append(len(bits)); adv.append(g.shape[1])
            v = list(g.flatten()) + [0] * (-g.size % 4)
            bits += [v[i] << 6 | v[i + 1] << 4 | v[i + 2] << 2 | v[i + 3] for i in range(0, len(v), 4)]
        assert off[-1] < 65536
        n = name.lower(); total += len(bits) + 3 * len(chars)
        o.append(f'static const unsigned char f{n}_bits[{len(bits)}] = {{')
        o += [','.join(str(int(b)) for b in bits[i:i + 48]) + ',' for i in range(0, len(bits), 48)] + ['};']
        o.append(f'static const unsigned short f{n}_off[{len(off)}] = {{{",".join(map(str, off))}}};')
        o.append(f'static const unsigned char f{n}_adv[{len(adv)}] = {{{",".join(map(str, adv))}}};')
        s = '0' if chars == ASCII else f'"{chars}"'
        o.append(f'static const Font F{name} = {{f{n}_bits, f{n}_off, f{n}_adv, {s}, {up + cap + down}, {len(chars)}}};')
        for i in range(0, len(imgs), 24 if cap < 60 else 7):
            sheets.append(np.hstack(imgs[i:i + (24 if cap < 60 else 7)]))
    open(out, 'w', newline='\n').write('\n'.join(o) + '\n')
    print(f'{total} bytes of flash -> {out}')
    if '--sheet' in sys.argv:
        from PIL import Image
        W = max(s.shape[1] for s in sheets); im = np.vstack([np.pad(s, ((2, 2), (0, W - s.shape[1]))) for s in sheets]) * 85
        Image.fromarray(im.astype('uint8')).save(next(a for a in sys.argv if a.endswith('.png')))


main()
