# roda a mesma funcao no executavel original e no motor, com os mesmos dados, e compara o que cada uma faz
import os,sys
T=os.environ.get('COMPARAR','saida/comparar')
import json,sys,pickle,re,struct,bisect,random,os,collections,hashlib,subprocess,zlib
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import desmonta as D
from unicorn import *
from unicorn.x86_const import *
import comum as C
from comum import norm
SRC=T+'/fonte/src/'
M=json.load(open(T+'/mapa.json')); fun={int(k):v for k,v in M['fun'].items()}; var={int(k):v for k,v in M['var'].items()}
MAN={0x4252a8:'ai_search_inven',0x4460c0:'gmovie_play',0x446434:'gmovie_has_been_played'}
for a,n in list(fun.items()):
    if n[0]=='ai_search_inven': del fun[a]; fun[0x4252a8]=n
for a,n in MAN.items():
    if a not in fun: fun[a]=(n,'?',0)
# --- motor
b=open(T+'/motor/fallout-ce.exe','rb').read()
pe=struct.unpack_from('<I',b,0x3c)[0]; n_=struct.unpack_from('<H',b,pe+6)[0]; os_=struct.unpack_from('<H',b,pe+20)[0]; base=struct.unpack_from('<I',b,pe+52)[0]
ES=[]
for i in range(n_):
    o=pe+24+os_+40*i; ES.append((b[o:o+8].strip(b'\0').decode('latin1'),)+tuple(struct.unpack_from('<4I',b,o+8)))
ES=[(n,va+base,vs,rp,rs) for n,vs,va,rs,rp in ES]
etext=[s for s in ES if s[0]=='.text'][0]; EDL=min(s[1] for s in ES if s[0] in('.data','.rdata','.bss')); EDH=max(s[1]+s[2] for s in ES if s[0] in('.data','.rdata','.bss'))
syms=[]
for l in subprocess.run(['i686-w64-mingw32-nm','-C',T+'/motor/fallout-ce.exe'],capture_output=True,text=True).stdout.splitlines():
    p=l.split(' ',2)
    if len(p)==3 and p[0]: syms.append((int(p[0],16),p[1],p[2]))
def short(nm):
    nm=nm.replace('(anonymous namespace)::',''); m=re.match(r'^(.*)\)(?: const)?::(\w+)$',nm)
    if m: return m.group(2)
    return re.sub(r'\(.*$','',nm).split('::')[-1]
EF={};ED=[];EN={}
for a,t,s in syms:
    if t in 'tT' and not s.startswith('.'):
        if a not in EF or 'fallout' in s: EF[a]=s
    elif t in 'dDbBrR' and not s.startswith('.'): ED.append((a,short(s)))
ED.sort(); eda=[a for a,_ in ED]
for a,s in EF.items():
    if 'fallout::' in s: EN.setdefault(short(s),[]).append(a)
def params(sig):
    i=sig.index('('); d=0; out=[]; cur=''
    s=sig[i+1:sig.rindex(')')]
    for ch in s:
        if ch in '(<': d+=1
        if ch in ')>': d-=1
        if ch==',' and d==0: out.append(cur.strip()); cur=''
        else: cur+=ch
    if cur.strip() and cur.strip()!='void': out.append(cur.strip())
    return [x.replace('fallout::','') for x in out]
PAR={}
for n,l in EN.items(): PAR[n]=params(EF[l[0]])
# tipo de retorno
RET={}
for a,(n,p,l) in fun.items():
    if l:
        t=open(SRC+p,encoding='latin-1').read().split('\n')[l-1] if False else None
_c={}
def srcl(p):
    if p not in _c: _c[p]=open(SRC+p,encoding='latin-1').read().split('\n')
    return _c[p]
for a,(n,p,l) in fun.items():
    if l:
        t=srcl(p)[l-1]; RET[n]=t[:t.index(n)].replace('static','').replace('inline','').strip()
VDECL={}
for a,(n,p,l) in var.items(): VDECL[n]=srcl(p)[l-1]
va=sorted(var); vcount=collections.Counter(v[0] for v in var.values()); ecount=collections.Counter(n for _,n in ED)
EV={n:a for a,n in ED}
OF=C.O; EFt=C.E
inv={}
for a,v in fun.items(): inv.setdefault(v[0],a)
HEAP=0x20000000; HSZ=0x40000; STK=0x70000000; RETA=0x6f000000; IMP=0x68000000
def h32(*a): return zlib.crc32(repr(a).encode())
class Side:
    def __init__(s,k):
        s.k=k; u=s.u=Uc(UC_ARCH_X86,UC_MODE_32); s.pages=set()
        if k=='O':
            u.mem_map(0x400000,0x300000)
            for nm,v,vs,rp,rs in D.secs:
                if rs and v<0x700000: u.mem_write(v,D.b[rp:rp+rs])
        else:
            end=(max(v+max(vs,rs) for _,v,vs,rp,rs in ES if v<0x980000)+0xfff)&~0xfff; u.mem_map(base,end-base)
            for nm,v,vs,rp,rs in ES:
                if rs and v<0x980000: u.mem_write(v,b[rp:rp+min(rs,vs or rs)])
            # importacoes
            ida=[x for x in ES if x[0]=='.idata'][0]; s.imp={}
            data=b[ida[3]:ida[3]+ida[4]]; k_=0; o=0
            while True:
                ilt,_,_,nm,iat=struct.unpack_from('<5I',data,o); o+=20
                if not nm: break
                j=0
                while True:
                    e=struct.unpack_from('<I',data,(ilt or iat)+base-ida[1]+4*j)[0]
                    if not e: break
                    f='ord' if e>>31 else data[e+base-ida[1]+2:].split(b'\0')[0].decode()
                    ad=IMP+16*k_; s.imp[ad]=f; u.mem_write(iat+base+4*j,struct.pack('<I',ad)); k_+=1; j+=1
            u.mem_map(IMP,0x10000); 
        u.mem_map(HEAP,HSZ); u.mem_map(STK-0x100000,0x101000); u.mem_map(RETA&~0xfff,0x1000)
        s.dlo,s.dhi=(0x4f0000,0x700000) if k=='O' else (EDL,(EDH+0xfff)&~0xfff)
        if k=='O': u.mem_protect(0x410000,0xd0000,UC_PROT_READ|UC_PROT_EXEC)
        else: u.mem_protect(etext[1]&~0xfff,((etext[2]+0xfff)&~0xfff),UC_PROT_READ|UC_PROT_EXEC)
        s.limpo=bytes(u.mem_read(s.dlo,s.dhi-s.dlo)); s.dpg=set(); s.ctx=u.context_save()
        u.hook_add(UC_HOOK_MEM_WRITE,s.wd,None,s.dlo,s.dhi-1); u.hook_add(UC_HOOK_MEM_WRITE_PROT,s.prot)
        u.hook_add(UC_HOOK_BLOCK,s.block); u.hook_add(UC_HOOK_MEM_UNMAPPED,s.unm); u.hook_add(UC_HOOK_MEM_WRITE,s.wr,None,HEAP,HEAP+HSZ-1)
    def unm(s,u,acc,ad,sz,val,ud):
        pg=ad&~0xfff
        if acc==UC_MEM_FETCH_UNMAPPED or len(s.pages)>40: s.err='salto %x'%ad; return False
        try: u.mem_map(pg,0x1000)
        except UcError: return False
        s.pages.add(pg); u.mem_write(pg,s.run.fill(pg,0x1000)); return True
    def prot(s,u,acc,ad,sz,val,ud): s.err='grava codigo'; return False
    def wd(s,u,acc,ad,sz,val,ud): s.dpg.add(ad>>12); s.dpg.add((ad+sz-1)>>12); s.gd.update(range(ad,ad+sz))
    def reset(s):
        u=s.u; u.context_restore(s.ctx)
        for p in s.dpg:
            a=p<<12; o=a-s.dlo; 
            if 0<=o<len(s.limpo): u.mem_write(a,s.limpo[o:o+0x1000])
        s.dpg=set()
    def wr(s,u,acc,ad,sz,val,ud):
        for i in range(sz): s.dirty.add(ad+i)
    def r32(s,a):
        try: return struct.unpack('<I',s.u.mem_read(a,4))[0]
        except UcError: return 0
    def cstr(s,a,m=200):
        try: x=bytes(s.u.mem_read(a,m))
        except UcError:
            try: x=bytes(s.u.mem_read(a,8))
            except UcError: return None
        x=x.split(b'\0')[0]; return x
    def nval(s,v,ty=''):
        """valor comparavel entre os dois lados"""
        v&=0xffffffff
        if ty=='bool': return int((v&0xff)!=0) if s.k=='M' else int(v!=0)
        if ty in('unsigned char','char'): return v&0xff
        if ty in('short','unsigned short'): return v&0xffff
        if STK-0x100000<=v<=STK+0x1000: return 'S'
        if s.k=='O' and (0x410000<=v<0x660000+0x60000):
            if v in fun: return 'f:'+norm(fun[v][0])
            if v>=0x4f0000:
                if '*' in ty and 'char' in ty:
                    x=s.cstr(v)
                    if x and all(31<c<128 or c in(9,10,13) for c in x): return 's:'+x.decode().lower().replace('\\','/')
                i=bisect.bisect_right(va,v)-1; return 'g:%s+%d'%(var[va[i]][0],v-va[i])
        if s.k=='M':
            if etext[1]<=v<etext[1]+etext[2] and v in EF: return 'f:'+norm(short(EF[v]))
            if EDL<=v<EDH:
                if '*' in ty and 'char' in ty:
                    x=s.cstr(v)
                    if x and all(31<c<128 or c in(9,10,13) for c in x): return 's:'+x.decode().lower().replace('\\','/')
                i=bisect.bisect_right(eda,v)-1; return 'g:%s+%d'%(ED[i][1],v-ED[i][0])
        return v
    def ret(s,val,pop=0):
        u=s.u; sp=u.reg_read(UC_X86_REG_ESP); ra=s.r32(sp)
        if val is not None: u.reg_write(UC_X86_REG_EAX,val&0xffffffff)
        u.reg_write(UC_X86_REG_ESP,sp+4+pop); u.reg_write(UC_X86_REG_EIP,ra)
    def args(s,n):
        u=s.u; sp=u.reg_read(UC_X86_REG_ESP)
        if s.k=='M': return [s.r32(sp+4+4*i) for i in range(n)]
        r=[u.reg_read(x) for x in(UC_X86_REG_EAX,UC_X86_REG_EDX,UC_X86_REG_EBX,UC_X86_REG_ECX)][:n]
        return r+[s.r32(sp+4+4*i) for i in range(n-4)]
    def mock(s,n):
        R=s.run; u=s.u
        if n.startswith('programStack'):
            sp=u.reg_read(UC_X86_REG_ESP)
            if 'Pop' in n:
                k=len(R.pops); x=h32(R.seed,'pop',k); kind=n[15:]
                if kind=='Pointer': v=R.ptr(x) if x%10 else 0; t=0xC001
                elif kind=='String': v=HEAP+0x100*(x%0x3f0)+0x10; t=0x9801
                else: v=R.num(x) if x%3 else (x>>4)%60; t=0xC001
                if kind=='Value':
                    q=x%4
                    if q==0: v=R.ptr(x>>2)
                R.pops.append((t,v&0xffffffff))
                if kind=='Value': u.reg_write(UC_X86_REG_EDX,v&0xffffffff); s.ret(t); return
                s.ret(v); return
            s.log.append(('push',s.nval(s.r32(sp+8),'char*' if 'String' in n else ('*' if 'Pointer' in n else 'int')))); s.ret(0); return
        if n=='interpretError' : s.log.append(('erro',)); s.done=True; s.fim=True; u.emu_stop(); return
        if n=='dbg_error': s.log.append(('dbg',)); s.ret(0,0); return
        if n=='interpretAddString': s.ret(s.args(2)[1]); return
        if n=='interpretGetString': s.ret(s.args(3)[2]); return
        P=PAR.get(n,[]); var_='...' in P; P=[p for p in P if p!='...']
        a=s.args(len(P)) if not(var_ and s.k=='O') else [s.r32(s.u.reg_read(UC_X86_REG_ESP)+4+4*i) for i in range(len(P))]
        pop=4*max(0,len(P)-4) if s.k=='O' and not var_ else 0
        R=s.run
        if n in('debug_printf','process_bk','renderPresent','GNWSystemError') or n.startswith('db_'): s.ret(0,pop); return
        nl=[s.nval(v,p) for v,p in zip(a,P)]
        if n=='tile_num': nl=nl[:3]
        if n in('mem_malloc','mem_realloc','mymalloc','myrealloc','mem_free','myfree'): nl=[]
        s.log.append((norm(n),tuple(nl)))
        if len(s.log)>=R.maxlog: s.done=True; s.u.emu_stop(); return
        k=len(s.log)
        # saidas por ponteiro
        for i,(v,p) in enumerate(zip(a,P)):
            if v<0x1000 or 'const' in p: continue
            if p.endswith('**') or p.endswith('**&'): 
                val=R.ptr(h32(R.seed,'pp',n,a[0] if n in('proto_ptr','scr_ptr') and nl[0]!='S' else k)); s.w32(v,val)
            elif p in('int*','unsigned int*','bool*'): s.w32(v,R.num(h32(R.seed,'pi',n,k,i)))
            elif p=='Rect*' and nl[i]=='S':
                for q in range(4): s.w32(v+4*q,R.num(h32(R.seed,'rc',n,k,i,q)))
            elif p=='MessageListItem*':
                s.w32(v+8,R.ptr(h32(R.seed,'txt',k)))
        t=RET.get(n,'int')
        if t=='void': val=0
        else:
            x=h32(R.seed,'ret',n,k)
            if n=='proto_ptr': val=0
            elif n in('mem_malloc','mem_realloc','mymalloc','myrealloc'): val=R.ptr(x)
            elif n=='obj_create_list': val=x%4
            elif n in('message_search','message_load','message_init'): val=1 if x%8 else 0
            elif n=='roll_random' and 0<=C.sg(a[1])-C.sg(a[0])<100000: val=C.sg(a[0])+x%(C.sg(a[1])-C.sg(a[0])+1)
            elif n in FAIXA: val=FAIXA[n][0]+x%(FAIXA[n][1]-FAIXA[n][0]+1)
            elif n in('item_w_anim','item_w_anim_weap'): val=ANIMS[x%len(ANIMS)]
            elif n in('stat_level','stat_get_base','skill_level','stat_get_bonus') : val=[1,3,5,8,10,40,75,120][x%8] if n!='stat_get_bonus' else x%5-2
            elif t=='bool' or (t=='int' and re.match(r'(critter_is_|is_|obj_is_|art_exists|isPartyMember|combat_is_|perk_can)',n)): val=x&1
            elif '*' in t: val=0 if x%5==0 else R.ptr(x)
            else: val=R.num(x)
        s.ret(val,pop)
    def w32(s,a,v):
        try: s.u.mem_write(a,struct.pack('<I',v&0xffffffff))
        except UcError: return
        if s.dlo<=a<s.dhi: s.dpg.add(a>>12); s.gd.update(range(a,a+4))
        if HEAP<=a<HEAP+HSZ: s.dirty.update(range(a,a+4))
    def block(s,u,ad,sz,ud):
        s.nb+=1
        if s.nb>s.run.maxb: s.done=True; s.over=True; u.emu_stop(); return
        if ad==RETA: s.done=True; s.fim=True; u.emu_stop(); return
        if s.k=='O':
            v=fun.get(ad)
            if v and ad!=s.run.oa:
                if norm(v[0]) in s.run.em: s.mock(v[0])
                return
            if ad in LIBO: LIBO[ad](s)
        else:
            if ad in s.imp: s.lib(s.imp[ad]); return
            n=EF.get(ad)
            if n and ad!=s.run.ea:
                if 'fallout::' in n and not n.startswith('std::'):
                    q=short(n)
                    if norm(q) in s.run.om: s.mock(q)
                elif n.lstrip('_') in LIBM or n in('_snprintf','_vsnprintf'): s.lib(n.lstrip('_'))
    def lib(s,n):
        a=[s.r32(s.u.reg_read(UC_X86_REG_ESP)+4+4*i) for i in range(4)]; u=s.u
        try:
            if n in('memset',): u.mem_write(a[0],bytes([a[1]&255])*min(a[2],0x10000)); s.mk(a[0],a[2]); s.ret(a[0]); return
            if n in('memcpy','memmove'): u.mem_write(a[0],bytes(u.mem_read(a[1],min(a[2],0x10000)))); s.mk(a[0],a[2]); s.ret(a[0]); return
            if n=='strlen': s.ret(len(s.cstr(a[0],4000) or b'')); return
            if n=='strcpy': x=(s.cstr(a[1],4000) or b'')+b'\0'; u.mem_write(a[0],x); s.mk(a[0],len(x)); s.ret(a[0]); return
            if n in('strcmp','stricmp','_stricmp'):
                x,y=s.cstr(a[0]),s.cstr(a[1])
                if n!='strcmp': x,y=(x or b'').lower(),(y or b'').lower()
                s.ret((x>y)-(x<y)); return
        except UcError: pass
        s.ret(0)
    def mk(s,a,n):
        if s.dlo<=a<s.dhi: s.gd.update(range(a,min(a+n,s.dhi))); s.dpg.update(range(a>>12,((min(a+n,s.dhi))>>12)+1))
        if HEAP<=a<HEAP+HSZ: s.dirty.update(range(a,min(a+n,HEAP+HSZ)))
def zero(s): s.ret(0)
def o_popS(s):
    R=s.run; k=s.kp; t=R.pops[k][0] if k<len(R.pops) else 0xC001; s.ret(t)
def o_popL(s):
    R=s.run; k=s.kp; s.kp+=1; s.ret(R.pops[k][1] if k<len(R.pops) else 0)
def o_pushL(s):
    v=s.u.reg_read(UC_X86_REG_EDX); s.log.append(('push',s.nval(v,'char*'))); s.ret(0)
LIBO={0x45b870:o_popS,0x45b880:o_popL,0x45b85c:o_pushL,0x45b848:zero,0x4d260b:zero,0x4d25e0:zero,0x4d263b:zero}
LIBM={'memset','memcpy','memmove','strlen','strcpy','strcmp','stricmp','snprintf','vsnprintf','printf','sprintf','strcat','rand','srand','free','malloc','qsort','exit','abort'}
class Run: pass
FAIXA={'item_w_subtype':(0,4),'item_w_damage_type':(0,6),'item_w_crit_fail':(-1,6),'item_get_type':(0,6),'critter_kill_count_type':(0,15),'critter_body_type':(0,2),'roll_check':(0,3),'skill_result':(0,3),'stat_result':(0,3),'tile_dir':(0,5),'tile_num':(0,39999),'tile_num_in_direction':(0,39999),'tile_num_beyond':(0,39999),'obj_dist':(0,30),'tile_dist':(0,30),'game_time':(0,5000000),'get_time':(0,100000),'elapsed_time':(0,3000),'item_w_skill':(0,5),'item_w_anim_code':(0,10),'item_w_perk':(-1,60),'trait_level':(0,1),'perk_level':(0,3),'game_time_hour':(0,2359),'item_w_rounds':(0,12),'item_w_curr_ammo':(0,40),'map_get_index_number':(0,65),'xlate_mapidx_to_town':(0,12),'critter_get_hits':(-5,60),'combat_check_bad_shot':(0,7),'partyMemberAdd':(-1,0),'item_total_weight':(0,250),'item_weight':(0,20),'item_size':(0,20),'item_c_curr_size':(0,60),'item_c_max_size':(0,60),'reaction_to_level':(0,4),'mouse_get_buttons':(0,64)}
ANIMS=[41,42,45,46,47,18,20,21,16,17,0]
NOMEARG={'hitMode':(0,7),'hit_mode':(0,7),'hitLocation':(0,8),'hit_location':(0,8),'elevation':(0,2),'elev':(0,2),'rotation':(0,5),'skill':(0,17),'stat':(0,37),'perk':(0,60),'trait':(0,15),'tile':(0,39999),'damageType':(0,6),'damage_type':(0,6),'action':(0,26),'quantity':(0,5),'anim':(0,64),'slot':(0,9),'level':(0,10),'pid':(0,300),'town':(0,11),'map':(0,65)}
def nomes(n):
    a=inv[n]; p,l=fun[a][1],fun[a][2]; t=srcl(p)[l-1]; t=t[t.index('(')+1:t.rindex(')')] if ')' in t else ''
    return [re.sub(r'.*[ \*&]','',x.strip()) for x in t.split(',')] if '(*' not in t else []
SEED=[0]
REAL={'item_w_skill_level','item_hit_with','item_w_primary_mp_cost','item_w_secondary_mp_cost','item_w_max_ammo','item_m_dec_charges','item_m_curr_charges','isInCombat','critter_get_hits','item_m_set_charges','is_pc_flag','ai_cap','pid_to_gvar'}
def molda(tipo,ad,g):
    '''campos com valores que existem no jogo'''
    w=lambda o,v: g.append((ad+o,v&0xffffffff))
    r=lambda o,k: h32('m',ad,o,SEED[0])%k
    o1=lambda o: HEAP+0x100*(h32('p',ad,o,g[0][1] if g else 0)%0x3f0)
    if tipo=='Attack*':
        w(4,r(4,8)); w(0xc,r(12,9)); w(0x10,r(16,40)); w(0x28,r(40,9)); w(0x3c,r(60,4))
        w(0x14,[0,0x100,0x200,0x300,0x80,0x100000,0x200000,0x400000,0x80000,0x8000][r(20,10)]); w(0x30,[0,1,2,0x80,0x3c,0x8000,0x81][r(48,7)])
        w(0x2c,r(44,60)); w(0x18,r(24,12))

def clos(n,E,stop,d=6,seen=None):
    seen=set() if seen is None else seen
    if n in seen or d<0 or n not in E: return set()
    seen.add(n); r=set()
    for x in E[n][0]['calls']:
        if not x: continue
        r.add(norm(x))
        if norm(x) not in stop: r|=clos(x,E,stop,d-1,seen)
    return r
OBN={fun[a][0]:[dict(calls=[fun[c][0] for c in f['calls'] if c in fun])] for a,f in OF.items() if a in fun}
A=None
def test(n,seeds=60,verbose=0,maxlog=40,maxb=4000,only=None):
    global A
    if A is None: A=(Side('O'),Side('M')); 
    SO,SM=A
    oa=inv[n]; ea=EN[n][0]; f=OF.get(oa) ; e=EFt[n][0]
    if f is None: return None
    ec=clos(n,EFt,set())
    def exp(stop):
        r=set(); st=[n]; seen=set()
        while st:
            q=st.pop()
            if q in seen or q not in OBN: continue
            seen.add(q)
            for x in OBN[q][0]['calls']:
                r.add(norm(x))
                if norm(x) not in stop: st.append(x)
        return r
    S=set(ec)-{norm(n)}-REAL
    od=exp(S); S=od&S; om=S|{norm(x) for x in ('programStackPopInteger','programStackPopPointer','programStackPopString','programStackPopFloat','programStackPopValue','programStackPushInteger','programStackPushPointer','programStackPushString','programStackPushFloat','programStackPushValue','interpretError','dbg_error','interpretAddString','interpretGetString')}; em=om
    # constantes
    cs={C.sg(v) for v in f['cmpi']+e['cmpi'] if abs(C.sg(v))<0x8000000}|{0,1,2,3,-1}
    pool=[]
    for c in cs: pool+=[c,c,c-1,c+1]
    pool+=[0,1,1,2,5,10,50,100]
    gv=[]
    for r in f['refs']:
        i=bisect.bisect_right(va,r)-1
        if i>=0: gv.append(var[va[i]][0])
    seen=set(); st=[n]; 
    while st:
        q=st.pop()
        if q in seen or q not in EFt: continue
        seen.add(q); gv+=[x[0] for x in EFt[q][0]['refs'] if x]
        st+= [x for x in EFt[q][0]['calls'] if x and norm(x) not in om]
    gl=[]
    for g in dict.fromkeys(gv):
        if vcount[g]!=1 or ecount[g]!=1 or 'const' in VDECL[g]: continue
        a=[k for k,v in var.items() if v[0]==g][0]; i=va.index(a); j=bisect.bisect_left(eda,EV[g]); sz=min((va[i+1] if i+1<len(va) else a+4)-a,(eda[j+1] if j+1<len(eda) else EV[g]+4)-EV[g],256)
        arr='[' in VDECL[g]
        ini=a<0x541000
        if arr and ini: continue
        if 'char' in VDECL[g] and '*' not in VDECL[g]: continue
        if '(*' in VDECL[g]: continue
        gl.append((g,a,EV[g],sz if arr else 4))
    res=[]
    for seed in range(seeds):
        if only is not None and seed!=only: continue
        SEED[0]=seed; R=Run(); R.seed=(n,seed); R.pops=[];  R.maxlog=maxlog; R.maxb=maxb; R.oa=oa; R.ea=ea; R.em=em; R.om=om
        R.ptr=lambda x: HEAP+0x100*(x%((HSZ>>8)-8))
        R.num=lambda x: pool[x%len(pool)]
        def word(ad,seed=R.seed):
            x=zlib.crc32(b'%d %d'%(ad,seed[1]),zlib.crc32(seed[0].encode())); y=x>>16; m=x%20
            if m<9: return R.ptr(y)
            return R.num(y)&0xffffffff
        def fill(ad,sz): return b''.join(struct.pack('<I',word(ad+i)) for i in range(0,sz,4))
        R.fill=fill; hp=fill(HEAP,HSZ) if False else None
        if seed==0 or not hasattr(test,'hc') or test.hc[0]!=(n,seed):
            hp=fill(HEAP,HSZ)
        P=PAR[n]; av=[]; NA=nomes(n) if n in inv else []
        for i,p in enumerate(P):
            x=h32(R.seed,'arg',i)
            if p.endswith('*') or p.endswith('&'): av.append(R.ptr(x) or HEAP+0x200)
            elif '(*)' in p: av.append(HEAP+0x40)
            elif p=='bool': av.append(x&1)
            elif p in('unsigned char',): av.append(R.num(x)&0xff)
            elif i<len(NA) and NA[i] in NOMEARG and x%16: q=NOMEARG[NA[i]]; av.append((q[0]+x%(q[1]-q[0]+1))&0xffffffff)
            else: av.append(R.num(x)&0xffffffff)
        gvals={}
        for g,a,ea_,sz in gl:
            isp='*' in VDECL[g]
            if re.search(r'\bbool\b',VDECL[g]): gvals[g]=struct.pack('<I',h32(R.seed,'g',g)&1)[:sz]; continue
            gvals[g]=b''.join(struct.pack('<I',(R.ptr(h32(R.seed,'g',g,q)) if isp else word(h32('gl',g)+4*q))&0xffffffff) for q in range((sz+3)//4))[:sz]
        # personagem na memoria comum
        for s,ad in((SM,ea),(SO,oa)):
            u=s.u; s.run=R; s.reset(); s.gd=set(); s.log=[]; s.dirty=set(); s.nb=0; s.kp=0; s.done=s.fim=s.over=False; s.err=None
            for pg in s.pages:
                u.mem_unmap(pg,0x1000)
            s.pages=set()
            u.mem_write(HEAP,hp)
            for i,p in enumerate(P):
                if p in('Attack*',) and av[i]:
                    g=[]; molda(p,av[i],g)
                    for q,v in g: u.mem_write(q,struct.pack('<I',(v^(seed*0)) ))
            u.mem_write(STK-0x2000,b'\0'*0x2000)
            u.mem_write(av[0]+(0x80 if s.k=='O' else 0x7c),struct.pack('<I',h32(R.seed,'fl')&0x40))
            for g,a,ea_,sz in gl:
                q=a if s.k=='O' else ea_; u.mem_write(q,gvals[g]); s.dpg.add(q>>12); s.dpg.add((q+sz)>>12)
            sp=STK-0x800
            if s.k=='O':
                for r,v in zip((UC_X86_REG_EAX,UC_X86_REG_EDX,UC_X86_REG_EBX,UC_X86_REG_ECX),av+[0]*4): u.reg_write(r,v)
                ex=av[4:]
            else: ex=av
            u.mem_write(sp,struct.pack('<%dI'%(1+len(ex)),RETA,*ex)); u.reg_write(UC_X86_REG_ESP,sp)
            for r in(UC_X86_REG_EBP,UC_X86_REG_ESI,UC_X86_REG_EDI): u.reg_write(r,0)
            u.reg_write(UC_X86_REG_EFLAGS,0x202)
            pc=ad
            for _ in range(400):
                try: u.emu_start(pc,RETA); 
                except UcError as x: s.err=s.err or str(x); break
                pc=u.reg_read(UC_X86_REG_EIP)
                if s.done or pc==RETA: s.fim=s.fim or pc==RETA; break
            s.rv=u.reg_read(UC_X86_REG_EAX)
        d=None; k=min(len(SO.log),len(SM.log))
        for i in range(k):
            if SO.log[i]!=SM.log[i]: d=('chamada %d'%i,SO.log[i],SM.log[i]); break
        else:
            if SO.err or SM.err: d=('erro',SO.err,SM.err) if bool(SO.err)!=bool(SM.err) else None
            elif SO.over or SM.over: d=None
            elif len(SO.log)!=len(SM.log): d=('chamada %d'%k,SO.log[k] if len(SO.log)>k else 'fim',SM.log[k] if len(SM.log)>k else 'fim')
            elif SO.fim and SM.fim:
                t=RET.get(n,'void')
                if t!='void' and SO.nval(SO.rv,t)!=SM.nval(SM.rv,t): d=('retorno',SO.nval(SO.rv,t),SM.nval(SM.rv,t))
                else:
                    f1,f2=SO.r32(av[0]+0x80),SM.r32(av[0]+0x7c)
                    if f1!=f2: d=('flags',f1,f2)
                    for x in sorted(SO.dirty|SM.dirty):
                        p=x&~3
                        if d or av[0]<=p<av[0]+0x90: continue
                        o,m=SO.nval(SO.r32(p),'*'),SM.nval(SM.r32(p),'*')
                        if o!=m and not(isinstance(o,str) and isinstance(m,str) and o[0]==m[0]=='S'): d=('memoria +%x (obj %x)'%(p&0xff,p&~0xff),o,m); break
                    if not d:
                        for g,a,ea_,sz in gl:
                            for q in range(0,sz,4):
                                if not any((a+q+z) in SO.gd or (ea_+q+z) in SM.gd for z in range(4)): continue
                                ty='bool' if re.search(r'\bbool\b',VDECL[g]) else '*'; o,m=SO.nval(SO.r32(a+q),ty),SM.nval(SM.r32(ea_+q),ty)
                                if o!=m: d=('var %s+%d'%(g,q),o,m); break
                            if d: break
        if verbose:
            print('seed',seed,'args',[hex(x) for x in av],'blocos',SO.nb,SM.nb,'logs',len(SO.log),len(SM.log),'erro',SO.err,SM.err,'dif',d)
            if verbose>1:
                for i in range(max(len(SO.log),len(SM.log))): print('   ',SO.log[i] if i<len(SO.log) else '-','||',SM.log[i] if i<len(SM.log) else '-')
        res.append((seed,d,len(SO.log),SO.fim and SM.fim))
    return res
if __name__=='__main__':
    if sys.argv[1]=='-v':
        r=test(sys.argv[2],int(sys.argv[3]) if len(sys.argv)>3 else 60,2 if len(sys.argv)>4 else 1,only=int(sys.argv[4]) if len(sys.argv)>4 else None)
    else:
        pre=sys.argv[2:]; seeds=int(sys.argv[1]); tot=0
        for a in sorted(fun,key=lambda a:(fun[a][1],fun[a][2])):
            n,p,l=fun[a]
            if not l or not any(p.startswith(x) or n==x for x in pre): continue
            if not n.startswith('op_') or n not in EN or C.dup[n]>1 or len(EN[n])>1 or n not in EFt or a not in OF or OF[a]['n']<4: continue
            try: r=test(n,seeds)
            except Exception as x: print('%s:%d %s :: FALHA %r'%(p,l,n,x)); continue
            if not r: continue
            bad=[x for x in r if x[1]]; fim=sum(x[3] for x in r)
            if bad:
                tot+=1; c=collections.Counter(re.sub(r'\d+','#',x[1][0])+' '+str(x[1][1])[:60]+' / '+str(x[1][2])[:60] for x in bad)
                print('%s:%d %s :: %d/%d (fim %d) seed %d %s'%(p,l,n,len(bad),len(r),fim,bad[0][0],'  ||  '.join('%dx %s'%(v,k) for k,v in c.most_common(3)))); sys.stdout.flush()
        print('TOTAL',tot)
