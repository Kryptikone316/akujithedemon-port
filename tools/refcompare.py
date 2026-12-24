#!/usr/bin/env python3
"""refcompare.py <stage...>: compare Wine reference shots (wine/shots/refNN/{a,b,c}.png, made by wine/refshots.sh from wine/refsaves/sNN.dat)
with frames of this engine started from the same save. For each Wine shot the best matching engine frame and its number of differing pixels
(RGB565 values) are printed. Run with ~/venvs/pydev/bin/python -I."""
import sys, os, subprocess, glob, shutil, tempfile
import numpy as np
from PIL import Image
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
mode = os.environ.get('REFMODE', 'ref')          # ref: Continue from sNN.dat, idle;  door: Continue from dNN.dat, press UP at the door (shots refdNN)
lst = {int(l.split()[0]): list(map(int, l.split()[1:5])) for l in open(root + '/wine/refsaves/' + ('doors.txt' if mode == 'door' else 'list.txt'))}
def q(img):
    a = np.asarray(img.convert('RGB')).astype(np.int32)
    return (a[..., 0] >> 3) << 11 | (a[..., 1] >> 2) << 5 | (a[..., 2] >> 3)
def ppm(p):
    d = open(p, 'rb').read(); parts = d.split(b'\n', 3)
    w, h = map(int, parts[1].split()); a = np.frombuffer(parts[3], np.uint8).reshape(h, w, 3).astype(np.int32)
    return (a[..., 0] >> 3) << 11 | (a[..., 1] >> 2) << 5 | (a[..., 2] >> 3)
FR = list(range(20, 560))
for st in map(int, sys.argv[1:]):
    wd = f'{root}/wine/shots/ref{"d" if mode == "door" else ""}{st:02d}'
    if not os.path.exists(wd + ('/b.png' if mode == 'door' else '/c.png')): print(st, 'no wine shots'); continue
    x, y, cx, cy = lst[st]
    tmp = tempfile.mkdtemp(dir=os.environ.get('TMPDIR', '/tmp'))
    env = dict(os.environ, AKUJI_GAME='1', AKUJI_STAGE=str(st), AKUJI_PX=str(x), AKUJI_PY=str(y), AKUJI_CAMX=str(cx), AKUJI_CAMY=str(cy),
               AKUJI_SHOTLIST=','.join(map(str, FR)), AKUJI_SHOTDIR=tmp)
    if mode == 'door': env['AKUJI_KEYS'] = '120:4,124:0'
    subprocess.run([root + '/akuji_test', root + '/wine/jp', str(FR[-1] + 2), '/dev/null'], env=env, stderr=subprocess.DEVNULL, stdout=subprocess.DEVNULL)
    mine = {f: ppm(f'{tmp}/f{f:05d}.ppm') for f in FR if os.path.exists(f'{tmp}/f{f:05d}.ppm')}
    res = []
    for n in ('ab' if mode == 'door' else 'abc'):
        w = q(Image.open(f'{wd}/{n}.png'))
        best = min(((int((m != w).sum()), f) for f, m in mine.items()))
        res.append(best)
    print(f'stage {st:2d}: ' + '  '.join(f'{n}: frame {f} diff {d}' for n, (d, f) in zip('abc', res)), flush=True)
    shutil.rmtree(tmp)
