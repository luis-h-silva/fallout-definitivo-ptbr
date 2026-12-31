# mapa endereco -> nome (funcoes e variaveis) a partir dos comentarios do motor
import os,sys
T=os.environ.get('COMPARAR','saida/comparar')
import re,glob,json,os
root=T+'/fonte/src'
fun={};var={}
for p in glob.glob(root+'/**/*.cc',recursive=True):
    L=open(p,encoding='latin-1').read().split('\n')
    i=0; pend=[]
    for i,l in enumerate(L):
        m=re.match(r'^\s*//\s*(?:0x)?(0x[0-9A-Fa-f]{6})\s*$',l)
        if not m: continue
        a=int(m.group(1),16)
        j=i+1
        while j<len(L) and re.match(r'^\s*//',L[j]): j+=1
        t=L[j] if j<len(L) else ''
        mf=re.match(r'^(?:static |inline |extern )*[\w:<>\*& ]+?[\s\*&](\w+)\((.*)$',t)
        if mf and not t.strip().endswith(';') and not t.startswith('    '):
            fun[a]=(mf.group(1),os.path.relpath(p,root),j+1)
        else:
            mv=re.match(r'^\s*(?:static |const |unsigned |volatile |extern )*[\w:]+(?: \w+)*?[\s\*&]+(\w+)\s*(\[.*|=.*|;.*)$',t)
            if mv: var[a]=(mv.group(1),os.path.relpath(p,root),j+1)
            elif re.search(r'\(\*(\w+)\)',t): var[a]=(re.search(r'\(\*(\w+)\)',t).group(1),os.path.relpath(p,root),j+1)
            else: pend.append((hex(a),os.path.relpath(p,root),j+1,t.strip()[:80]))
    if pend: print(len(pend),p.split('/')[-1],pend[:3])
for a in [a for a,v in fun.items() if v[0]=='ai_search_inven']: fun[0x4252a8]=fun.pop(a)
json.dump({'fun':fun,'var':var},open(T+'/mapa.json','w'))
print(len(fun),'funcoes',len(var),'variaveis')
