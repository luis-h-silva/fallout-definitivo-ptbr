import os,sys
T=os.environ.get('COMPARAR','saida/comparar')
import json,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import desmonta as D,cfg,bisect
M=json.load(open(T+'/mapa.json')); fun={int(k):v for k,v in M['fun'].items()}; var={int(k):v for k,v in M['var'].items()}
va=sorted(var); lo,hi=0x410000,0x410000+854528
def read(a,n):
    try: return D.data(a,n)
    except TypeError: return b''
def nome(v):
    v&=0xffffffff
    if v in fun: return fun[v][0]
    if 0x4f0000<=v<0x6c0000:
        s=D.data(v,40)
        if s and all(32<=c<127 or c in(10,13) for c in s[:3]) and b'\0' in s: return repr(s.split(b'\0')[0].decode('latin1'))
        i=bisect.bisect_right(va,v)-1
        return '%s+%x'%(var[va[i]][0],v-va[i]) if v!=va[i] else var[v][0]
    return None
def show(a):
    ins,l=cfg.walk(read,a,lambda x:x in fun,None,lo,hi)
    tg={o.imm for i in ins.values() if i.mnemonic[0]=='j' for o in i.operands if o.type==2}
    for p in sorted(ins):
        i=ins[p]; c=''
        for o in i.operands:
            v=o.imm if o.type==2 else o.mem.disp if o.type==3 else None
            if v is not None:
                n=nome(v)
                if n: c+=' ; '+n
        print('%s%x %s %s%s'%('>' if p in tg else ' ',p,i.mnemonic,i.op_str.replace('dword ptr ','').replace('byte ptr ','b'),c))
for x in sys.argv[1:]:
    a=int(x,16) if x.startswith('0x') else [k for k,v in fun.items() if v[0]==x][0]
    print('=====',x,hex(a)); show(a)
