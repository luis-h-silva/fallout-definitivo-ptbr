import os,sys
T=os.environ.get('COMPARAR','saida/comparar')
import struct
from capstone import *
from capstone.x86 import *
md=Cs(CS_ARCH_X86,CS_MODE_32); md.detail=True
STR={X86_REG_ESP,X86_REG_EBP}
def walk(read,a,isfun,inmem,textlo,texthi,noret=()):
    """percorre o fluxo a partir de a; devolve instrucoes e lacos"""
    ins={}; succ={}; todo=[a]; starts={a}
    while todo:
        p=todo.pop()
        while p not in ins:
            raw=read(p,16)
            try: i=next(md.disasm(raw,p,1))
            except StopIteration: break
            ins[p]=i; g=i.mnemonic; nx=p+i.size; s=[]
            if g=='ret' or g=='hlt' or g=='ud2': succ[p]=[]; break
            if g=='jmp':
                op=i.operands[0]
                if op.type==X86_OP_IMM:
                    if op.imm!=a and isfun(op.imm): succ[p]=[]; break
                    s=[op.imm]
                elif op.type==X86_OP_MEM and op.mem.disp and op.mem.scale==4:
                    t=op.mem.disp&0xffffffff; k=0
                    while k<600:
                        r=read(t+4*k,4)
                        if len(r)<4: break
                        v=struct.unpack('<I',r)[0]
                        if not(textlo<=v<texthi) or abs(v-a)>0x8000: break
                        s.append(v); k+=1
                elif op.type==X86_OP_MEM: s=[]
                succ[p]=s
                for x in s: todo.append(x); starts.add(x)
                break
            if g[0]=='j':
                op=i.operands[0]
                if op.type==X86_OP_IMM:
                    s=[nx,op.imm]
                    if not(isfun(op.imm) and op.imm!=a): todo.append(op.imm); starts.add(op.imm)
                    else: s=[nx]
                else: s=[nx]
            else: s=[nx]
            if g=='call' and i.operands[0].type==X86_OP_IMM and i.operands[0].imm in noret: succ[p]=[]; break
            succ[p]=s; p=nx
    # lacos: cabecas de aresta de retorno em DFS
    color={}; heads=set(); st=[(a,iter(succ.get(a,[])))]; color[a]=1
    while st:
        n,it=st[-1]
        for x in it:
            if x not in ins: continue
            c=color.get(x,0)
            if c==1: heads.add(x)
            elif c==0: color[x]=1; st.append((x,iter(succ.get(x,[])))); break
        else: color[n]=2; st.pop()
    return ins,len(heads)
def feats(ins,loops,a,isfun,dlo,dhi):
    calls=[];refs=[];imm=[];disp=[];cmpi=[];j=0
    for p in sorted(ins):
        i=ins[p]; g=i.mnemonic
        if g=='call':
            op=i.operands[0]; calls.append(op.imm if op.type==X86_OP_IMM else None)
            if op.type==X86_OP_MEM and dlo<=(op.mem.disp&0xffffffff)<dhi: refs.append(op.mem.disp&0xffffffff)
            continue
        if g[0]=='j':
            op=i.operands[0]
            if op.type==X86_OP_IMM:
                if g!='jmp': j+=1
                if isfun(op.imm) and op.imm!=a: calls.append(op.imm)
            continue
        esp=i.operands and i.operands[0].type==X86_OP_REG and i.operands[0].reg==X86_REG_ESP
        for op in i.operands:
            if op.type==X86_OP_IMM:
                v=op.imm&0xffffffff
                if dlo<=v<dhi: refs.append(v)
                elif not esp:
                    if i.operands[0].size==1: v&=0xff
                    elif i.operands[0].size==2: v&=0xffff
                    imm.append(v)
                    if g=='cmp': cmpi.append(v)
            elif op.type==X86_OP_MEM:
                d=op.mem.disp&0xffffffff
                if dlo<=d<dhi: refs.append(d)
                elif op.mem.base not in STR and op.mem.base!=0:
                    if g=='lea': imm.append(d)
                    else: disp.append(d)
    return dict(calls=calls,refs=refs,imm=imm,disp=disp,cmpi=cmpi,jcc=j,loops=loops,n=len(ins))
