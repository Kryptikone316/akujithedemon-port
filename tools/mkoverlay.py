#!/usr/bin/env python3
"""Build english.ovl from a Japanese and an English (patched) Akuji folder.
usage: mkoverlay.py <jp-dir> <en-dir> <out.ovl>
The overlay holds only the differences: exe code-section bytes, tkNNN.dat texts, and RGB565 pixel
diffs of the graphics the translators redrew. It is applied at run time to the player's own files."""
import os, struct, sys, zlib

def rd(p):
    with open(p, 'rb') as f: return f.read()

def find(d, name):
    for n in os.listdir(d):
        if n.lower() == name.lower(): return os.path.join(d, n)
    raise FileNotFoundError(os.path.join(d, name))

def sections(e):
    pe = struct.unpack_from('<I', e, 0x3c)[0]
    ns = struct.unpack_from('<H', e, pe + 6)[0]; osz = struct.unpack_from('<H', e, pe + 20)[0]
    base = struct.unpack_from('<I', e, pe + 52)[0]; out = []
    for i in range(ns):
        o = pe + 24 + osz + i * 40
        nm = e[o:o + 8].rstrip(b'\0'); vsz, va, rsz, ro = struct.unpack_from('<IIII', e, o + 8)
        out.append((nm, base + va, vsz, ro, rsz))
    return out

def exe_patches(jp, en):
    sec = sections(jp)
    rs = [ro for nm, va, vsz, ro, rsz in sec if nm == b'.rsrc'][0]      # resources (icon/version) differ by a few bytes: not needed
    assert [s_[:4] for s_ in sec[:-1]] == [s_[:4] for s_ in sections(en)[:-1]]
    diff = [i for i in range(1024, rs) if jp[i] != en[i]]
    runs = []
    for i in diff:
        if runs and i - runs[-1][1] <= 8: runs[-1][1] = i + 1
        else: runs.append([i, i + 1])
    out = []
    for a, b in runs:
        for nm, va, vsz, ro, rsz in sec:
            if ro <= a < ro + rsz:
                assert nm == b'CODE' and b <= ro + rsz, (nm, a, b)
                out.append((va + a - ro, jp[a:b], en[a:b])); break
        else: raise SystemExit('diff outside sections at %x' % a)
    return out

def qda(path):
    d = rd(path); ents = {}
    for i in range(64):
        o = 0x100 + i * 0x10c
        if o + 0x10c > len(d): break
        off, size = struct.unpack_from('<II', d, o); nm = d[o + 12:o + 0x10c].split(b'\0')[0].decode('latin1')
        if not nm: break
        ents[nm.lower()] = d[off:off + size]
    return ents

def bmp565(b):
    doff = struct.unpack_from('<I', b, 10)[0]; w, h = struct.unpack_from('<ii', b, 18)
    assert b[28] == 24 and struct.unpack_from('<I', b, 30)[0] == 0
    stride = (w * 3 + 3) & ~3; px = []
    for y in range(h):
        row = b[doff + stride * (h - 1 - y):][:w * 3]
        for x in range(w):
            B, G, R = row[x * 3:x * 3 + 3]; px.append(((R >> 3) << 11) | ((G >> 2) << 5) | (B >> 3))
    return w, h, px

def main(jpd, end, out):
    jx, ex = rd(find(jpd, 'akuji.exe')), rd(find(end, 'akuji.exe'))
    patches = exe_patches(jx, ex)
    o = bytearray(b'AKOV'); o += struct.pack('<II', 1, len(patches))
    for va, a, b in patches: o += struct.pack('<II', va, len(a)) + a + b
    tks = []
    for n in sorted(os.listdir(os.path.join(end, 'data'))):
        if n.islower() and n.startswith('tk') and n.endswith('.dat'):
            e = rd(os.path.join(end, 'data', n)); j = rd(find(os.path.join(jpd, 'data'), n))
            if e != j: tks.append((int(n[2:5]), e))
    o += struct.pack('<I', len(tks))
    for no, e in tks: o += struct.pack('<II', no, len(e)) + e
    qj, qe = qda(find(jpd, 'bmp.qda')), qda(find(end, 'bmp.qda')); imgs = []
    for nm in sorted(qj):
        if nm not in qe: continue
        if qj[nm] == qe[nm]: continue
        w, h, pj = bmp565(qj[nm]); w2, h2, pe = bmp565(qe[nm]); assert (w, h) == (w2, h2), nm
        runs = []
        for i in range(w * h):
            if pj[i] != pe[i]:
                if runs and i == runs[-1][0] + len(runs[-1][1]): runs[-1][1].append(pe[i])
                else: runs.append([i, [pe[i]]])
        if runs: imgs.append((nm, zlib.crc32(struct.pack('<%dH' % len(pj), *pj)), w, h, runs))
    o += struct.pack('<I', len(imgs))
    for nm, crc, w, h, runs in imgs:
        o += nm.encode().ljust(32, b'\0') + struct.pack('<IIII', crc, w, h, len(runs))
        for s, ps in runs: o += struct.pack('<II', s, len(ps)) + struct.pack('<%dH' % len(ps), *ps)
    with open(out, 'wb') as f: f.write(bytes(o))
    print('patches %d (%d bytes), tk %d, images %s -> %s (%d bytes)' % (
        len(patches), sum(len(a) for _, a, _ in patches), len(tks), [i[0] for i in imgs], out, len(o)))

main(*sys.argv[1:4])
