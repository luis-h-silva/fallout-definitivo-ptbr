import os,sys
T=os.environ.get('COMPARAR','saida/comparar')
import json,pickle,bisect,sys,collections,re
M=json.load(open(T+'/mapa.json'))
fun={int(k):v for k,v in M['fun'].items()}; var={int(k):v for k,v in M['var'].items()}
O=pickle.load(open(T+'/orig.pkl','rb')); E=pickle.load(open(T+'/motor.pkl','rb'))
va=sorted(var); dup=collections.Counter(v[0] for v in fun.values())
varnames={v[0] for v in var.values()}
def norm(n):
    n=re.sub(r'^db_(fread|fwrite)(Int32|UInt32|Int|Long|Float|UInt|Bool|Int16|Short)(Count|List)?$',lambda m:'db_'+m.group(1)+'X'+('C' if m.group(3) else ''),n)
    n=re.sub(r'^db_(fread|fwrite)(Byte|UInt8|Int8)(Count|List)?$',lambda m:'db_'+m.group(1)+'B',n)
    return n
IGN={'debug_printf','GNWSystemError','mem_malloc','mem_free','mem_realloc','renderPresent','process_bk'}
def ovars(f):
    ex=set(); near=set()
    for r in f['refs']:
        if r in var: ex.add(var[r][0])
        else:
            i=bisect.bisect_right(va,r)-1
            if i>=0: near.add(var[va[i]][0])
    return ex,near
def eg(n): return E.get(n,[None])[0]
def closure(n,stop,depth=5,seen=None):
    seen=seen if seen is not None else set()
    r=dict(v=set(),c=set(),imm=set(),disp=set(),loops=0,jcc=0)
    if n in seen or depth<0: return r
    seen.add(n); f=eg(n)
    if not f: return r
    r['v']={x[0] for x in f['refs'] if x}; r['c']={x for x in f['calls'] if x}; r['imm']=set(f['imm']);r['disp']=set(f['disp']);r['loops']=f['loops'];r['jcc']=f['jcc']
    for x in list(r['c']):
        if norm(x) in stop or x==n: continue
        q=closure(x,stop,depth-1,seen)
        for k in('v','c','imm','disp'): r[k]|=q[k]
        r['loops']+=q['loops']; r['jcc']+=q['jcc']
    return r
def sg(v): return v-(1<<32) if v>=1<<31 else v
if __name__=='__main__':
    only=[x for x in sys.argv[1:]]
    rows=[]
    for a,f in sorted(O.items()):
        n,p,l=fun[a]
        if only and not any(p.startswith(x) or n==x for x in only): continue
        if n not in E: continue
        if dup[n]>1 or len(E[n])>1: rows.append((p,l,n,'AMBIGUA')); continue
        ex,near=ovars(f)
        oc={norm(fun[c][0]) for c in f['calls'] if c in fun}
        q=closure(n,oc); ec={norm(x) for x in q['c']}
        mv=sorted(x for x in ex if x not in q['v'])
        mc=sorted(x for x in oc if x not in ec and x!=n and x not in IGN)
        ei={sg(v) for v in q['imm']|q['disp']}; 
        mi=sorted({sg(v) for v in f['cmpi']+f['imm'] if not(-2<=sg(v)<=2) and not any(sg(v)+k in ei for k in(-1,0,1)) and -sg(v) not in ei and abs(sg(v))<0x10000000 and not 0x410000<=v<0x4e0000})
        md_=sorted({sg(v) for v in f['disp'] if sg(v) not in ei and 0<sg(v)<0x400})
        lp=f['loops']-q['loops']
        s=[]
        if mv: s.append('VAR '+','.join(mv))
        if mc: s.append('CHAMA '+','.join(mc))
        if mi: s.append('NUM '+','.join(map(str,mi)))
        if md_: s.append('CAMPO '+','.join(hex(x) for x in md_))
        if lp>0: s.append('LACOS +%d'%lp)
        if s: rows.append((p,l,n,' | '.join(s)))
    for r in rows: print('%s:%d %s :: %s'%r)
    print(len(rows),'de',len(O))
