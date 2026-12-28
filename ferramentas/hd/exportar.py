# exportar.py rede.pt hd_weights.h
import torch,numpy as np,sys
import treino as T
net=T.Net(); net.load_state_dict(torch.load(sys.argv[1])); v=[]
L=[net.head]+list(net.body)+[net.tail]
for i,c in enumerate(L):
    v+= [c.weight().detach().numpy().ravel(), c.bias.detach().numpy()]
    if i<len(L)-1: v.append(net.act[i].detach().numpy().ravel())
a=np.concatenate(v).astype(np.float16); b=a.view(np.uint16); print(len(b), np.abs(a).max())
with open(sys.argv[2],'w') as f:
    f.write('#ifndef FALLOUT_PLIB_GNW_HD_WEIGHTS_H_\n#define FALLOUT_PLIB_GNW_HD_WEIGHTS_H_\n\nnamespace fallout {\n\n// PT-BR: neural network from `hd.cc`, 16-bit floating point numbers. For every\n// layer: weights [output][input][y][x], biases and slopes of PReLU.\n\n#define HD_LAYERS %d\n#define HD_CHANNELS %d\n#define HD_LAST_CHANNELS 27\n\nstatic const unsigned short kHdWeights[] = {\n'%(len(L),T.C))
    for i in range(0,len(b),16): f.write('    '+', '.join('0x%04X'%x for x in b[i:i+16])+',\n')
    f.write('};\n\n} // namespace fallout\n\n#endif /* FALLOUT_PLIB_GNW_HD_WEIGHTS_H_ */\n')
