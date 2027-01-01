#!/bin/bash
# Compila o motor para Windows e monta saida/pacote e o ZIP.
#
# O ZIP é o que vai para o Nexus e para o GitHub. Regras dele, conferidas pelo
# testar_pacote.sh: um executável só (o jogo), nenhum script, nenhum instalador,
# nenhum arquivo compactado dentro.
set -e
RAIZ=$(cd "$(dirname "$0")/.." && pwd); cd "$RAIZ"
VERSAO=$(sed -n 's/^#define MOD_VERSION "\(.*\)"/\1/p' motor/src/game/modcfg.h)
PASTA="Versao Definitiva PT-BR"
S=saida/pacote
grep -q "\"FileVersion\", L\"$VERSAO\"" motor/os/windows/fallout-ce.rc || { echo "A versão do fallout-ce.rc não é $VERSAO" >&2; exit 1; }

# As datas vêm do último commit: o mesmo código gera sempre o mesmo ZIP.
export SOURCE_DATE_EPOCH=$(git log -1 --format=%ct) TZ=UTC LC_ALL=C.UTF-8

echo "[1/3] Compilando o motor"
cmake -S motor -B saida/win32 -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$RAIZ/ferramentas/mingw32.cmake" \
    -DCMAKE_C_FLAGS="-ffile-prefix-map=$RAIZ/=" -DCMAKE_CXX_FLAGS="-ffile-prefix-map=$RAIZ/="
rm -f saida/win32/fallout-ce.exe
cmake --build saida/win32 -j"$(nproc)"

echo "[2/3] Montando o pacote"
rm -rf $S; mkdir -p "$S/$PASTA"
cp -r pacote/. "$S/$PASTA/"
cp -r dados/DATA "$S/$PASTA/dados"
# O nome .eh_frame não cabe no cabeçalho do Windows e deixaria uma seção chamada
# "/4" e dados soltos no fim do arquivo, que antivírus estranha.
i686-w64-mingw32-objcopy --strip-all --rename-section .eh_frame=.ehframe saida/win32/fallout-ce.exe $S/falloutwHR.exe

echo "[3/3] Criando o ZIP"
Z="$RAIZ/saida/Fallout-Versao-Definitiva-PT-BR-$VERSAO.zip"; rm -f "$Z"
find $S -exec touch -h -d "@$SOURCE_DATE_EPOCH" {} +
(cd $S && find . -type f | LC_ALL=C sort | zip -q -9 -X -D "$Z" -@)
(cd saida && sha256sum "$(basename "$Z")" pacote/falloutwHR.exe)
