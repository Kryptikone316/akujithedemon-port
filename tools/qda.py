#!/usr/bin/env python3
"""Extract a QDA0 archive (bmp.qda): qda.py <bmp.qda> <outdir>"""
import struct,sys,os
d=open(sys.argv[1],'rb').read(); out=sys.argv[2]; os.makedirs(out,exist_ok=True)
assert d[4:8]==b'QDA0'
for i in range(256):
    o=0x100+i*0x10c
    if o+0x10c>len(d): break
    off,size,_=struct.unpack('<III',d[o:o+12]); name=d[o+12:o+12+0x100].split(b'\0')[0].decode('latin1')
    if not name or off+size>len(d): break
    open(os.path.join(out,name.lower()),'wb').write(d[off:off+size])
    print(name,size)
