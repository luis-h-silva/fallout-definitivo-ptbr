"""Escreve em português a tela de ajuda (HELPSCRN.FRM, tecla F1).

python arte_ajuda.py HELPSCRN-original.FRM HELPSCRN.PAL fundo.png cond.ttf HELPSCRN-novo.FRM hd/ajuda.json

fundo.png: a mesma tela sem textos, 640x480. Foi montada comparando a tela
original com a de outros idiomas: onde uma tem texto, outra mostra o desenho.
cond.ttf: Barlow Condensed Bold. O ajuda.json é lido pelo hd/rotulos.py.
"""
import json
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as nd

if len(sys.argv) != 7:
    sys.exit(__doc__)
ORIGINAL, PALETA, FUNDO, FONTE, SAIDA, ROTULOS = sys.argv[1:]

pal = np.frombuffer(open(PALETA, 'rb').read()[:768], np.uint8).reshape(256, 3).astype(int).copy()
ruim = (pal > 63).any(1)
pal *= 4
pal[ruim] = 0
usaveis = np.array([i for i in range(256) if not ruim[i]])

COR = np.array([164, 132, 88])
E = 6
W, H = 640, 480
fundo = np.asarray(Image.open(FUNDO).convert('RGB')).astype(float)

# texto, x, centro y, altura das maiúsculas, alinhamento
T = [('FALLOUT Ajuda Rápida', 7, 23, 26, 'e')]
T += [(t, 47, y, 13, 'e') for t, y in (('Mover', 74), ('Mirar', 104), ('Dar comandos', 137), ('Usar em algo', 168))]
T += [('(Shift + clique esquerdo para correr)', 92, 74, 9.5, 'e')]
T += [(t, 182, y, 9.5, 'e') for t, y in (('O botão direito', 120), ('troca o modo', 138), ('do cursor.', 156))]
T += [(t, 48, y, 13, 'e') for t, y in (('Usar/Pegar', 208), ('Girar', 249), ('Examinar', 291), ('Descarregar', 332), ('Perícias', 374))]
T += [(t, 185, y, 13, 'e') for t, y in (('Falar', 208), ('Largar item', 249), ('Usar item do', 283), ('inventário em', 302), ('Cancelar', 332))]
L = [22, 41, 59, 77, 95, 113, 131, 149, 167, 185, 203, 221, 239, 257, 275, 293, 311, 329, 347]
A = [('A', 'Atacar!!!'), ('C', 'Ficha do personagem'), ('I', 'Inventário'), ('P', 'Pip-Boy 2000'), ('Z', 'Relógio do Pip-Boy'),
     ('O/Esc', 'Opções'), ('B', 'Trocar item ativo'), ('M', 'Trocar modo do mouse'), ('N', 'Trocar modo do item'), ('S', 'Skilldex'),
     ('1', 'Usar Furtividade'), ('2', 'Usar Arrombamento'), ('3', 'Usar Roubar'), ('4', 'Usar Armadilhas'), ('5', 'Usar Prim. Socorros'),
     ('6', 'Usar Médico'), ('7', 'Usar Ciência'), ('8', 'Usar Consertar'), ('?', 'Mostrar data e hora')]
B = [('<', 'Girar à esquerda'), ('>', 'Girar à direita'), ('Espaço', 'Passar o turno'), ('Enter', 'Encerrar o combate'), ('Tab', 'Automapa'),
     ('Home', 'Centrar no jogador'), ('-', 'Diminuir o brilho'), ('+', 'Aumentar o brilho'), ('F1', 'Ajuda'), ('F2', 'Diminuir o volume'),
     ('F3', 'Aumentar o volume'), ('Ctrl-S/F4', 'Salvar jogo'), ('Ctrl-L/F5', 'Carregar jogo'), ('F6', 'Salvar rápido'), ('F7', 'Carregar rápido'),
     ('Ctrl-X/F10', 'Sair/Menu principal'), ('F12', 'Foto da tela'), ('Ctrl-P', 'Pausar')]
for y, (k, t) in zip(L, A):
    T += [(k, 362, y, 10, 'd'), (t, 370, y, 10, 'e')]
for y, (k, t) in zip(L[1:], B):
    T += [(k, 522, y, 10, 'd'), (t, 529, y, 10, 'e')]
T += [('Trocar item ativo', 192, 382, 10, 'c'), ('Pontos de Ação', 329, 382, 10, 'c'), ('Perícias', 470, 382, 10, 'c'), ('Monitor', 105, 430, 10, 'd'),
      ('Botão de combate', 563, 425, 10, 'c'), ('(fechado)', 563, 440, 10, 'c'), ('Inventário', 204, 464, 10, 'c'), ('Opções', 257, 470, 10, 'c'),
      ('Item ativo', 337, 464, 10, 'c'), ('Munição', 397, 470, 10, 'c'), ('Ficha', 453, 464, 10, 'c')]
RISCOS = [((205, 390), (252, 401)), ((329, 389), (331, 398)), ((470, 389), (446, 402)), ((109, 431), (149, 428)), ((208, 457), (254, 425)),
          ((258, 463), (252, 442)), ((335, 457), (334, 431)), ((400, 463), (398, 433)), ((453, 457), (451, 434)), ((515, 427), (493, 432))]


def aplica(img, letras, volta):
    """Contorno escuro e depois a letra, com as cores da própria tela."""
    a = np.asarray(letras.resize((W, H), Image.BOX)).astype(float) / 255
    b = np.asarray(volta.resize((W, H), Image.BOX)).astype(float) / 255
    img = img * (1 - 0.9 * b[..., None])
    return img * (1 - a[..., None]) + COR * a[..., None], (b > 0.05) | (a > 0.05)


img = fundo.copy()
letras = Image.new('L', (W * E, H * E))
volta = Image.new('L', (W * E, H * E))
for p, q in RISCOS:
    ImageDraw.Draw(volta).line([(c[0] * E, c[1] * E) for c in (p, q)], fill=255, width=4 * E)
    ImageDraw.Draw(letras).line([(c[0] * E, c[1] * E) for c in (p, q)], fill=255, width=int(1.7 * E))
img, _ = aplica(img, letras, volta)

saida = []
for texto, x, cy, alt, lado in T:
    f = ImageFont.truetype(FONTE, 400)
    f = ImageFont.truetype(FONTE, int(round(400 * alt * E / -f.getbbox('H', anchor='ls')[1])))
    b = f.getbbox(texto, anchor='ls')
    larg = (b[2] - b[0]) * 0.96 / E
    x0 = x - (larg if lado == 'd' else larg / 2 if lado == 'c' else 0)
    base = cy + alt / 2
    marg = 5 * E
    camadas = []
    for grossura in (0, int(1.6 * E)):
        im = Image.new('L', (b[2] - b[0] + marg * 2, b[3] - b[1] + marg * 2))
        ImageDraw.Draw(im).text((marg - b[0], marg - b[1]), texto, font=f, fill=255, anchor='ls', stroke_width=grossura)
        im = im.resize((int(im.width * 0.96), im.height), Image.LANCZOS)
        c = Image.new('L', (W * E, H * E))
        c.paste(im, (int(round(x0 * E - marg * 0.96)), int(round(base * E + b[1] - marg))))
        camadas.append(c)
    img, m = aplica(img, camadas[0], camadas[1])
    ys, xs = np.where(m)
    if xs.max() >= W - 1 or xs.min() < 1:
        sys.exit('não cabe: ' + texto)
    bx = (int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1)
    saida.append(dict(texto=texto, lado=dict(c=1, e=2, d=3)[lado], caixa=bx, esquerda=int(round(x0)), largura=int(round(larg)), topo=int(round(base - alt)), base=int(round(base)), mascara=m))

# Volta para a paleta da tela. Onde nada mudou, o ponto original fica.
dados = bytearray(open(ORIGINAL, 'rb').read())
orig = np.frombuffer(bytes(dados[0x4a:0x4a + W * H]), np.uint8).reshape(H, W)
novo = np.zeros((H, W), np.uint8)
for y in range(H):
    d = ((pal[usaveis][None] - img[y][:, None]) ** 2).sum(2)
    novo[y] = usaveis[d.argmin(1)]
igual = np.abs(pal[orig] - img).sum(2) < 1.5
novo[igual] = orig[igual]
dados[0x4a:0x4a + W * H] = novo.tobytes()
open(SAIDA, 'wb').write(dados)

cor = int(usaveis[((pal[usaveis] - COR) ** 2).sum(1).argmin()])
for s in saida:
    x0, y0, x1, y1 = s['caixa']
    m = s.pop('mascara')
    s['mascara'] = np.packbits(m[y0:y1, x0:x1].ravel()).tobytes().hex()
json.dump(dict(cor=cor, rotulos=saida), open(ROTULOS, 'w'), ensure_ascii=False, indent=0)
print(len(saida), 'textos, cor', cor)

# Textos por cima de outros?
for i, a in enumerate(saida):
    for b in saida[i + 1:]:
        if a['esquerda'] < b['esquerda'] + b['largura'] + 2 and b['esquerda'] < a['esquerda'] + a['largura'] + 2 and a['topo'] < b['base'] and b['topo'] < a['base']:
            print('ENCOSTA:', a['texto'], '|', b['texto'])
