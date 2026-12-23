#!/usr/bin/env python3
"""xref.py <asm> <string-listing-line-prefix-offset hex> : show asm lines referencing the Delphi literal at file offset"""
import sys
asm=open(sys.argv[1]).read().split('\n')
for off in sys.argv[2:]:
    va=int(off,16)+8+0x400c00
    pat='0x%x'%va
    for i,l in enumerate(asm):
        if l.endswith(pat) or (pat+']') in l or (pat+',') in l: print(off,i+1,l.strip())
