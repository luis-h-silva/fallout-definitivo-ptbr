"""Gera a tabela dos rótulos que são parte das imagens da interface.

python rotulos.py INTRFACE-do-jogo INTRFACE-do-mod fontes COLOR.PAL hdlabels_data.h

fontes: label.ttf (League Gothic, wdth 88), cond.ttf (Barlow Condensed Bold),
text.ttf (Barlow SemiBold) e wide.ttf (Saira, wdth 125, wght 680).

O hd/ajuda.json, com os textos da tela de ajuda, vem do ../arte_ajuda.py.
"""
import json,os,struct,sys
import numpy as np
from PIL import ImageFont
from scipy import ndimage as nd

if len(sys.argv)!=6: sys.exit(__doc__)
JOGO,MOD,FONTES,PALETA,SAIDA=sys.argv[1:]
def fonte(n): return os.path.join(FONTES,n)
PAL=np.frombuffer(open(PALETA,'rb').read()[:768],np.uint8).reshape(256,3).astype(int).copy()
_ruim=(PAL>63).any(1); PAL*=4; PAL[_ruim]=0

# Cada rótulo: texto, área na imagem, tipo de cor e, se preciso, (esquerda, largura) e (topo, base).
G,W,R,Y,B,K='gold','white','red','yellow','blue','switch'
def dn(ids): return ids
S={}
def add(name,num,*labels): S[name]=(num,labels)
def iface(dx): return [('INV',(214+dx,43,240+dx,57),G),('PV',(479+dx,26,503+dx,38),G),('CA',(476+dx,62,503+dx,75),G),('MAPA',(527+dx,42,566+dx,55),G),('FIC',(530+dx,61,562+dx,73),G),('PIP',(530+dx,79,562+dx,92),G,(536+dx,21),(81,91)),('SKILLDEX',(560+dx,13,622+dx,21),B)]
add('IFACE',16,*iface(0)); add('HR_IFACE_800',1000,*iface(160))
for n,i,t in (('MAPUP',13,'MAPA'),('MAPDN',10,'MAPA'),('CHAUP',57,'FIC'),('CHADN',56,'FIC'),('PIPUP',59,'PIP'),('PIPDN',58,'PIP')): add(n,i,(t,(3,2,38,16),G,*([(10,21),(4,14)] if t=='PIP' else [])))
add('INVBUTUP',47,('INV',(3,3,29,18),G)); add('INVBUTDN',46,('INV',(3,3,29,18),G))
add('PIP',127,('STATUS',(70,339,140,356),G),('AUTOMAPAS',(69,392,166,409),G),('ARQUIVOS',(69,419,166,437),G,(70,92),(421,434)),('FECHAR',(68,446,134,464),G))
ed=[(t,(3,50+33*i-13,50,50+33*i+13),G) for i,t in enumerate(('FOR','PER','RES','CAR','INT','AGI','SOR'))]
add('EDTRCRTE',169,*ed); add('EDTREDT',177,*ed)
add('PICKCHAR',174,('ESCOLHER',(118,316,268,342),G,(121,145),(320,338)),('SELEÇÃO DE PERSONAGEM',(58,340,573,396),G,(62,506),(352,384)),('EDITAR',(472,312,570,336),G,(476,89),(317,335)),('CRIAR PERSONAGEM',(112,420,366,446),G,(115,247),(424,442)),('VOLTAR',(493,417,573,443),G,(496,77),(423,441)))
add('REVIEW',102,('PRONTO',(508,402,584,436),G),('MANTENHA LIVRE',(502,291,583,307),G))
add('WMAPBOX',136,('CIDADE',(538,429,600,446),G),('MUNDO',(538,446,600,463),G))
add('WMAPLABS',137,*[(t,(1,18*i+1,81,18*i+17),B) for i,t in enumerate(('REFÚGIO 13','REFÚGIO 15','SHADY SANDS','JUNKTOWN','INVASORES','NECRÓPOLIS','O HUB','IRMANDADE','BASE MILITAR','O GLOW','BONEYARD','CATEDRAL'))])
add('MOVEMULT',305,('PRONTO',(44,126,99,146),G),('CANCELAR',(164,124,246,147),G))
add('LOOT',114,('PRONTO',(214,326,284,347),G))
add('INVBOX',48,('ARMADURA',(162,157,230,175),G),('ITEM 1',(148,259,198,276),G),('ITEM 2',(290,259,345,276),G,(296,46),(262,274)),('PRONTO',(362,326,431,348),G))
add('ABOUT',112,('NEGOCIAR',(566,17,630,33),G),('FALAR',(574,67,632,89),G))
add('BARTER',111,('OFERTA',(20,138,76,156),G),('FALAR',(566,138,616,156),G))
add('DI_TALK',99,('REVISAR',(9,127,70,147),G),('NEGOCIAR',(566,15,630,33),G),('ME FALE',(566,68,632,87),G),('SOBRE',(571,88,629,106),G))
add('DI_DONE1',91,('PRONTO',(7,8,82,36),G)); add('DI_DONE2',92,('PRONTO',(7,8,82,36),G))
add('ENDCMBTU',107,('COMB',(0,3,38,19),G,(2,33))); add('ENDCMBTD',108,('COMB',(0,3,38,19),G,(2,33)))
add('ENDTURNU',105,('TURNO',(0,3,38,19),G,(2,33))); add('ENDTURND',106,('TURNO',(0,3,38,19),G,(2,33)))
for n,i,t in (('BURST',40,'RAJADA'),('KICK',41,'CHUTE'),('PUNCH',42,'SOCO'),('SINGLE',43,'TIRO'),('SWING',44,'GOLPE'),('THRUST',45,'ESTOCADA'),('THROW',117,'LANÇAR'),('UNARMED',287,'DESARMADO'),('RELOAD',291,'RECARGA'),('USET',292,'USAR'),('USEON',294,'USAR EM'),('MVEPNT',289,'PA')): add(n,i,(t,None,G))
add('MVENUM',290,*[(str(d),(10*d,0,10*d+9,12),'num',(10*d+(2 if d==1 else 0),4 if d==1 else 8),(1,11)) for d in range(10)])
add('NUMBERS',82,*[(str(d),(120*s+9*d,1,120*s+9*d+9,16),k,(120*s+9*d+(3 if d==1 else 1),3 if d==1 else 7),(3,13)) for s,k in enumerate((W,Y,R)) for d in range(10)])
add('BIGNUM',170,*[(str(d),(168*s+14*d+3,1,168*s+14*d+14,23),k,(168*s+14*d+(6 if d==1 else 5),5 if d==1 else 8),(3,19)) for s,k in enumerate((W,R)) for d in range(10)])
add('MONTHS',129,*[(t,(1,15*i+1,28,15*i+14),W) for i,t in enumerate('JAN FEV MAR ABR MAI JUN JUL AGO SET OUT NOV DEZ'.split())])
add('AUTOMAP',171,('SCANNER',(128,453,202,469),G),('CANCELAR',(297,453,358,469),G,(297,64)),('MÁX',(481,326,496,340),K,(480,17),(328,338)))
# A alavanca cobre um pedaço do LO, então o texto novo fica um pouco mais baixo.
add('AUTOUP',172,('MÍN',(22,39,40,51),K,(23,17),(43,53))); add('AUTODWN',173,('MÍN',(22,43,40,51),K,(23,17),(43,53)))
add('CALLED',118,('CANCELAR',(187,268,252,284),G,(189,66),(271,282)))
add('USE',113,('CANCELAR',(154,327,231,346),G,(155,72)))
def metric(rgb,kind):
    r,g,b=rgb[...,0],rgb[...,1],rgb[...,2]
    if kind in(G,Y): m=(r+g)/2-b; m[(r-g)>70]=0; return m
    if kind==K: return np.maximum(np.maximum(r,g),b)
    if kind==W: return np.minimum(np.minimum(r,g),b)
    if kind==B: return r+0
    return r-np.maximum(g,b) if kind==R else r
TH={'num':0,K:84,G:42,Y:26,W:60,R:26,B:84}
def process(a,lab):
    text,rect,kind=lab[:3]; H,Wd=a.shape
    if rect is None: rect=(0,0,Wd,H)
    x0,y0,x1,y1=rect; x1=min(x1,Wd); y1=min(y1,H)
    m=metric(PAL[a[y0:y1,x0:x1]],kind)
    t=TH[kind]; ink=m>t
    if rect==(0,0,Wd,H) or kind=='num': ink=a[y0:y1,x0:x1]!=0
    if text=='CANCELAR' and H in(309,376): ink=m>27
    # tira pontos soltos
    l,n=nd.label(ink,np.ones((3,3)))
    if n>1:
        sz=nd.sum(ink,l,range(1,n+1)); 
        topo=min(np.where(l==i+1)[0].min() for i,s in enumerate(sz) if s>=4) if (sz>=4).any() else 0
        for i,s in enumerate(sz):
            # Acento pequeno, logo acima das letras, fica.
            acento=s>=2 and any(c in text for c in 'ÇÃÓÚÉ') and topo-4<=np.where(l==i+1)[0].max()<topo
            if s<4 and not acento: ink[l==i+1]=False
    rows=ink.sum(1); thr=max(rows.max()*0.28,2); good=np.where(rows>=thr)[0]
    runs=np.split(good,np.where(np.diff(good)>1)[0]+1); run=max(runs,key=len)
    if not any(c in text for c in 'ÇÃÓÚÉ') or 'NECR' in text: run=np.arange(good[0],good[-1]+1)
    top,bot=run[0]+y0,run[-1]+1+y0
    cols=np.where(ink[run[0]:run[-1]+1].any(0))[0]; left,right=cols[0]+x0,cols[-1]+1+x0
    mask=np.zeros_like(a,bool); mask[y0:y1,x0:x1]=ink
    big=nd.binary_dilation(mask,np.ones((3,3)),iterations=2 if kind==B and text!='SKILLDEX' else 1); lim=np.zeros_like(mask); lim[max(y0-1,0):y1+1,max(x0-1,0):x1+(0 if kind=='num' else 1)]=True; big&=lim
    ys,xs=np.where(big); box=(xs.min(),ys.min(),xs.max()+1,ys.max()+1)
    if len(lab)>3: left,right=lab[3][0],lab[3][0]+lab[3][1]
    if len(lab)>4: run=(lab[4][0]-y0,lab[4][1]-1-y0); top,bot=lab[4]
    return dict(text=text,kind=kind,box=box,mask=big,top=int(top),bottom=int(bot),left=int(left),width=int(right-left))
def load(n):
    p=os.path.join(MOD,n+'.FRM'); p=p if os.path.exists(p) else os.path.join(JOGO,n+'.FRM')
    b=open(p,'rb').read(); w,h=struct.unpack('>HH',b[0x3e:0x42])
    return np.frombuffer(b[0x4a:0x4a+w*h],np.uint8).reshape(h,w).copy()
# Ficam à direita de um botão: encolhem sem sair do lado dele.
ESQUERDA=('ESCOLHER','EDITAR','CRIAR PERSONAGEM','VOLTAR','STATUS','AUTOMAPAS','ARQUIVOS','FECHAR','CIDADE','MUNDO')
def emit(out):
    F={110:ImageFont.truetype(fonte('label.ttf'),400),111:ImageFont.truetype(fonte('cond.ttf'),400),112:ImageFont.truetype(fonte('text.ttf'),400),100:ImageFont.truetype(fonte('wide.ttf'),400)}
    def natural(f,t,cap):
        b=f.getbbox(t,anchor='ls'); h=-f.getbbox('H',anchor='ls')[1]; return (b[2]-b[0])*cap/h
    COL={'num':(28<<10)|(25<<5)|7,K:(28<<10)|(25<<5)|7,G:(28<<10)|(25<<5)|7,W:(28<<10)|(28<<5)|27,Y:(28<<10)|(25<<5)|5,R:(29<<10)|(3<<5)|3,B:(27<<10)|(28<<5)|30}
    bits=[]; lines=[]
    for n,(num,labels) in S.items():
        a=load(n)
        for l in labels:
            r=process(a,l); x0,y0,x1,y1=r['box']; m=r['mask'][y0:y1,x0:x1]
            cap=r['bottom']-r['top']; t=r['text']
            if n in('NUMBERS','BIGNUM','MVENUM'): font=113 if n!='NUMBERS' else 114
            else:
                font=min((111,112,100,110),key=lambda f:abs(np.log(r['width']/natural(F[f],t,cap)))+(0.12 if f in(100,110) else 0))
                if t=='SKILLDEX': font=100
                if cap<=11: font={111:115,112:116,100:117,110:110}[font]
                elif n.startswith('EDTR'): font=120
                elif cap>=18: font={111:118,112:119}[font]
            if n=='PICKCHAR' and t[0]!='S': font=119
            align=0 if font in(113,114) else 3 if font==120 else 2 if t in ESQUERDA or (n,t)==('MOVEMULT','CANCELAR') else 1
            if align:
                # Largura natural da letra, sem passar da original.
                w=min(int(round(natural(F[{113:111,114:112,115:111,116:112,117:100,118:111,119:112,120:111}.get(font,font)],t,cap)*1.03)),r['width'])
                r['left']+={1:(r['width']-w)//2,2:0,3:r['width']-w}[align]; r['width']=w
            h=2166136261
            for y in range(y0,y1):
                for x in range(x0,x1): h=((h^(int(a[y,x]!=0) if m[y-y0,x-x0] or 59<=a[y,x]<=65 or 80<=a[y,x]<=82 else int(a[y,x])))*16777619)&0xffffffff
            off=len(bits); fl=m.ravel().astype(np.uint8); by=np.packbits(fl); bits.extend(int(v) for v in by)
            tt=''.join(c if ord(c)<128 else '\\%03o'%c.encode('cp1252')[0] for c in t)
            lines.append('    { %d, "%s", %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, 0x%08X, %d }, // %s'%(num,tt,x0,y0,x1-x0,y1-y0,r['left'],r['width'],r['top'],r['bottom'],font,align,COL[r['kind']],1 if r['kind'] in(G,K,'num') else 0,h,off,n))
            print(n,t,'cap',cap,'w',r['width'],'font',font,'align',align)
    # Tela de ajuda: tem paleta própria, a cor já é o número dela (0x8000).
    ajuda=json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'ajuda.json')))
    a=load('HELPSCRN')
    for r in ajuda['rotulos']:
        x0,y0,x1,y1=r['caixa']; by=bytes.fromhex(r['mascara'])
        m=np.unpackbits(np.frombuffer(by,np.uint8))[:(x1-x0)*(y1-y0)].reshape(y1-y0,x1-x0)
        h=2166136261
        for y in range(y0,y1):
            for x in range(x0,x1): h=((h^(int(a[y,x]!=0) if m[y-y0,x-x0] or 59<=a[y,x]<=65 or 80<=a[y,x]<=82 else int(a[y,x])))*16777619)&0xffffffff
        off=len(bits); bits.extend(by)
        tt=''.join(c if ord(c)<128 else '\\%03o""'%c.encode('cp1252')[0] for c in r['texto']).replace('??','?\\?')
        lines.append('    { %d, "%s", %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, 0x%08X, %d }, // %s'%(297,tt,x0,y0,x1-x0,y1-y0,r['esquerda'],r['largura'],r['topo'],r['base'],121,r['lado'],0x8000|ajuda['cor'],1,h,off,'HELPSCRN'))
    o='#ifndef FALLOUT_GAME_HDLABELS_DATA_H_\n#define FALLOUT_GAME_HDLABELS_DATA_H_\n\nnamespace fallout {\n\n// Made by `ferramentas/hd/rotulos.py`.\n//\n// Only positions and shapes of the letters, there are no pictures here.\nstatic const HdLabel kHdLabels[] = {\n    // picture, text, area (x, y, width, height), text (left, width, top, bottom), font, align, color, outline, checksum, mask\n'
    o+='\n'.join(lines)+'\n};\n\nstatic const unsigned char kHdLabelMasks[] = {\n'
    for i in range(0,len(bits),20): o+='    '+' '.join('0x%02X,'%b for b in bits[i:i+20])+'\n'
    o+='};\n\n} // namespace fallout\n\n#endif /* FALLOUT_GAME_HDLABELS_DATA_H_ */\n'
    open(out,'w').write(o); print(len(lines),'rotulos',len(bits),'bytes')

emit(SAIDA)
