# Rede pequena que imita o modelo grande nos vídeos e telas do jogo.
# treino.py exemplos passos saida.pt [continuar.pt]
import torch,torch.nn as nn,torch.nn.functional as F,numpy as np,cv2,glob,time,sys,os,random
torch.set_num_threads(2); torch.manual_seed(0); random.seed(0)
C=int(os.environ.get('C',24)); N=int(os.environ.get('N',5)); LR=float(os.environ.get('LR',1.6e-3))
PAD=N+2
class Conv(nn.Module):
    # convolução 3x3 treinada com mais parâmetros e reduzida a uma só no uso
    def __init__(s,i,o,m=96,res=False):
        super().__init__(); s.a=nn.Parameter(torch.empty(m,i,3,3)); s.b=nn.Parameter(torch.empty(o,m)); s.d=nn.Parameter(torch.empty(o,i,3,3)); s.bias=nn.Parameter(torch.zeros(o)); s.res=res
        nn.init.kaiming_normal_(s.a,nonlinearity='linear'); nn.init.normal_(s.b,std=(1/m)**.5*0.7); nn.init.kaiming_normal_(s.d,nonlinearity='linear'); s.d.data*=0.5
    def weight(s):
        w=torch.einsum('om,mixy->oixy',s.b,s.a)+s.d
        if s.res:
            e=torch.zeros_like(w); r=torch.arange(w.shape[0]); e[r,r,1,1]=1; w=w+e
        return w
    def forward(s,x): return F.conv2d(x,s.weight(),s.bias)
class Net(nn.Module):
    def __init__(s):
        super().__init__(); s.head=Conv(3,C); s.body=nn.ModuleList([Conv(C,C,res=True) for _ in range(N)]); s.tail=Conv(C,27); s.tail.b.data*=0.1; s.tail.d.data*=0.1
        s.act=nn.ParameterList([nn.Parameter(torch.full((1,C,1,1),0.2)) for _ in range(N+1)])
    def forward(s,x):  # x com PAD de cada lado
        y=s.head(x)
        for i,b in enumerate(s.body): y=b(torch.where(y>0,y,y*s.act[i]))
        y=torch.where(y>0,y,y*s.act[N]); y=s.tail(y)
        base=x[:,:,PAD:-PAD,PAD:-PAD].repeat_interleave(9,1)
        return F.pixel_shuffle(y+base,3)
if __name__=='__main__':
    DIR=sys.argv[1]; STEPS=int(sys.argv[2]); OUT=sys.argv[3]
    data=[]
    for f in sorted(glob.glob(DIR+'/*_x.png')):
        x=cv2.imread(f); y=cv2.imread(f[:-5]+'y.png')
        if y is None: continue
        y=cv2.resize(y,(x.shape[1]*3,x.shape[0]*3),interpolation=cv2.INTER_AREA)
        x=np.pad(x,((PAD,PAD),(PAD,PAD),(0,0)),'edge'); w=(x.shape[0]*x.shape[1])**.5*(1.6 if '/ui' in f else 1.0); data.append((torch.from_numpy(x[:,:,::-1].copy()).permute(2,0,1),torch.from_numpy(y[:,:,::-1].copy()).permute(2,0,1),w,f))
    val=[d for i,d in enumerate(data) if i%40==7]; tr=[d for i,d in enumerate(data) if i%40!=7]; ws=[d[2] for d in tr]; print(len(tr),len(val),flush=True)
    net=Net()
    if len(sys.argv)>4: net.load_state_dict(torch.load(sys.argv[4]))
    ema={k:v.detach().clone() for k,v in net.state_dict().items()}
    opt=torch.optim.Adam(net.parameters(),lr=LR,betas=(.9,.99)); P,B=48,12
    lap=torch.tensor([[-1.,-1,-1],[-1,8,-1],[-1,-1,-1]]).view(1,1,3,3).repeat(3,1,1,1)/8
    t0=time.time(); acc=0
    for st in range(STEPS):
        lr=LR*(min(1,(st+1)/300))*(0.5*(1+np.cos(np.pi*st/STEPS))*0.98+0.02)
        for g in opt.param_groups: g['lr']=lr
        xs,ys=[],[]
        for d in random.choices(tr,ws,k=B):
            X,Y=d[0],d[1]
            for _ in range(4):
                i=random.randrange(X.shape[1]-2*PAD-P+1); j=random.randrange(X.shape[2]-2*PAD-P+1)
                x=X[:,i:i+P+2*PAD,j:j+P+2*PAD]
                if x.float().std()>4: break
            y=Y[:,3*i:3*(i+P),3*j:3*(j+P)]
            if random.random()<.5: x=x.flip(2); y=y.flip(2)
            xs.append(x); ys.append(y)
        x=torch.stack(xs).float()/255; y=torch.stack(ys).float()/255
        if random.random()<.25: k=0.3+0.7*random.random(); x=x*k; y=y*k
        o=net(x); e=o-y; loss=(e*e+1e-6).sqrt().mean()+0.6*(F.conv2d(e,lap,groups=3)**2+1e-6).sqrt().mean()
        opt.zero_grad(); loss.backward(); nn.utils.clip_grad_norm_(net.parameters(),1.0); opt.step(); acc+=loss.item()
        with torch.no_grad():
            m=min(0.999,(st+1)/(st+10))
            for k,v in net.state_dict().items(): ema[k].lerp_(v,1-m)
        if (st+1)%500==0:
            cur={k:v.clone() for k,v in net.state_dict().items()}; net.load_state_dict(ema); ps=[]
            with torch.no_grad():
                for X,Y,_,f in val[:8]:
                    o=net(X[None].float()/255).clamp(0,1); ps.append((-10*torch.log10(((o-Y[None].float()/255)**2).mean())).item())
            torch.save(ema,OUT); net.load_state_dict(cur); print(st+1,'perda %.4f psnr %.2f  %.0fs'%(acc/500,np.mean(ps),time.time()-t0),flush=True); acc=0
