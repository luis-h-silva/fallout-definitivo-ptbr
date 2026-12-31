# compara as tabelas de dados iniciais: executavel original x motor
import os,sys
T=os.environ.get('COMPARAR','saida/comparar')
import sys,json,re,struct,subprocess
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import desmonta as D
import pefile
m=json.load(open(T+'/mapa.json'))['var']
exe=T+'/motor/fallout-ce.exe'
import glob
exe=glob.glob(T+'/motor/*.exe')[0]
pe=pefile.PE(exe); base=pe.OPTIONAL_HEADER.ImageBase
def mdata(a,n):
    try: return pe.get_data(a-base,n)
    except Exception: return b''
syms={}
out=subprocess.run(['i686-w64-mingw32-nm','-n','-C',exe],capture_output=True,text=True).stdout.split('\n')
L=[]
for l in out:
    p=l.split(' ',2)
    if len(p)==3 and p[0] and p[1] in 'dDrRbB': L.append((int(p[0],16),p[1],re.sub(r'^.*::','',p[2])))
by={}
for i,(a,t,n) in enumerate(L):
    e=next((x[0] for x in L[i+1:] if x[0]>a),a+4)
    by.setdefault(n,[]).append((a,e-a,t))
oa=sorted(int(k) for k in m)
def ostr(a):
    s=D.data(a,60) or b''
    return s.split(b'\0')[0]
def mstr(a):
    s=mdata(a,60) or b''
    return s.split(b'\0')[0]
tot=0;bad=0
for i,a in enumerate(oa):
    n,f,l=m[str(a)]
    if n not in by: continue
    if len(by[n])>1: continue
    b,sz,t=by[n][0]
    nx=next((x for x in oa[i+1:] if x>a),a+4)
    k=min(sz,nx-a)
    try: x=D.data(a,k)
    except Exception: x=None
    y=mdata(b,k)
    if t in 'bB': y=b'\0'*k
    if not x or not y: continue
    k=min(len(x),len(y)); tot+=1
    if x[:k]==y[:k]: continue
    dif=[]
    for o in range(0,k-3,4):
        p,q=struct.unpack_from('<i',x,o)[0],struct.unpack_from('<i',y,o)[0]
        if p==q: continue
        if 0x410000<p<0x700000 and base<q<base+0x4000000:
            if ostr(p)==mstr(q): continue
            dif.append((o//4,ostr(p)[:30],mstr(q)[:30]))
        else: dif.append((o//4,p,q))
    if k<4 and x[:k]!=y[:k]: dif.append((0,x[:k],y[:k]))
    if dif:
        bad+=1; print('%-46s %x n=%d dif=%d %s'%(f+':'+str(l)+' '+n,a,k//4,len(dif),str(dif[:4])[:230]))
print(tot,'tabelas',bad,'diferentes')
