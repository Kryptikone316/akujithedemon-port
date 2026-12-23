#!/usr/bin/env python3
"""Subset Noto Sans CJK (SIL OFL 1.1) to the letters the port can show in Chinese and in Japanese.
  mkcjkfont.py <NotoSansCJK-Regular.ttc> <out dir> [<original game folder>]
zh_CN.ttf : every letter of lang/zh_CN.txt and the language names (Simplified glyph forms, face 'SC')
ja.ttf    : every letter of the player's own Japanese text (read from the original game folder; only the *set of letters* is
            used to cut the font down, no text is kept), plus lang/ja.txt and the language names (Japanese forms, face 'JP')
Needs fontTools:  ~/venvs/fonttools/bin/python"""
import sys,os,glob,re,struct
from fontTools.ttLib import TTCollection
from fontTools import subset
ttc,out=sys.argv[1],sys.argv[2]; game=sys.argv[3] if len(sys.argv)>3 else None
os.makedirs(out,exist_ok=True)
NAMES='简体中文日本語'
def chars_of(path):
    return set(open(path,encoding='utf-8').read())
def face(want):
    c=TTCollection(ttc)
    for f in c.fonts:
        n=f['name'].getDebugName(1)
        if n.endswith(' '+want): return f
    raise SystemExit('face '+want+' not found')
def cut(want,chars,dest):
    f=face(want)
    opt=subset.Options(); opt.layout_features=['*']; opt.name_IDs=['*']; opt.notdef_outline=True; opt.hinting=False; opt.desubroutinize=True
    s=subset.Subsetter(opt); s.populate(text=''.join(sorted(chars))+' '); s.subset(f)
    f.flavor=None; f.save(dest); print(dest,os.path.getsize(dest),'bytes',len(chars),'letters')
ch=chars_of('lang/zh_CN.txt')|set(NAMES)
cut('CJK SC',{c for c in ch if ord(c)>0x7f},os.path.join(out,'zh_CN.ttf'))
jc=chars_of('lang/ja.txt')|set(NAMES)
if game:
    def sj(b):
        try: return b.decode('cp932')
        except Exception: return b.decode('cp932','ignore')
    for p in glob.glob(os.path.join(game,'data','tk*.dat'))+glob.glob(os.path.join(game,'data','*','tk*.dat')): jc|=set(sj(open(p,'rb').read()))
    d=open(os.path.join(game,'akuji.exe'),'rb').read()
    for m in re.finditer(rb'\xff\xff\xff\xff(.{4})', d, re.S):          # the program's string constants: refcount -1, length, text, NUL
        n=struct.unpack('<I',m.group(1))[0]; t=d[m.end():m.end()+n]
        if 0<n<200 and d[m.end()+n:m.end()+n+1]==b'\0':
            try: jc|=set(t.decode('cp932'))
            except Exception: pass
    jc|=set(chr(c) for c in range(0x3041,0x30ff))      # all kana
else: print('(no game folder: Japanese font only has the names and the ja pack)')
cut('CJK JP',{c for c in jc if ord(c)>0x7f},os.path.join(out,'ja.ttf'))
