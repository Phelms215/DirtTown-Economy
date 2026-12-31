"""Boxes of 1 x 1 x 1 which the mod stretches into the lines and posts around an area of the headquarters. And the flag for loose material, with the
clods that fall. usage: areas.py <folder>"""
import sys
from meshkit import Part, write_mesh
for name, col in { 'garage': (60, 130, 230), 'yard': (235, 190, 50), 'plant': (120, 200, 90), 'office': (225, 90, 60), 'drop': (245, 130, 20), 'no': (205, 45, 40) }.items():
    p = Part('body'); p.box((0, 0, 0), (.5, .5, .5), col); write_mesh(f'{sys.argv[1]}/area_{name}.mesh', [p])
for name, col in { '': (245, 130, 20), '_no': (205, 45, 40) }.items():
    p = Part('body'); p.tube((0, 0, 0), (0, 3.4, 0), .035, (235, 235, 230), 10); p.tube((0, 3.4, 0), (0, 3.48, 0), .06, col, 10); p.tube((0, 0, 0), (0, .16, 0), .28, (45, 45, 48), 16, .12)
    for i, y in enumerate((.5, .9, 1.3)): p.tube((0, y, 0), (0, y + .2, 0), .04, col, 10)
    for i in range(6):                                             # the cloth, in folds. An arrow points down on it
        x0, x1 = .04 + i * .22, .04 + (i + 1) * .22; z0, z1 = (.05 if i % 2 else 0), (0 if i % 2 else .05); c = col if i % 2 else tuple(int(v * .88) for v in col); lo, hi = 2.42 + .02 * i, 3.34 - .02 * i
        p.convex([[(x0, lo, z0 - .008), (x1, lo + .02, z1 - .008), (x1, hi - .02, z1 - .008), (x0, hi, z0 - .008)], [(x0, lo, z0 + .008), (x1, lo + .02, z1 + .008), (x1, hi - .02, z1 + .008), (x0, hi, z0 + .008)]], c)
    for s in (-1, 1): p.convex([[(.62, 3.12, s * .06), (.78, 3.12, s * .06), (.78, 2.88, s * .06), (.62, 2.88, s * .06)], [(.62, 3.12, s * .075), (.78, 3.12, s * .075), (.78, 2.88, s * .075), (.62, 2.88, s * .075)]], (250, 250, 245)); p.convex([[(.5, 2.88, s * .06), (.9, 2.88, s * .06), (.7, 2.6, s * .06)], [(.5, 2.88, s * .075), (.9, 2.88, s * .075), (.7, 2.6, s * .075)]], (250, 250, 245))
    write_mesh(f'{sys.argv[1]}/delivery_flag{name}.mesh', [p])
for name, col in { 'sand': (205, 176, 116), 'gravel': (138, 136, 130), 'clay': (160, 98, 62), 'dirt': (92, 68, 45) }.items():
    p = Part('body'); p.tube((0, -.8, 0), (0, .1, .1), .55, col, 6, 1); p.tube((0, .1, .1), (.1, .8, 0), 1, tuple(int(v * 1.1) for v in col), 6, .45); write_mesh(f'{sys.argv[1]}/loose_{name}.mesh', [p])
