#!/bin/bash
# Prepara a comparação do motor com o executável original.
# Uso: ferramentas/comparar/preparar.sh /caminho/do/FALLOUTW.EXE
# Precisa de: mingw-w64, cmake, python3 com capstone, unicorn e pefile.
set -e
[ -f "$1" ] || { echo "Uso: $0 /caminho/do/FALLOUTW.EXE"; exit 1; }
export FALLOUTW=$(realpath "$1")
cd "$(dirname "$0")/../.."
export COMPARAR=$PWD/saida/comparar
mkdir -p "$COMPARAR"
rm -rf "$COMPARAR/fonte"; cp -r motor "$COMPARAR/fonte"
# O personagem tem um campo a mais no mod. Os dois viram um só, para a memória ficar igual à do original.
perl -0pi -e 's/    Object\* whoHitMe;[^\n]*\n    int whoHitMeCid;[^\n]*\n/    union { Object* whoHitMe; int whoHitMeCid; };\n/' "$COMPARAR/fonte/src/game/object_types.h"
OPCOES="-Og -g0 -fno-inline -fno-inline-functions-called-once -fno-ipa-cp -fno-ipa-sra -fno-partial-inlining -fno-ipa-icf -fno-ipa-pure-const -fno-ipa-reference -fno-optimize-sibling-calls -fno-strict-aliasing -fwrapv -fno-asynchronous-unwind-tables -mpreferred-stack-boundary=2 -fno-tree-reassoc -fno-tree-vrp -fno-if-conversion -fno-if-conversion2 -fno-tree-switch-conversion -fno-jump-tables -fno-tree-ch -fkeep-static-functions"
cmake -S "$COMPARAR/fonte" -B "$COMPARAR/motor" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_TOOLCHAIN_FILE="$PWD/ferramentas/mingw32.cmake" -DCMAKE_CXX_FLAGS_DEBUG="$OPCOES" > /dev/null
cmake --build "$COMPARAR/motor" -j"$(nproc)"
for p in mapa orig motor; do python3 "ferramentas/comparar/$p.py"; done
echo "Pronto. Antes de usar: export FALLOUTW='$FALLOUTW' COMPARAR='$COMPARAR'"
