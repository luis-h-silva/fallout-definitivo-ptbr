#!/bin/bash
# Compila o motor para Windows e monta saida/pacote e o ZIP.
set -e
RAIZ=$(cd "$(dirname "$0")/.." && pwd); cd "$RAIZ"
VERSAO=1.0.0
S=saida/pacote

echo "[1/3] Compilando o motor"
cmake -S motor -B saida/win32 -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$RAIZ/ferramentas/mingw32.cmake" \
    -DCMAKE_C_FLAGS="-ffile-prefix-map=$RAIZ/=" -DCMAKE_CXX_FLAGS="-ffile-prefix-map=$RAIZ/="
cmake --build saida/win32 -j"$(nproc)"

echo "[2/3] Montando o pacote"
rm -rf $S; mkdir -p $S/arquivos $S/codigo-fonte
cp -r pacote/. $S/
cp -r dados/DATA $S/arquivos/DATA
i686-w64-mingw32-strip -o $S/arquivos/fallout-ptbr.exe saida/win32/fallout-ce.exe
git diff --relative=motor "$(git rev-list --max-parents=0 HEAD)" HEAD > $S/codigo-fonte/alteracoes-no-motor.patch

echo "[3/3] Criando o ZIP"
Z="$RAIZ/saida/Fallout-Versao-Definitiva-PT-BR-$VERSAO.zip"; rm -f "$Z"
(cd $S && zip -qr -9 "$Z" .)
sha256sum "$Z"
