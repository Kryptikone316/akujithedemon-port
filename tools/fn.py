#!/usr/bin/env python3
"""fn.py <addr hex> [more...] : print decompiled functions from re/ghidra/game_en.c"""
import re,sys,os
fs=[]
for n in ('game_en.c','ddd_en.c'):
    p=os.path.join(os.path.dirname(__file__),'..','re','ghidra',n)
    if os.path.exists(p): fs+=re.split(r'(?m)^// ===== ',open(p).read())[1:]
d={}
for f in fs:
    a=f.split('@')[1].split()[0]; d[int(a,16)]=f
for a in sys.argv[1:]:
    print('// =====',d[int(a,16)])
