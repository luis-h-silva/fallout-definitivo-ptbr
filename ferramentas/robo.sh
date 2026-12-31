#!/bin/bash
# robo.sh PASTA_DO_JOGO [semente] [mapas] : teste automático com ASAN e UBSAN
set -e
RAIZ=$(cd "$(dirname "$0")/.." && pwd); JOGO=${1:?pasta do Fallout}; SEMENTE=${2:-1}; MAPAS=${3:-0-65}
B=$RAIZ/saida/robo; T=$RAIZ/saida/robo-$SEMENTE

CC=clang CXX=clang++ cmake -S "$RAIZ/motor" -B "$B" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSELFTEST=ON -DASAN=ON -DUBSAN=ON
cmake --build "$B" -j"$(nproc)"

achar() { find "$JOGO" -maxdepth 1 -iname "$1" | head -1; }
rm -rf "$T"; mkdir -p "$T/data"
ln -s "$(readlink -f "$(achar master.dat)")" "$T/master.dat"
ln -s "$(readlink -f "$(achar critter.dat)")" "$T/critter.dat"
cp -r "$(achar data)/." "$T/data/"; cp -r "$RAIZ/dados/DATA/." "$T/data/"
rm -rf "$T/data/SAVEGAME"; mkdir "$T/data/SAVEGAME"
sed 's/^language=.*/language=portuguese/' "$(achar fallout.cfg)" > "$T/fallout.cfg"

cd "$T"
export SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1
export ASAN_OPTIONS=halt_on_error=0:detect_leaks=0:log_path="$T/asan" UBSAN_OPTIONS=print_stacktrace=1:log_path="$T/ubsan"
SELFTEST=$SEMENTE SELFTEST_MAPS=$MAPAS SELFTEST_TALK=1 xvfb-run -a -s "-screen 0 1920x1080x24" "$B/fallout-ce" 2>&1 | tee log | grep --line-buffered SELFTEST || true
# Com os dois verificadores juntos, os erros do ASAN saem no arquivo do UBSAN.
cat asan.* ubsan.* 2>/dev/null | grep -a 'SUMMARY: AddressSanitizer' | sort | uniq -c || true
echo "Erros de memória: $(cat asan.* ubsan.* 2>/dev/null | grep -ac 'ERROR: AddressSanitizer' || true)"
