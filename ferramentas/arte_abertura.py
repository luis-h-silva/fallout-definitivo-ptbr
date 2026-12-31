"""Escreve em português as telas de abertura, que têm o texto desenhado na figura.

python arte_abertura.py MASTER-extraido PASTA-DAS-FONTES SAIDA

MASTER-extraido: pasta com ART/SPLASH, ART/SPANISH/SPLASH e ART/FRENCH/SPLASH.
PASTA-DAS-FONTES: bangers.ttf, kanit.ttf (Black Italic), label.ttf (League
Gothic) e cond.ttf (Barlow Condensed).

O fundo atrás do texto em inglês vem das versões em espanhol e francês, que têm
o texto em outro lugar. SPLASH0 ("PLEASE STAND BY") fica como está: é a marca
da série.
"""
import os
import sys

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

if len(sys.argv) != 4:
    sys.exit(__doc__)
ORIGEM, FONTES, SAIDA = sys.argv[1:]
W, H = 640, 480
X = 8  # letras desenhadas maiores e reduzidas depois


def ler(idioma, numero):
    caminho = os.path.join(ORIGEM, 'ART', idioma, 'SPLASH', f'SPLASH{numero}.RIX')
    dados = open(caminho, 'rb').read()
    pal = np.frombuffer(dados[10:778], np.uint8).reshape(256, 3).astype(int) * 4
    return dados, pal, np.frombuffer(dados[778:778 + W * H], np.uint8).reshape(H, W).copy()


def indices(rgb, pal):
    """Cor mais próxima da paleta para cada ponto."""
    saida = np.zeros(len(rgb), np.uint8)
    for i in range(0, len(rgb), 4096):
        d = ((rgb[i:i + 4096, None, :] - pal[None]) ** 2).sum(2)
        saida[i:i + 4096] = d.argmin(1)
    return saida


def texto(frase, fonte, x, y, largura, altura, inclina=0.0, giro=0.0):
    """Máscara 0..1 da frase, com as letras maiúsculas na altura pedida."""
    f = ImageFont.truetype(os.path.join(FONTES, fonte), 400)
    x0, y0, x1, y1 = f.getbbox(frase, anchor='ls')
    topo = -f.getbbox('E', anchor='ls')[1]
    img = Image.new('L', (x1 - x0 + 80, 700), 0)
    ImageDraw.Draw(img).text((40 - x0, 520), frase, font=f, fill=255, anchor='ls')
    ex = largura * X / (x1 - x0)
    ey = altura * X / topo
    # ponto da letra -> tela: escala, inclinação e giro em volta de (x, y)
    a = np.array([[ex, 0, -40 * ex], [0, ey, -520 * ey], [0, 0, 1]])
    b = np.array([[1, -inclina, 0], [0, 1, 0], [0, 0, 1]])
    c, s = np.cos(np.radians(giro)), np.sin(np.radians(giro))
    r = np.array([[c, s, x * X], [-s, c, y * X], [0, 0, 1]])
    m = cv2.warpAffine(np.array(img), (r @ b @ a)[:2], (W * X, H * X), flags=cv2.INTER_AREA)
    return cv2.resize(m, (W, H), interpolation=cv2.INTER_AREA).astype(float) / 255


def desenhar(fig, pal, camadas):
    """Cada camada é (máscara, cor). A cor pode ser um campo HxWx3."""
    rgb = pal[fig].astype(float)
    tocado = np.zeros((H, W), bool)
    for m, cor in camadas:
        rgb = rgb * (1 - m[..., None]) + np.asarray(cor, float) * m[..., None]
        tocado |= m > 0.04
    fig[tocado] = indices(rgb[tocado], pal)


def gravar(numero, dados, fig):
    os.makedirs(SAIDA, exist_ok=True)
    with open(os.path.join(SAIDA, f'SPLASH{numero}.RIX'), 'wb') as f:
        f.write(dados[:778] + fig.tobytes() + dados[778 + W * H:])


def diferente(a, b, pal, minimo=24):
    return np.abs(pal[a] - pal[b]).sum(2) > minimo


# 1: revista
VERMELHO, CLARO = (224, 40, 0), (184, 96, 60)
dados, pal, fig = ler('', 1)
rgb = pal[fig].astype(np.uint8)
r, g, b = (pal[fig][..., i] for i in range(3))
letra = np.zeros((H, W), np.uint8)
area = (slice(388, 456), slice(290, 482))
letra[area] = ((r - b > 55) & (r > 110) & (r - g > 40))[area]
letra = cv2.dilate(letra, np.ones((7, 7), np.uint8))
sombra = cv2.warpAffine(letra, np.float32([[1, 0, 2], [0, 1, 4]]), (W, H))
fundo = cv2.inpaint(rgb, letra | sombra, 5, cv2.INPAINT_TELEA)
fig[(letra | sombra) > 0] = indices(fundo[(letra | sombra) > 0].astype(int), pal)
m = texto('CARREGANDO!!!', 'bangers.ttf', 247, 447, 218, 35, 0.10, 6.5)
s = np.roll(np.roll(m, 4, 0), 2, 1)
# Vai do vermelho ao claro misturando as duas cores ponto a ponto, como na original.
tom = np.clip((np.arange(W) - 320) / 140, 0, 0.85)[None, :]
limiar = np.tile(np.array([[1, 9, 3, 11], [13, 5, 15, 7], [4, 12, 2, 10], [16, 8, 14, 6]]) / 17, (H // 4, W // 4))
cor = np.where((tom > limiar)[..., None], CLARO, VERMELHO)
desenhar(fig, pal, [(s, (24, 12, 44)), (m, cor)])
gravar(1, dados, fig)

# 2: computador
dados, pal, fig = ler('', 2)
es = ler('SPANISH', 2)[2]
fig[165:215, 20:252] = es[165:215, 20:252]
m = texto('CARREGANDO FALLOUT_', 'cond.ttf', 24, 197, 224, 22)
# As linhas do monitor passam por cima das letras.
clara = pal[fig[:, 10:20]].sum(2).mean(1)
clara = clara > (clara.min() + clara.max()) / 2 if clara.max() > clara.min() else np.ones(H, bool)
original = ler('', 2)[2]
verde = (pal[original][..., 1] - pal[original][..., 0] > 80)
linhas = verde[174:200, 26:225].sum(1)
par = [linhas[i::2].sum() for i in range(2)]
apagada = np.zeros(H, bool)
apagada[(174 + int(np.argmin(par))) % 2::2] = True
m[apagada] *= min(par) / max(par)
desenhar(fig, pal, [(m, np.median(pal[original][verde & (np.arange(H)[:, None] < 200)], axis=0))])
gravar(2, dados, fig)

# 3: carro
dados, pal, fig = ler('', 3)
versoes = [ler('SPANISH', 3)[2], ler('FRENCH', 3)[2]]


def vermelho(f):
    p = pal[f]
    v = np.zeros((H, W), np.uint8)
    v[15:62, 10:290] = (p[..., 0] - p[..., 2] > 14)[15:62, 10:290]
    return cv2.dilate(v, np.ones((3, 3), np.uint8)) > 0


falta = vermelho(fig)
cor = np.median(pal[fig][vermelho(fig) & (pal[fig][..., 0] - pal[fig][..., 2] > 60)], axis=0)
for outra in versoes:
    livre = falta & ~cv2.dilate(vermelho(outra).astype(np.uint8), np.ones((5, 5), np.uint8)).astype(bool)
    fig[livre] = outra[livre]
    falta &= ~livre
fundo = cv2.inpaint(pal[fig].astype(np.uint8), falta.astype(np.uint8), 5, cv2.INPAINT_TELEA).astype(int)
# O céu é pontilhado, sem isso o remendo aparece liso.
ruido = np.where((np.indices((H, W)).sum(0) % 2) == 0, 3, -3)[..., None]
fig[falta] = indices((fundo + ruido)[falta], pal)
m = texto('AGUARDE....', 'label.ttf', 37, 53, 172, 29)
desenhar(fig, pal, [(m, cor)])
gravar(3, dados, fig)

# 4: rapaz do Vault
dados, pal, fig = ler('', 4)
es = ler('SPANISH', 4)[2]
p = pal[fig]
azul = np.zeros((H, W), np.uint8)
azul[125:275, 5:300] = (p[..., 2] - p[..., 0] > 14)[125:275, 5:300]
azul = cv2.dilate(azul, np.ones((5, 5), np.uint8)) > 0
cor = np.median(p[(p[..., 2] - p[..., 0] > 60) & azul], axis=0)
fig[azul] = es[azul]
m = texto('PREPARE-SE!', 'kanit.ttf', 18, 226, 266, 40)
borda = np.clip(m - np.roll(np.roll(m, 1, 0), 1, 1), 0, 1)
desenhar(fig, pal, [(m, cor), (borda * 0.7, cor * 1.9)])
gravar(4, dados, fig)
