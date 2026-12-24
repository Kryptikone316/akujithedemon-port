#!/usr/bin/env python3
"""refdiff.py <stage> <shot a|b|c> <engine frame> <out.png>: Wine shot | engine frame | difference (red), 2x. Env REFMODE=door for door shots."""
import sys, os, subprocess, tempfile, shutil
import numpy as np
from PIL import Image
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
st, shot, fr, out = int(sys.argv[1]), sys.argv[2], int(sys.argv[3]), sys.argv[4]
door = os.environ.get('REFMODE') == 'door'
lst = {int(l.split()[0]): list(map(int, l.split()[1:5])) for l in open(root + '/wine/refsaves/' + ('doors.txt' if door else 'list.txt'))}
x, y, cx, cy = lst[st]
tmp = tempfile.mkdtemp()
env = dict(os.environ, AKUJI_GAME='1', AKUJI_STAGE=str(st), AKUJI_PX=str(x), AKUJI_PY=str(y), AKUJI_CAMX=str(cx), AKUJI_CAMY=str(cy), AKUJI_SHOTLIST=str(fr), AKUJI_SHOTDIR=tmp)
if door: env['AKUJI_KEYS'] = '120:4,124:0'
subprocess.run([root + '/akuji_test', root + '/wine/jp', str(fr + 2), '/dev/null'], env=env, stderr=subprocess.DEVNULL, stdout=subprocess.DEVNULL)
w = Image.open(f'{root}/wine/shots/ref{"d" if door else ""}{st:02d}/{shot}.png').convert('RGB')
m = Image.open(f'{tmp}/f{fr:05d}.ppm').convert('RGB')
q = lambda im: (lambda a: (a[..., 0] >> 3) << 11 | (a[..., 1] >> 2) << 5 | (a[..., 2] >> 3))(np.asarray(im).astype(np.int32))
d = (q(w) != q(m))
dm = np.zeros((240, 320, 3), np.uint8); dm[d] = (255, 0, 0)
ys, xs = np.nonzero(d); print('diff', int(d.sum()), 'bbox', (xs.min(), ys.min(), xs.max(), ys.max()) if len(xs) else None)
W = Image.new('RGB', (960, 240)); W.paste(w, (0, 0)); W.paste(m, (320, 0)); W.paste(Image.fromarray(dm), (640, 0))
W.resize((1920, 480), Image.NEAREST).save(out); shutil.rmtree(tmp)
