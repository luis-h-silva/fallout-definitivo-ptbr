#!/bin/bash
# testar_instalador.sh INSTALADOR.exe PASTA_DO_JOGO : instala e remove o mod no
# Wine, em pastas falsas do jogo, e confere se tudo volta a ser como era.
#
# Para no primeiro resultado inesperado, dizendo o motivo, e termina com código 1.
# Assim uma pasta em que nada foi instalado nunca passa por "idêntica".
#
# Variáveis: WINE (wine), PWSH (pwsh), WINEPREFIX (saida/wine-instalador).
set -u
RAIZ=$(cd "$(dirname "$0")/.." && pwd)
PASSO="preparação"
LOG=""

falha() {
    echo
    echo "FALHOU em \"$PASSO\": $*" >&2
    [ -n "$LOG" ] && [ -s "$LOG" ] && { echo "Fim do registro ($LOG):" >&2; tail -8 "$LOG" | tr -d '\r' >&2; }
    exit 1
}

[ $# -eq 2 ] || { echo "Uso: $0 INSTALADOR.exe PASTA_DO_JOGO" >&2; exit 2; }
INSTALADOR=$(readlink -f "$1"); JOGO=$(readlink -f "$2")
PACOTE=$RAIZ/saida/pacote
WINE=${WINE:-wine}; PWSH=${PWSH:-pwsh}

# O instalador não abre sem tela e termina com o mesmo código de uma recusa.
if [ -z "${TESTE_COM_TELA:-}" ]; then
    command -v xvfb-run >/dev/null || falha "falta o xvfb-run (sudo apt install xvfb)"
    TESTE_COM_TELA=1 exec xvfb-run -a -s "-screen 0 1280x800x24" "$0" "$@"
fi

[ -f "$INSTALADOR" ] || falha "não achei o instalador: $1"
[ -f "$PACOTE/arquivos/fallout-ptbr.exe" ] || falha "não achei $PACOTE, rode antes ./ferramentas/montar.sh"
command -v "$WINE" >/dev/null || falha "não achei o Wine ($WINE)"
command -v "$PWSH" >/dev/null || falha "não achei o PowerShell ($PWSH)"
for f in FALLOUTW.EXE FalloutLauncher.exe f1_res.ini fallout.cfg; do
    [ -f "$JOGO/$f" ] || falha "falta $f em $JOGO"
done

export WINEPREFIX=${WINEPREFIX:-$RAIZ/saida/wine-instalador} WINEARCH=win32 WINEDEBUG=-all
T=$(mktemp -d); trap 'chmod -R u+w "$T"; rm -rf "$T"' EXIT
DOCS="Versao Definitiva PT-BR"

# Configuração de fábrica, para ver se o instalador muda só o que deve.
sed -E 's/(master|music|sndfx|speech)_volume=[0-9]+/\1_volume=22281/; s/language=portuguese/language=english/; s/subtitles=1/subtitles=0/; s/running=1/running=0/' \
    "$JOGO/fallout.cfg" > "$T/cfg"

novo() { # pasta
    rm -rf "$1"; mkdir -p "$1/DATA/ART/INTRFACE" "$1/DATA/SAVEGAME/SLOT01"
    cp "$JOGO"/{FALLOUTW.EXE,FalloutLauncher.exe,f1_res.ini} "$1/"; cp "$T/cfg" "$1/fallout.cfg"; chmod -R u+w "$1"
    echo x > "$1/MASTER.DAT"; echo x > "$1/CRITTER.DAT"; echo orig > "$1/falloutwHR.exe"
    echo painel > "$1/DATA/ART/INTRFACE/HR_IFACE_800.FRM"; echo jogo > "$1/DATA/SAVEGAME/SLOT01/SAVE.DAT"
}
soma() { (cd "$1" && find . -type f -exec md5sum {} + | sort -k2); }
guardar() { soma "$1" > "$T/antes"; }
igual() { # pasta
    soma "$1" | diff "$T/antes" - > "$T/dif" || { head -8 "$T/dif" >&2; falha "a pasta não voltou a ser como era ('<' é o que havia antes)"; }
}
instalado() { # pasta
    cmp -s "$1/fallout-ptbr.exe" "$PACOTE/arquivos/fallout-ptbr.exe" || falha "o executável do mod não está na pasta"
    # O launcher abre este, que só é trocado quando já existe.
    [ ! -e "$1/falloutwHR.exe" ] || cmp -s "$1/falloutwHR.exe" "$PACOTE/arquivos/fallout-ptbr.exe" || falha "o falloutwHR.exe não foi trocado pelo mod"
    [ -s "$1/_backup-ptbr/instalados.txt" ] || falha "a lista do que foi instalado não existe"
    grep -q "^language=portuguese" "$1/fallout.cfg" || falha "o idioma não foi mudado para português"
}
windows() { echo "Z:${1//\//\\}"; }
instalar() { # pasta código_esperado
    LOG=$T/instalar.log; rm -f "$LOG"
    timeout 180 "$WINE" "$INSTALADOR" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART "/DIR=$(windows "$1")" "/LOG=$(windows "$LOG")" >/dev/null 2>&1
    local rc=$?
    [ $rc -eq "$2" ] || falha "o instalador terminou com código $rc, o esperado era $2"
    [ "$2" -ne 0 ] || instalado "$1"
    LOG=""
}
remover() { # pasta
    local exe; exe=$(ls "$1/$DOCS/"unins*.exe 2>/dev/null | tail -1)
    [ -n "$exe" ] || falha "o desinstalador não existe"
    timeout 180 "$WINE" "$exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART >/dev/null 2>&1 || falha "o desinstalador terminou com código $?"
    # Ele continua o trabalho em uma cópia temporária.
    for _ in $(seq 1 60); do [ -e "$exe" ] || [ -d "$1/_backup-ptbr" ] || return 0; sleep .5; done
    falha "o desinstalador não terminou em 30 segundos"
}
bat() { # pasta [-Desinstalar]
    LOG=$T/bat.log
    "$PWSH" -NoProfile -File "$PACOTE/ferramentas/instalador.ps1" -SemPausa -Jogo "$@" > "$LOG" 2>&1 || falha "o instalador do .bat terminou com código $?"
    LOG=""
}
lista() { tr -d '\r' < "$1/_backup-ptbr/instalados.txt" | tr '/' '\\' | sort -f; }
passo() { PASSO=$1; printf '%s ... ' "$1"; }
ok() { echo "ok"; }

passo "[1/7] pasta nova"
A=$T/novo; novo "$A"; guardar "$A"; instalar "$A" 0; cp -r "$A" "$T/exe"; remover "$A"; igual "$A"; ok

passo "[2/7] mesmo resultado do .bat"
B=$T/bat; novo "$B"; bat "$B"; instalado "$B"
diff <(soma "$T/exe" | grep -v "$DOCS\|instalados.txt") <(soma "$B" | grep -v "instalados.txt") > "$T/dif" || { head -8 "$T/dif" >&2; falha "os dois instaladores deixam arquivos diferentes"; }
diff <(lista "$T/exe") <(lista "$B") > "$T/dif" || { head -8 "$T/dif" >&2; falha "as listas do que foi instalado são diferentes"; }
ok

passo "[3/7] por cima da versão antiga"
# Aqui o PowerShell escreve a lista com "/", no Windows ela tem "\".
sed -i 's#/#\\#g' "$B/_backup-ptbr/instalados.txt"
echo velho > "$B/DATA/velho.txt"; printf 'DATA\\velho.txt\r\n' >> "$B/_backup-ptbr/instalados.txt"
echo outro > "$B/DATA/SAVEGAME/SLOT01/SAVE.DAT"
instalar "$B" 0
[ ! -e "$B/DATA/velho.txt" ] || falha "o arquivo da versão antiga continua na pasta"
[ "$(cat "$B/DATA/SAVEGAME/SLOT01/SAVE.DAT")" = outro ] || falha "o jogo salvo foi alterado"
echo jogo > "$B/DATA/SAVEGAME/SLOT01/SAVE.DAT"
instalar "$B" 0; remover "$B"; igual "$B"; ok

passo "[4/7] espaço e acento no caminho, sem o executável HR"
C="$T/Jogos é ação/Fallout"; novo "$C"; rm "$C/falloutwHR.exe"; guardar "$C"
instalar "$C" 0; [ ! -e "$C/falloutwHR.exe" ] || falha "o falloutwHR.exe foi criado, mas não existia"
echo LOG > "$C/registro-ptbr.txt"; remover "$C"; igual "$C"; ok

passo "[5/7] recusa pasta errada e Fallout 2"
N=$T/nada; mkdir "$N"; guardar "$N"; instalar "$N" 1; igual "$N"
D=$T/f2; novo "$D"; echo > "$D/fallout2.exe"; guardar "$D"; instalar "$D" 1; igual "$D"; ok

passo "[6/7] arquivos somente leitura"
F=$T/leitura; novo "$F"; find "$F" -type f -exec chmod a-w {} +; guardar "$F"
# Só o conteúdo: a cópia de arquivos do Wine perde a marca, a do Windows mantém.
instalar "$F" 0; remover "$F"; igual "$F"
F=$T/leiturabat; novo "$F"; guardar "$F"; chmod a-w "$F"/{fallout.cfg,falloutwHR.exe} "$F/DATA/ART/INTRFACE/HR_IFACE_800.FRM"
bat "$F"; instalado "$F"; bat "$F" -Desinstalar; igual "$F"; ok

passo "[7/7] instalação interrompida no meio"
# Uma pasta com o nome de um arquivo do mod impede a cópia.
F=$T/meio; novo "$F"; guardar "$F"; mkdir -p "$F/DATA/TEXT/PORTUGUESE/GAME/WORLDMAP.MSG"
instalar "$F" 5; rm -rf "$F/DATA/TEXT"; igual "$F"; ok

echo "Instalador aprovado."
