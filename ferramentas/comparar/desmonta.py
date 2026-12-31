import os,sys
T=os.environ.get('COMPARAR','saida/comparar')
import struct,sys
from capstone import *
b=open(os.environ['FALLOUTW'],'rb').read()
pe=struct.unpack_from('<I',b,0x3c)[0]; n=struct.unpack_from('<H',b,pe+6)[0]; os_=struct.unpack_from('<H',b,pe+20)[0]
base=struct.unpack_from('<I',b,pe+24+28)[0]
secs=[]
for i in range(n):
    o=pe+24+os_+40*i; nm=b[o:o+8].strip(b'\0').decode(); vs,va,rs,rp=struct.unpack_from('<4I',b,o+8); secs.append((nm,va+base,vs,rp,rs))
def off(a):
    for nm,va,vs,rp,rs in secs:
        if va<=a<va+max(vs,rs): return rp+a-va
def data(a,n): o=off(a); return b[o:o+n]
if __name__=='__main__':
    a=int(sys.argv[1],16); n=int(sys.argv[2],0)
    md=Cs(CS_ARCH_X86,CS_MODE_32)
    print(secs)
    for i in md.disasm(data(a,n),a): print('%x %s %s'%(i.address,i.mnemonic,i.op_str))
