"""Boxes of 1 x 1 x 1 which the mod stretches into the lines and posts around an area of the headquarters. usage: areas.py <folder>"""
import sys
from meshkit import Part, write_mesh
for name, col in { 'garage': (60, 130, 230), 'yard': (235, 190, 50), 'plant': (120, 200, 90), 'office': (225, 90, 60) }.items():
    p = Part('body'); p.box((0, 0, 0), (.5, .5, .5), col); write_mesh(f'{sys.argv[1]}/area_{name}.mesh', [p])
