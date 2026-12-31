import os,sys
T=os.environ.get('COMPARAR','saida/comparar')
import subprocess,struct,bisect,pickle,re,sys,json
from capstone import *
from capstone.x86 import *
exe=sys.argv[1] if len(sys.argv)>1 else T+'/motor/fallout-ce.exe'
b=open(exe,'rb').read()
pe=struct.unpack_from('<I',b,0x3c)[0]; n=struct.unpack_from('<H',b,pe+6)[0]; os_=struct.unpack_from('<H',b,pe+20)[0]
base=struct.unpack_from('<I',b,pe+24+28)[0]
secs=[]
for i in range(n):
    o=pe+24+os_+40*i; nm=b[o:o+8].strip(b'\0').decode('latin1'); vs,va,rs,rp=struct.unpack_from('<4I',b,o+8); secs.append((nm,va+base,vs,rp,rs))
syms=[]
for l in subprocess.run(['i686-w64-mingw32-nm','-C',exe],capture_output=True,text=True).stdout.splitlines():
    p=l.split(' ',2)
    if len(p)<3 or not p[0]: continue
    syms.append((int(p[0],16),p[1],p[2]))
def short(nm):
    nm=re.sub(r'\(anonymous namespace\)::','',nm)
    # variavel estatica de funcao: funcao(...)::nome
    m=re.match(r'^(.*)\)(?: const)?::(\w+)$',nm)
    if m: return m.group(2)
    nm=re.sub(r'\(.*$','',nm)
    return nm.split('::')[-1].lstrip('_') if not nm.startswith('_ZL') else nm
Tx=sorted({(a,s) for a,t,s in syms if t in 'tT' and not s.startswith('.')})
Dt=sorted({(a,s) for a,t,s in syms if t in 'dDbBrR' and not s.startswith('.')})
ta=[a for a,_ in Tx]; da=[a for a,_ in Dt]
text=[s for s in secs if s[0]=='.text'][0]
dlo=min(s[1] for s in secs if s[0] in('.data','.rdata','.bss')); dhi=max(s[1]+s[2] for s in secs if s[0] in('.data','.rdata','.bss'))
def dn(a):
    i=bisect.bisect_right(da,a)-1
    if i<0: return None
    return short(Dt[i][1]),a-Dt[i][0]
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import cfg
names={}
for a,s_ in Tx: names.setdefault(a,s_)
def read(a,n):
    for nm,va,vs,rp,rs in secs:
        if va<=a<va+rs: return b[rp+a-va:rp+a-va+n]
    return b''
isf=lambda x:x in names
out={}
for a,s_ in names.items():
    if 'fallout' not in s_: continue
    ins,l=cfg.walk(read,a,isf,None,text[1],text[1]+text[4])
    f=cfg.feats(ins,l,a,isf,dlo,dhi)
    f['full']=s_; f['refs']=[dn(r) for r in f['refs']]; f['calls']=[short(names.get(c,'?')) if c else None for c in f['calls']]
    out.setdefault(short(s_),[]).append(f)
pickle.dump(out,open(T+'/motor.pkl','wb')); print(len(out),'funcoes do motor')
