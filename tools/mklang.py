#!/usr/bin/env python3
"""Build lang/<code>.txt packs from tools/trans/<code>.tsv (page-level translations).
tsv:  [ui] section: "English key<TAB>translation";  [pages] section: "English page (normalised)<TAB>translation".
Missing translations are reported; the English text is then used."""
import sys,os,re
sys.path.insert(0,os.path.dirname(__file__))
from pages import parse,split_pages,norm
FIX={'\x83Z\x81[\x83u\x82\xb5\x82\xdc\x82\xb7\x82\xa9\x81H':'Save your game?','\x83Z\x81[\x83u\x8a\xae\x97\xb9\x82\xb5\x82\xdc\x82\xb5\x82\xbd\x81B':'Save Complete.','Î Labyrinth exit.':'↑ Labyrinth exit.'}
def read_keys():
    keys={}
    for l in open('tools/trans/keys.txt',encoding='utf-8'):
        l=l.rstrip('\n')
        if '\t' in l: k,v=l.split('\t',1); keys[k]=v
    return keys
def read_tsv(p):
    keys=read_keys(); ui={};pg={}
    for l in open(p,encoding='utf-8'):
        l=l.rstrip('\n')
        if not l or l.startswith('#'): continue
        if '\t' not in l: print('bad line',p,l); continue
        k,v=l.split('\t',1); k=k.strip(); v=v.strip()
        if k not in keys: print('unknown key',p,k); continue
        (ui if k[0]=='U' else pg)[keys[k]]=v
    for k,v in keys.items():
        if k[0]=='U' and v not in ui: print('MISSING ui',p,k,v)
    return ui,pg
def build(code):
    if code=='en':
        ui={};pg={v:v for k,v in read_keys().items() if k[0]=='P'}; onlyfix=True
    else: ui,pg=read_tsv(f'tools/trans/{code}.tsv'); onlyfix=False
    miss=0
    out=[f'@code {code}']
    out.append('# Unofficial translation, not reviewed by a native speaker. Corrections welcome.' if code!='en' else '# English text fixes')
    out.append('[ui]')
    for k,v in ui.items(): out.append(f'{k} = {v}')
    cur=None
    for s,i,t in parse('lang/en.tk.txt'):
        pages=split_pages(t); res=''
        if onlyfix and not any(norm(x) in FIX for x,_ in pages): continue
        for txt,term in pages:
            key=norm(txt)
            key=FIX.get(key,key)
            if key in pg: tr=pg[key]
            else:
                tr=key; miss+=1; print('MISSING',code,repr(key))
            res+=tr+('\\'+term if term else '')
        if s!=cur: out.append(f'[tk{s:03d}]'); cur=s
        out.append(f'{i} = {res}')
    open(f'lang/{code}.txt','w',encoding='utf-8').write('\n'.join(out)+'\n')
    print(code,'built; missing',miss)
if __name__=='__main__':
    for c in sys.argv[1:]: build(c)
