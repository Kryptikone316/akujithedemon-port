#!/usr/bin/env python3
"""Report UI/slide strings whose width (Liberation Sans 13 px) needs squeezing. usage: checklang.py code..."""
import sys
from PIL import ImageFont
F=ImageFont.truetype('/usr/share/fonts/liberation-fonts/LiberationSans-Regular.ttf',13)
keys={}
for l in open('tools/trans/keys.txt',encoding='utf-8'):
    l=l.rstrip('\n')
    if '\t' in l: a,b=l.split('\t',1); keys[a]=b
# budget in px per ui key number: title menu U01-U04 74, option labels U06-U09 168 (U10 gallery 100), levels U13-15 80,
# pause-menu rows ~ 150 for U07/U08 (label + percent), slides 250
def budget(n):
    if n<=4: return 74
    if n==5: return 300
    if n<=9: return 168
    if n==10: return 150
    if n<=12: return 40
    if n<=15: return 80
    if n==16 or n==17: return 70
    if n==18: return 160
    if n==19: return 150
    if n in(20,21): return 60
    if n==22: return 200
    if n<=30: return 120
    return 250
for code in sys.argv[1:]:
    for l in open(f'tools/trans/{code}.tsv',encoding='utf-8'):
        l=l.rstrip('\n')
        if not l.startswith('U'): continue
        k,v=l.split('\t',1); n=int(k[1:]); w=F.getlength(v); b=budget(n)
        if w>b: print(f'{code} {k} {w:.0f}/{b} x{b/w:.2f} {v}')
