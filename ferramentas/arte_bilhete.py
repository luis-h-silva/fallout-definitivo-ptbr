"""Escreve em português o bilhete do Pip-Boy (PIP2.FRM), que é desenhado na figura.

python arte_bilhete.py PIP2-original.FRM COLOR.PAL mao.ttf titulo.ttf PIP2-novo.FRM

mao.ttf: Rock Salt. titulo.ttf: Playfair Display Black Italic.
O número de dias é escrito pelo jogo, à esquerda da palavra DIAS.
"""
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as nd

if len(sys.argv) != 6:
    sys.exit(__doc__)
ORIGINAL, PALETA, MAO, TITULO, SAIDA = sys.argv[1:]

pal = np.frombuffer(open(PALETA, 'rb').read()[:768], np.uint8).reshape(256, 3).astype(int).copy()
ruim = (pal > 63).any(1)
pal *= 4
pal[ruim] = 0

dados = bytearray(open(ORIGINAL, 'rb').read())
W, H = struct.unpack('>HH', dados[0x3e:0x42])
fig = np.frombuffer(bytes(dados[0x4a:0x4a + W * H]), np.uint8).reshape(H, W).copy()

# Papel: tudo o que está dentro do bilhete e é bem mais escuro que a volta.
luz = pal[fig].sum(2) / 3
AREAS = [(29, 11, 108, 31), (30, 44, 126, 92), (78, 90, 128, 112), (64, 115, 110, 134)]
tinta = np.zeros((H, W), bool)
volta = nd.percentile_filter(luz, 75, size=15)
for x0, y0, x1, y1 in AREAS:
    tinta[y0:y1, x0:x1] = (luz < volta * 0.80)[y0:y1, x0:x1]
tinta = nd.binary_dilation(tinta, np.ones((3, 3)))

# O papel é pontilhado de 2 em 2: copia de um lugar próximo com o mesmo passo.
papel = fig.copy()
for y, x in zip(*np.where(tinta)):
    melhor = None
    for dy in range(-16, 17, 2):
        for dx in range(-24, 25, 2):
            yy, xx = y + dy, x + dx
            if not (0 <= yy < H and 0 <= xx < W) or tinta[yy, xx] or luz[yy, xx] < 95:
                continue
            custo = dx * dx + dy * dy * 2
            if melhor is None or custo < melhor[0]:
                melhor = (custo, fig[yy, xx])
    if melhor is not None:
        papel[y, x] = melhor[1]

# Letras desenhadas grandes, inclinadas e reduzidas.
E = 8
camada = Image.new('L', (W * E, H * E), 0)


def escreve(texto, fonte, altura, cx, cy, angulo, largura=None, risco=False, engrossa=0):
    f = ImageFont.truetype(fonte, 300)
    b = f.getbbox('H', anchor='ls')
    f = ImageFont.truetype(fonte, int(300 * altura * E / -b[1]))
    b = f.getbbox(texto, anchor='ls')
    im = Image.new('L', (b[2] - b[0] + 80, b[3] - b[1] + 120), 0)
    d = ImageDraw.Draw(im)
    d.text((40 - b[0], 40 - b[1]), texto, font=f, fill=255, stroke_width=engrossa, anchor='ls')
    if risco:
        y = 40 - b[1] + int(altura * E * 0.28)
        d.line((36, y, im.width - 36, y), fill=255, width=int(E * 1.1))
    if largura is not None:
        im = im.resize((int((largura * E) * im.width / (b[2] - b[0])), im.height), Image.LANCZOS)
    im = im.rotate(angulo, Image.BICUBIC, expand=True)
    camada.paste(255, (int(cx * E - im.width / 2), int(cy * E - im.height / 2)), im)


escreve('A fazer !!!', TITULO, 7, 62, 21.5, 5.5, largura=60, risco=True)
escreve('ACHAR  O', MAO, 9, 74, 57, 6.5, largura=60, engrossa=1)
escreve('CHIP  DE  ÁGUA', MAO, 9, 77, 77, 7.5, largura=100, engrossa=1)
escreve('DIAS', MAO, 9, 102, 102, 7.5, largura=36, engrossa=1)
escreve('RESTANTES', MAO, 9, 80, 126, 7.5, largura=72, engrossa=1)

peso = np.asarray(camada.resize((W, H), Image.BOX)).astype(float) / 255
peso = np.clip(peso * 1.25, 0, 1)[..., None]
cor = pal[papel] * (1 - peso) + np.array([10, 10, 6]) * peso

novo = papel.copy()
usaveis = np.array([i for i in range(1, 229) if not ruim[i]])
for y, x in zip(*np.where(peso[..., 0] > 0.12)):
    novo[y, x] = usaveis[((pal[usaveis] - cor[y, x]) ** 2).sum(1).argmin()]

dados[0x4a:0x4a + W * H] = novo.tobytes()
open(SAIDA, 'wb').write(dados)
print('pontos trocados:', int((novo != fig).sum()))
