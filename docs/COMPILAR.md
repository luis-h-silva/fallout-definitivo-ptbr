# Compilar

O executável de Windows é gerado no Linux (ou no WSL) com o MinGW. O CMake baixa SDL2, adecode e fpattern sozinho.

```bash
sudo apt install cmake git zip g++-mingw-w64-i686
./ferramentas/montar.sh
```

O resultado fica em `saida/`: a pasta `pacote/`, com o que vai para o jogador, e o ZIP.

## Instalador .exe

No Windows, com o [Inno Setup 6.7](https://jrsoftware.org/isinfo.php) ou mais novo, depois do passo anterior:

```bat
ISCC.exe instalador\fallout-ptbr.iss
```

Ele usa `saida/pacote` e segue as mesmas regras do `INSTALAR.bat`. Um consegue atualizar ou remover o que o outro instalou.

## Testar o instalador

```bash
sudo apt install wine xvfb
./ferramentas/testar_instalador.sh INSTALADOR.exe /caminho/do/Fallout
```

Instala, atualiza e remove o mod em pastas falsas, com o `.exe` e com o `.bat`, e confere se tudo volta a ser como era. Precisa do [PowerShell](https://learn.microsoft.com/powershell/) e de `saida/pacote`, criado pelo `montar.sh`. Para no primeiro resultado inesperado, com o motivo, e termina com código 1. Da pasta do jogo, só lê quatro arquivos pequenos. `WINE`, `PWSH` e `WINEPREFIX` mudam os programas e a pasta do Wine.

## Conferir os textos

```bash
python3 ferramentas/validar.py PASTA/TEXT/ENGLISH dados/DATA/TEXT/PORTUGUESE
```

A pasta em inglês sai do `MASTER.DAT` da sua cópia do jogo. Os textos são `cp1252`, com fim de linha do Windows. Não salve em UTF-8.

## Robô de teste

Percorre os 67 mapas, conversa com os NPCs escolhendo respostas ao acaso, luta, mexe nos menus, salva e carrega. Roda com verificação de memória.

```bash
sudo apt install clang xvfb
./ferramentas/robo.sh /caminho/do/Fallout 1 0-66
```

O primeiro número é a semente: a mesma semente repete as mesmas escolhas. O segundo é o intervalo de mapas. A pasta do jogo não é alterada, o teste usa uma cópia.

| Variável | Efeito |
|---|---|
| `SELFTEST_HEAP=1` | Cada imagem em um bloco próprio de memória, para achar escrita fora do lugar. |
| `SELFTEST_EDGE=1` | Mouse parado na última linha do mapa boa parte do tempo. |
| `SELFTEST_VALIDATE=1` | Confere a memória das imagens a cada operação. |
| `SELFTEST_SOUNDS=1` | Em vez dos mapas, lê todos os sons, mapas, scripts e telas dos dois jeitos que o jogo usa e compara. |
