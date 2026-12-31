"""Compara os textos em português com os do jogo em inglês.

Uso: python3 validar.py PASTA_TEXT_ENGLISH PASTA_TEXT_PORTUGUESE
Acusa chave que falta ou sobra, chave {} quebrada, %s e %d diferentes, texto
vazio e caractere que a fonte do jogo não tem.
"""
import re,os,sys,collections
def parse(path):
    """Replica do leitor do motor: chave de 3 campos {}{}{}; erros iguais aos dele."""
    b=open(path,'rb').read(); i=0; out=[]; err=[]
    n=len(b); fields=[]
    while i<n:
        if b[i]==0x7d: err.append(f'chave }} solta no byte {i}'); return out,err
        if b[i]==0x7b:
            j=i+1; f=bytearray()
            while True:
                if j>=n: err.append('EOF dentro de campo'); return out,err
                if b[j]==0x7d: break
                if b[j]==0x7b: err.append(f'chave {{ aninhada no byte {j}')
                if b[j]!=0x0a and b[j]!=0x0d: f.append(b[j])
                j+=1
            fields.append(bytes(f)); i=j+1
            if len(fields)==3: out.append(tuple(fields)); fields=[]
        else: i+=1
    if fields: err.append('campo incompleto no fim')
    return out,err
def tree(root):
    d={}
    for dp,_,fs in os.walk(root):
        for f in fs: d[os.path.relpath(os.path.join(dp,f),root).upper()]=os.path.join(dp,f)
    return d
if __name__=='__main__':
    EN,PT=sys.argv[1],sys.argv[2]; over=sys.argv[3] if len(sys.argv)>3 else None
    e=tree(EN); p=tree(PT)
    if over: e.update(tree(over))
    print('faltam em PT:',sorted(set(e)-set(p))); print('sobram em PT:',sorted(set(p)-set(e)))
    st=collections.Counter(); ph=re.compile(rb'%[-+0-9.]*[a-zA-Z%]')
    chars=collections.Counter()
    for k in sorted(set(e)&set(p)):
        if not k.endswith('.MSG'): 
            chars.update(open(p[k],'rb').read()); continue
        E,ee=parse(e[k]); P,pe=parse(p[k])
        if pe: print('ERRO',k,pe[:3]); st['erro']+=1
        # número repetido: vale o último, como no jogo. "#" na frente não esconde a linha
        dE={int(re.sub(rb'\D',b'',a[0]) or -1):a for a in E}
        dP={int(re.sub(rb'\D',b'',a[0]) or -1):a for a in P}
        m=[x for x in dE if x not in dP]; s=[x for x in dP if x not in dE]
        if m or s: print('CHAVES',k,'faltam',m[:15],'sobram',s[:15]); st['chaves']+=1
        for n in dP:
            t=dP[n][2]; chars.update(t); st['entradas']+=1
            if len(t)>=1020: print('LONGO',k,n,len(t))
            if n in dE:
                if dE[n][1].upper()!=dP[n][1].upper(): print('SOM',k,n,dE[n][1],dP[n][1]); st['som']+=1
                a,b=ph.findall(dE[n][2]),ph.findall(t)
                if a!=b: print('MARCADOR',k,n,a,b,dE[n][2][:70],'|',t[:70].decode('cp1252')); st['marc']+=1
                if t.strip() and t==dE[n][2] and len(re.findall(rb'[A-Za-z]{3,}',t))>2: print('INGLES',k,n,t[:70].decode('cp1252')); st['ingles']+=1
                if dE[n][2].strip() and not t.strip(): print('VAZIO',k,n,dE[n][2][:60]); st['vazio']+=1
    print(dict(st)); hi=''.join(sorted(bytes([c]).decode('cp1252','replace') for c in chars if c>=0x80)); print('nao-ascii usados:',hi)
