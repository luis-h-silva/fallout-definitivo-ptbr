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

Percorre os 66 mapas, conversa com os NPCs escolhendo respostas ao acaso, luta, mexe nos menus, salva e carrega. Roda com verificação de memória.

```bash
sudo apt install clang xvfb
./ferramentas/robo.sh /caminho/do/Fallout 1 0-65
```

O primeiro número é a semente: a mesma semente repete as mesmas escolhas. O segundo é o intervalo de mapas. A pasta do jogo não é alterada, o teste usa uma cópia.

O intervalo precisa ser no formato `0-65`. Com outro formato ele para na hora, com código 2. No fim, `SELFTEST DONE` mostra quantos mapas foram testados, e o código é 1 se algum falhou ou se nenhum rodou.

| Variável | Efeito |
|---|---|
| `SELFTEST_HEAP=1` | Cada imagem em um bloco próprio de memória, para achar escrita fora do lugar. |
| `SELFTEST_EDGE=1` | Mouse parado na última linha do mapa boa parte do tempo. |
| `SELFTEST_VALIDATE=1` | Confere a memória das imagens a cada operação. |
| `SELFTEST_SOUNDS=1` | Em vez dos mapas, lê todos os sons, mapas, scripts e telas dos dois jeitos que o jogo usa e compara. |
| `SELFTEST_LETTERS=1` | Acusa letra antiga na tela com o HD de textos ligado (`HD_FORCE=1` sem placa de vídeo). Pinta a letra original com uma cor reservada e procura sobras em cada quadro. Grava `letras-NNN.bmp`, que tem arte do jogo e não vai para o Git. |
| `SELFTEST_AIM=1` | Em cada mapa, confere se o clique em cada pixel de cada personagem acerta esse personagem. |
| `SELFTEST_SHOOT=3` | Três lutas por mapa, atirando como o jogador. Avisa quando um tiro possível não sai. |
| `SELFTEST_ARMED=1` | Joga com arma na mão e confere se o personagem está com a arma do painel. |
| `SELFTEST_INTERRUPT=1` | Troca de mão no meio de outros movimentos. |
| `SELFTEST_TOUR=maps` | Em vez de conversar e lutar, olha e usa cada objeto de cada mapa e tenta as perícias em portas, baús e personagens. |
| `SELFTEST_TOUR=items` | Põe cada item do jogo no inventário, examina, usa e equipa. |
| `SELFTEST_TOUR=world` | Viaja pelo mapa-múndi, com encontros e entrada nos lugares. |
| `SELFTEST_TOUR=battles` | Seis lutas por mapa entre personagens sorteados. Tira gente no meio da luta, mata, passa dias e conta os itens dos corpos. |
| `SELFTEST_TOUR=party` | Ian, Tycho, Katja e Dogmeat passam por todos os mapas, com lutas, salvando e carregando também no meio da luta. |
| `SELFTEST_TOUR=windows` | Arrasta itens ao acaso no inventário, em baús, corpos e roubos, e confere que nada some nem aparece. A troca é conferida nas conversas. |
| `SELFTEST_TOUR=arrivals` | Chega por todas as saídas de mapa e elevadores, com companheiros, e confere que ninguém fica preso. |
| `SELFTEST_TOUR=carry` | Põe um item de cada tipo na mochila, salva, carrega e compara. |
| `SELFTEST_TOUR=spots` | Confere os lugares para onde os roteiros levam o jogador. A lista vem de `/tmp/spots.txt`, com mapa, hexágono, andar e roteiro em cada linha. |
| `SELFTEST_TOUR=beds` | Acerta o relógio para a noite em cada mapa e mostra quem anda até a cama e quem aparece lá. |
| `SELFTEST_TOUR=fixes` | Confere algumas correções dos roteiros funcionando: Jarvis, Destroçador e as fechaduras com falha crítica. |
| `SELFTEST_TOUR=story` | Joga a história principal até o final, salvando e carregando no caminho. Com `SELFTEST_MAPS=1-65`, a Catedral vem antes da Base Militar. |
| `SELFTEST_TOUR=hints` | Confere os textos da tecla D e pede uma pista em cada mapa. |
| `SELFTEST_TOUR=memory` | Repete mapas, conversas e salvamentos oito vezes e mostra a memória em uso depois de cada volta. |
| `SELFTEST_TOUR=load` | Carrega o salvamento automático que já está na pasta. |
| `SELFTEST_IN=2` | Joga com essa inteligência. |
| `SELFTEST_OLDLOAD=1` | Carrega como o jogo original, sem a memória dos roteiros, para comparar. |
| `SELFTEST_ANSWERS="lista fala resposta resposta"` | Mostra essa fala com essas respostas em qualquer conversa. |
| `SELFTEST_PICTURES=nome` | Grava a foto das telas cujo nome começa assim. |
| `SELFTEST_TOUR=endings` | Passa todos os vídeos e finais com combinações ao acaso. |
| `SELFTEST_TIPS=1` | Mostra as dicas uma atrás da outra, sem esperar a hora de cada uma. |
| `SCENE="MAPA.MAP Nome"` | Sem robô: abre o mapa já na conversa com o personagem. Com `@death`, abre a tela de morte. Com `@speech`, mostra falas sobrepostas e na borda da tela. |

No fim, leia também o `registro-ptbr.txt` da pasta do teste. O que o robô já achou, e o que é defeito do jogo original, está em [VARREDURA.md](VARREDURA.md).

## Robô de telas

O robô acima procura crash e erro de memória, e não olha a imagem. Este abre cada tela do menu e do jogo e confere o que se vê:

```bash
sudo apt install xvfb
./ferramentas/telas.sh /caminho/do/Fallout
```

Reprova se aparecer letra antiga com o HD de textos ligado, se o menu mudar depois de passar por outra tela, ou se alguma tela ficar abaixo de 30 quadros por segundo (`MINIMO` muda o limite). A velocidade é medida em 640x480 e sem o HD, porque sem placa de vídeo a rede de HD roda no processador e é só ele que se mede. As fotos ficam em `saida/telas-*`, têm arte do jogo e não vão para o Git.
