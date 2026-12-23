#!/usr/bin/env python3
"""mkseeds.py <lo> <hi> <out> : function-start seeds for Ghidra (call targets + immediates after ret/jmp + raw '55 8b ec' prologues)"""
import re,sys
lo,hi=int(sys.argv[1],16),int(sys.argv[2],16)
exe=open('wine/en/akuji.exe','rb').read()
off=lambda va: va-0x401000+0x400
addrs=[];ops=[]
for l in open('re/akuji.asm'):
    m=re.match(r'\s*([0-9a-f]+):\t(.*)',l)
    if m:
        a=int(m.group(1),16)
        if lo-0x1000<=a<=hi+0x1000: addrs.append(a); ops.append(m.group(2).strip())
pos={a:i for i,a in enumerate(addrs)}
cand=set()
for o in ops:
    m=re.match(r'call\s+0x([0-9a-f]+)$',o)
    if m: cand.add(int(m.group(1),16))
    if o.startswith(('mov','push','lea')):
        for m in re.finditer(r'0x(4[0-9a-f]{5})\b',o): cand.add(int(m.group(1),16))
pad=re.compile(r'(mov\s+eax,eax|nop|lea\s+esi,\[esi\]|lea\s+esi,\[esi\+0x0\]|xchg\s+ax,ax|int3|add\s+BYTE PTR \[eax\],al)')
seeds=set()
for a in cand:
    if not(lo<=a<hi) or a not in pos: continue
    j=pos[a]-1
    while j>=0 and pad.match(ops[j]): j-=1
    if j>=0 and ops[j].startswith(('ret','jmp')): seeds.add(a)
for m in re.finditer(rb'\x55\x8b\xec',exe[off(lo):off(hi)]):
    va=lo+m.start()
    if exe[off(va)-1] in (0xc3,0x00,0x90,0xc0,0x8b,0x8d,0x5d,0xcc): seeds.add(va)
open(sys.argv[3],'w').write('\n'.join('0x%x'%a for a in sorted(seeds)))
print(len(seeds))
