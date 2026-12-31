import os,sys
T=os.environ.get('COMPARAR','saida/comparar')
import json,sys,pickle
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import desmonta as D, cfg
M=json.load(open(T+'/mapa.json')); fun={int(k):v for k,v in M['fun'].items()}
lo,hi=0x410000,0x410000+854528
def read(a,n):
    try: return D.data(a,n)
    except TypeError: return b''
isf=lambda x:x in fun
out={}
for a in fun:
    if not lo<=a<hi: continue
    ins,l=cfg.walk(read,a,isf,None,lo,hi)
    out[a]=cfg.feats(ins,l,a,isf,0x4f0000,0x6c0000)
pickle.dump(out,open(T+'/orig.pkl','wb')); print(len(out))
