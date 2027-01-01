#!/bin/bash
# testar_pacote.sh ARQUIVO.zip PASTA_DO_JOGO : confere o ZIP, instala numa cópia
# do jogo, abre no Wine, remove e vê se os arquivos do jogo são os mesmos.
#
# Para no primeiro resultado inesperado, com o motivo, e termina com código 1.
# Da pasta do jogo usa só MASTER.DAT, CRITTER.DAT e fallout.cfg, sem mudar nada.
#
# Variáveis: WINE (wine), WINEPREFIX (saida/wine-pacote).
set -u
RAIZ=$(cd "$(dirname "$0")/.." && pwd)
PASTA="Versao Definitiva PT-BR"
PASSO="preparação"
falha() { echo; echo "FALHOU em \"$PASSO\": $*" >&2; exit 1; }
passo() { PASSO=$1; printf '%-58s' "$1"; }
ok() { echo "ok"; }

[ $# -eq 2 ] || { echo "Uso: $0 ARQUIVO.zip PASTA_DO_JOGO" >&2; exit 2; }
ZIP=$(readlink -f "$1"); JOGO=$(readlink -f "$2"); WINE=${WINE:-wine}
if [ -z "${TESTE_COM_TELA:-}" ]; then
    command -v xvfb-run >/dev/null || falha "falta o xvfb-run (sudo apt install xvfb)"
    TESTE_COM_TELA=1 exec xvfb-run -a -s "-screen 0 1920x1080x24" "$0" "$@"
fi
achar() { find "$JOGO/" -maxdepth 1 -iname "$1" | head -1; }
for f in MASTER.DAT CRITTER.DAT fallout.cfg; do [ -n "$(achar $f)" ] || falha "falta $f em $JOGO"; done
command -v "$WINE" >/dev/null || falha "não achei o Wine ($WINE)"
export WINEPREFIX=${WINEPREFIX:-$RAIZ/saida/wine-pacote} WINEARCH=win32 WINEDEBUG=-all SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT

passo "ZIP: formato comum, sem senha e inteiro"
python3 - "$ZIP" <<'P' || falha "veja acima"
import sys, zipfile
z = zipfile.ZipFile(sys.argv[1])
ruim = z.testzip()
if ruim: sys.exit("arquivo estragado: " + ruim)
pasta = "Versao Definitiva PT-BR/"
proibidos = ("exe dll bat cmd com ps1 psm1 vbs vbe js jse wsf hta msi msp scr pif reg lnk inf jar py sh "
             "zip 7z rar gz xz bz2 tar cab iso img rtf doc docm xls xlsm pdf chm url").split()
nomes = z.namelist()
for i in z.infolist():
    n = i.filename
    if i.flag_bits & 1: sys.exit("tem senha: " + n)
    if i.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED): sys.exit("compactação incomum: " + n)
    if not n.isascii() or n.startswith("/") or ".." in n or "\\" in n: sys.exit("nome incomum: " + n)
    if n == "falloutwHR.exe": continue
    if not n.startswith(pasta): sys.exit("fora da pasta do mod: " + n)
    if n.lower().rsplit(".", 1)[-1] in proibidos: sys.exit("tipo que o Nexus ou o antivírus estranha: " + n)
    c = z.read(i)[:8]
    if c[:2] in (b"MZ", b"PK", b"#!") or c[:4] in (b"Rar!", b"7z\xbc\xaf", b"\x7fELF", b"{\\rt"): sys.exit("conteúdo de outro tipo: " + n)
for n in ("falloutwHR.exe", pasta + "LEIA-ME.txt", pasta + "CREDITOS.txt", pasta + "dados/TEXT/PORTUGUESE/GAME/MODPTBR.MSG"):
    if n not in nomes: sys.exit("falta: " + n)
d = z.read("falloutwHR.exe")
pe = int.from_bytes(d[60:64], "little"); n = int.from_bytes(d[pe+6:pe+8], "little"); o = pe + 24 + int.from_bytes(d[pe+20:pe+22], "little")
fim = 0
for k in range(n):
    s = d[o+40*k:o+40*k+40]
    if s[:1] == b"/": sys.exit("seção do executável com nome comprido: " + s[:8].decode())
    fim = max(fim, int.from_bytes(s[16:20], "little") + int.from_bytes(s[20:24], "little"))
if fim != len(d): sys.exit("dados soltos no fim do executável: %d bytes" % (len(d) - fim))
if b"SELFTEST" in d: sys.exit("o executável é o do robô de teste")
P
ok

G=$T/Fallout; mkdir -p "$G/DATA/SAVEGAME/SLOT01"
ln -s "$(readlink -f "$(achar MASTER.DAT)")" "$G/MASTER.DAT"; ln -s "$(readlink -f "$(achar CRITTER.DAT)")" "$G/CRITTER.DAT"
sed -E 's/^(master|music|sndfx|speech)_volume=.*/\1_volume=22281\r/; s/^language=.*/language=english\r/; s/^subtitles=.*/subtitles=0\r/; s/^running=.*/running=0\r/' "$(achar fallout.cfg)" > "$G/fallout.cfg"
echo original > "$G/falloutwHR.exe"; echo jogo > "$G/DATA/SAVEGAME/SLOT01/SAVE.DAT"
valor() { sed -n "s/^$1=//p" "$G/fallout.cfg" | tr -d '\r' | head -1; }
abrir() { # segundos
    (cd "$G" && "$WINE" falloutwHR.exe >/dev/null 2>&1 &)
    sleep "$1"
    # O pedido se perde se a janela ainda não existe.
    for _ in $(seq 12); do
        "$WINE" taskkill /IM falloutwHR.exe >/dev/null 2>&1
        for _ in $(seq 10); do pgrep -f falloutwHR.exe >/dev/null || return 0; sleep 1; done
    done
    pkill -9 -f falloutwHR.exe; falha "o jogo não fechou"
}

passo "Extrair por cima do jogo"
unzip -qo "$ZIP" -d "$G" || falha "o ZIP não abriu"; ok

passo "Primeira abertura"
abrir 25
[ -f "$G/$PASTA/fallout-ptbr.ini" ] || falha "o jogo não criou o fallout-ptbr.ini na pasta do mod"
[ ! -e "$G/$PASTA/falha-ptbr.txt" ] || falha "o jogo fechou sozinho: $(cat "$G/$PASTA/falha-ptbr.txt")"
[ "$(valor language)" = english ] || falha "o idioma do fallout.cfg mudou para $(valor language)"
[ "$(valor subtitles)$(valor running)$(valor master_volume)" = 1126000 ] || falha "legendas, correr ou volume não foram ajustados"; ok

passo "Abrir de novo, com registro"
sed -i 's/^LOG=0/LOG=1/' "$G/$PASTA/fallout-ptbr.ini"; sed -i 's/^subtitles=1/subtitles=0/' "$G/fallout.cfg"
abrir 25
grep -q "mod: portuguese, own folder" "$G/$PASTA/registro-ptbr.txt" || falha "o jogo não usou os textos da pasta do mod"
grep -q "closed" "$G/$PASTA/registro-ptbr.txt" || falha "o jogo não fechou normalmente"
[ "$(valor subtitles)" = 0 ] || falha "o jogo mudou uma escolha do jogador"; ok

passo "Atualizar por cima"
unzip -qo "$ZIP" -d "$G"; grep -q '^LOG=1' "$G/$PASTA/fallout-ptbr.ini" || falha "os ajustes do jogador se perderam"; ok

# O AUTOMAP.DB é do jogo: o original também cria.
passo "Remover"
rm -rf "${G:?}/$PASTA"; echo original > "$G/falloutwHR.exe"
SOBRA=$(cd "$G" && find . \( -type f -o -type l \) | grep -vxE './(MASTER.DAT|CRITTER.DAT|fallout.cfg|falloutwHR.exe|DATA/SAVEGAME/SLOT01/SAVE.DAT|DATA/MAPS/AUTOMAP.DB)')
[ -z "$SOBRA" ] || falha "sobrou arquivo do mod: $SOBRA"
[ "$(cat "$G/DATA/SAVEGAME/SLOT01/SAVE.DAT")" = jogo ] || falha "o jogo salvo foi alterado"; ok
echo "Pacote aprovado."
