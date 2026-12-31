#!/bin/bash
# telas.sh PASTA_DO_JOGO : abre as telas do menu e do jogo e reprova se
#  - aparecer letra antiga com o HD de textos ligado
#  - o menu mudar depois de passar por outra tela
#  - alguma tela ficar presa em poucos quadros por segundo
# As fotos ficam em saida/telas-*. Elas têm arte do jogo: não enviar para o Git.
set -e
RAIZ=$(cd "$(dirname "$0")/.." && pwd); JOGO=${1:?pasta do Fallout}; MINIMO=${MINIMO:-30}
B=$RAIZ/saida/robo-telas

if [ -z "$BIN" ]; then
    cmake -S "$RAIZ/motor" -B "$B" -DCMAKE_BUILD_TYPE=Release -DSELFTEST=ON
    cmake --build "$B" -j"$(nproc)"
    BIN=$B/fallout-ce
fi

achar() { find "$JOGO" -maxdepth 1 -iname "$1" | head -1; }

# preparar NOME HD : pasta de teste. No Linux "ART" e "art" são pastas diferentes,
# então as pastas do mod entram com o nome que o jogo já usa.
preparar() {
    T=$RAIZ/saida/telas-$1; rm -rf "$T"; mkdir -p "$T/data"
    ln -s "$(readlink -f "$(achar master.dat)")" "$T/master.dat"
    ln -s "$(readlink -f "$(achar critter.dat)")" "$T/critter.dat"
    sed 's/^language=.*/language=portuguese/' "$(achar fallout.cfg)" > "$T/fallout.cfg"
    printf '[MAIN]\nHD=%s\n[OTHER_SETTINGS]\nSKIP_INTRO=1\nTIPS=0\n' "$2" > "$T/fallout-ptbr.ini"
    (cd "$RAIZ/dados/DATA" && find . -type f) | while read -r a; do
        for p in "$a" "./art/${a#./ART/}"; do
            mkdir -p "$T/data/$(dirname "$p")"; cp "$RAIZ/dados/DATA/$a" "$T/data/$p"
        done
    done
    cd "$T"
}

# abrir RESOLUCAO : usa SCENE para as telas do jogo
abrir() {
    SELFTEST_SCREENS=1 SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 \
        timeout 400 xvfb-run -a -s "-screen 0 $1x24" "$BIN" > log 2>&1 || true
    grep -a '^SCREEN\|^LETTERS' log || true
    grep -qa '^SCREENS DONE' log || { echo "ERRO: parou antes do fim, veja $PWD/log"; exit 1; }
}

ERROS=0
for PARTE in menu jogo; do
    [ $PARTE = jogo ] && export SCENE=V13ENT.MAP
    echo "== $PARTE: imagem"
    preparar "$PARTE" 1; HD_FORCE=1 SELFTEST_LETTERS=1 abrir 1920x1080
    if grep -qa '^LETTERS\|WRONG' log; then echo "ERRO: letra antiga ou menu diferente"; ERROS=1; fi

    # Tela pequena e sem HD: sem placa de vídeo, com eles só se mede o processador.
    echo "== $PARTE: velocidade"
    preparar "$PARTE-velocidade" 0; abrir 640x480
    LENTAS=$(grep -av 'fast clock' log | sed -n 's/^SCREEN \([0-9]* [^:]*\): \([0-9]*\) fps.*/\2 \1/p' | awk -v m="$MINIMO" '$1 < m')
    if [ -n "$LENTAS" ]; then echo "ERRO: abaixo de $MINIMO quadros por segundo:"; echo "$LENTAS"; ERROS=1; fi
done
[ $ERROS = 0 ] && echo "Tudo certo"
exit $ERROS
