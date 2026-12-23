import re,sys,collections
def parse(path):
    cur=None; out=[]
    for l in open(path,encoding='utf-8'):
        l=l.rstrip('\n')
        m=re.match(r'\[tk(\d+)\]',l)
        if m: cur=int(m[1]); continue
        if ' = ' not in l: continue
        i,t=l.split(' = ',1); out.append((cur,int(i),t))
    return out
def split_pages(t):
    # returns list of (text, terminator) ; terminator in k,e,w or ''
    parts=re.split(r'(\\[kew])',t)
    pages=[];i=0
    while i<len(parts):
        txt=parts[i]; term=''
        if i+1<len(parts): term=parts[i+1][1]
        pages.append((txt,term)); i+=2
    if pages and pages[-1][0].strip()=='' and pages[-1][1]=='': pages.pop()
    return pages
def norm(p):
    p=p.replace('\\n',' ')
    return re.sub(r'\s+',' ',p).strip()
if __name__=='__main__':
    u=collections.OrderedDict()
    for s,i,t in parse('lang/en.tk.txt'):
        for p,term in split_pages(t):
            u.setdefault(norm(p),0); u[norm(p)]+=1
    print(len(u))
    for k,v in u.items(): print(v,'|',k)
