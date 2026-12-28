# Quadros dos vídeos e telas do jogo ampliados pelo modelo grande.
# gerar_exemplos.py modelo.onnx pasta-dos-videos pasta-das-telas saida
import subprocess,numpy as np,cv2,onnxruntime as ort,os,glob,sys
MODELO,VIDEOS,TELAS,SAIDA=sys.argv[1:5]; os.makedirs(SAIDA,exist_ok=True); W,H=432,320; lista=[]
passos=dict(INTRO=19,OVRINTRO=38,OVRRUN=30,VEXPLD=27,CATHEXP=24,WALKM=30,WALKW=100,DIPEDV=30,BOIL1=40,BOIL2=100,BOIL3=100,IPLOGO=24,MPLOGO=24)
for nome,passo in passos.items():
    p=subprocess.Popen(['ffmpeg','-v','error','-i',os.path.join(VIDEOS,nome+'.MVE'),'-f','rawvideo','-pix_fmt','bgr24','-'],stdout=subprocess.PIPE); i=0; ultimo=None
    while True:
        b=p.stdout.read(W*H*3)
        if len(b)<W*H*3: break
        if i%passo==passo//2:
            im=np.frombuffer(b,np.uint8).reshape(H,W,3)
            if im.std()>6 and (ultimo is None or np.abs(im.astype(int)-ultimo).mean()>1.2):
                ultimo=im.astype(int); lista.append((f'{nome}_{i:04d}',im.copy()))
        i+=1
for f in sorted(glob.glob(os.path.join(TELAS,'*.bmp'))): lista.append(('ui'+os.path.basename(f)[:-4],cv2.imread(f)))
s=ort.InferenceSession(MODELO,providers=ort.get_available_providers())
for n,(nome,im) in enumerate(lista):
    y=s.run(None,{'x':im[:,:,::-1].transpose(2,0,1)[None].astype(np.float32)/255})[0][0].transpose(1,2,0)[:,:,::-1]
    cv2.imwrite(f'{SAIDA}/{nome}_x.png',im); cv2.imwrite(f'{SAIDA}/{nome}_y.png',(np.clip(y,0,1)*255+.5).astype(np.uint8)); print(n+1,'/',len(lista),nome,flush=True)
