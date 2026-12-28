# Rede da imagem em HD

Gera o arquivo `motor/src/plib/gnw/hd_weights.h`. Só é preciso rodar isto para mudar a rede: o jogo já vem com ela pronta.

A rede tem 7 convoluções 3x3 com 24 canais (32,7 mil números) e amplia 3 vezes. Ela aprende a repetir o que o [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) (`realesr-general-x4v3`) faz com os vídeos e as telas do jogo. Ele dá o melhor resultado, mas é pesado demais para rodar em tempo real.

Precisa de Python com `torch`, `onnxruntime`, `opencv-python-headless` e `numpy`, e do `ffmpeg`.

1. Extraia `ART\CUTS\*.MVE` do seu `MASTER.DAT` para uma pasta, e salve algumas telas do jogo em BMP, na resolução original (960x540), em outra.
2. Baixe o `realesr-general-x4v3` do Real-ESRGAN e converta para ONNX (entrada `x`, saída `y`, RGB de 0 a 1).
3. `python gerar_exemplos.py modelo.onnx pasta-dos-videos pasta-das-telas exemplos`
4. `python treino.py exemplos 10000 rede.pt` (uns 20 minutos em um processador de 2 núcleos)
5. `python exportar.py rede.pt ../../motor/src/plib/gnw/hd_weights.h`

Os exemplos são imagens do jogo. Não publique essa pasta.

## Rótulos em HD

`rotulos.py` gera `motor/src/game/hdlabels_data.h`: a posição, o texto e a máscara das letras de cada rótulo que faz parte de uma imagem da interface. Rode de novo se mudar alguma imagem com texto.

`python rotulos.py pasta-ART-INTRFACE-do-jogo pasta-ART-INTRFACE-do-mod pasta-das-fontes COLOR.PAL ../../motor/src/game/hdlabels_data.h`

O arquivo tem só posições e formas, sem nenhuma imagem do jogo. Se uma imagem for diferente da esperada, o jogo deixa o rótulo como está.

O jogo confere o resultado da placa de vídeo com a mesma conta feita no processador (`selfTest`, em `hd.cc`), então um erro de exportação aparece no `registro-ptbr.txt`.
