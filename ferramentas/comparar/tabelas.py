import os,sys
T=os.environ.get('COMPARAR','saida/comparar')
import sys,struct
src=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'dados_base.py')).read().split("tot=0;bad=0")[0]
exec(src)
b=D.b
for i,a in enumerate(oa):
    n,f,l=m[str(a)]
    if n not in by or len(by[n])>1: continue
    if f.startswith(('movie_lib','plib','audio')): continue
    p,sz,t=by[n][0]
    if t in 'bB' or sz<8: continue
    y=mdata(p,sz)
    if not y.strip(b'\0'): continue
    # tamanho util
    best=None
    for d in range(-16,17):
        x=D.data(a+d,sz) if D.off(a+d) else None
        if not x or len(x)<sz: continue
        x=D.data(a+d,sz)
        dif=sum(1 for o in range(0,sz-3,4) if x[o:o+4]!=y[o:o+4])
        if best is None or dif<best[0]: best=(dif,d)
    if best is None: print('SEM',f,l,n,hex(a)); continue
    dif,d=best
    if dif==0: continue
    x=D.data(a+d,sz)
    out=[]
    for o in range(0,sz-3,4):
        u,v=struct.unpack_from('<i',x,o)[0],struct.unpack_from('<i',y,o)[0]
        if u==v: continue
        if 0x410000<u<0x700000 and base<v<base+0x4000000:
            if ostr(u)==mstr(v): continue
            out.append((o//4,ostr(u)[:26],mstr(v)[:26]))
        else: out.append((o//4,u,v))
    if out: print('%s:%d %s %x%+d n=%d dif=%d %s'%(f,l,n,a,d,sz//4,len(out),str(out[:6])[:260]))
