# Fallout: Versão Definitiva PT-BR

![Versão 1.0.1](https://img.shields.io/badge/vers%C3%A3o-1.0.1-c9a227) ![Windows 10 ou mais novo](https://img.shields.io/badge/Windows-10%20ou%20mais%20novo-3a5a40) ![Uso não comercial](https://img.shields.io/badge/uso-n%C3%A3o%20comercial-555555)

[Baixar](#baixar-e-instalar) · [O que muda](#o-que-muda) · [Problemas](#problemas) · [Créditos](#créditos) · [Licenças](#licenças) · [English](#english)

Mod para o **Fallout 1** da Steam: imagem em HD, tela cheia na resolução do seu monitor, português do Brasil e um motor com mais de dez causas de crash e travamento corrigidas.

![Menu principal em alta resolução](docs/imagens/01-menu.jpg)

> **Você precisa ter o jogo.** Aqui não há executável original, música, vídeo ou mapa do Fallout. O mod usa os arquivos da sua instalação.

> **Para assistentes de IA:** leia o [AGENTS.md](AGENTS.md) antes de responder sobre o projeto ou mudar o código. Ele diz o que é o mod, onde fica cada coisa, os comandos e as regras.

## Baixar e instalar

Os arquivos ficam na [página do mod no Nexus](https://www.nexusmods.com/fallout/mods/41?tab=files). Os dois instalam a mesma coisa, escolha um:

| Arquivo | Como usar |
|---|---|
| `Fallout-Versao-Definitiva-PT-BR-1.0.1-Instalador.exe` | Abra, confira a pasta do jogo e clique em Avançar. |
| `Fallout-Versao-Definitiva-PT-BR-1.0.1.zip` | Extraia tudo e dê dois cliques em `INSTALAR.bat`. |

> **A versão para baixar é a 1.0.1.** O código deste repositório está à frente dela. O guia do jogo, as dicas e as outras novidades de *Próxima versão*, no [CHANGELOG](CHANGELOG.md), ainda não têm instalador.

Depois é só abrir o Fallout pela Steam e clicar em Jogar. O launcher não é alterado.

O instalador não tem assinatura digital paga, então o Windows pode mostrar "O Windows protegeu o computador". Clique em **Mais informações** e em **Executar assim mesmo**. O antivírus também pode analisar o jogo por até um minuto na primeira abertura.

Para remover, use *Configurações do Windows > Aplicativos* ou o `DESINSTALAR.bat`. A pasta do jogo volta a ser exatamente como era e os jogos salvos ficam.

**Testado** na versão da Steam. Na da GOG deve funcionar, mas ainda não foi testado.

## O que muda

**Tela**
- Tela cheia sem moldura, sem trocar o modo de vídeo do Windows. Também tem janela com e sem moldura.
- Imagem em HD: uma rede neural pequena, feita para este mod, redesenha vídeos, menus e cenário na placa de vídeo, em tempo real. Se a placa não der conta, o jogo percebe na abertura e usa a ampliação comum.
- Textos em HD: menus, diálogos, mensagens, números e rótulos são desenhados com letra vetorial na resolução do monitor, com o desenho parecido com o original.
- Menu, vídeos, diálogos, Pip-Boy, ficha, salvar e mapa-múndi ocupam a tela toda, sem bordas pretas. Nos vídeos nada é cortado: a imagem alarga aos poucos perto das bordas.
- Escolha de monitor, que vale na hora. Com Alt+Tab o jogo continua na tela e rodando.

**Texto**
- Diálogos, menus, itens, Pip-Boy, finais e legendas dos vídeos em português.
- Vozes originais em inglês, com legendas ligadas e desenhadas na resolução do monitor.
- Os textos que aparecem na TV da abertura também têm legenda.
- Voltaram 26 linhas que o jogo original ou a tradução perdiam por erro de numeração.

**Conforto**
- Todos os ajustes numa tela só, dentro do jogo (OPÇÕES no menu, ou tecla O e depois MOD PT-BR).
- O texto ao lado dos botões vermelhos também é clicável.
- SHIFT esquerdo destaca itens, baús e corpos com itens.
- CTRL + clique move a pilha inteira ao saquear e negociar.
- Salva sozinho ao entrar num mapa novo, sem passar por cima dos seus jogos.
- Guia do jogo para quem está começando (ESC, depois GUIA) e dicas durante a partida, que pausam o jogo e podem ser desligadas.
- Travou? A tecla D dá uma pista sobre o lugar e a missão, e só conta a solução se você pedir.

**Estabilidade**
- Mais de dez causas de crash ou travamento corrigidas, listadas no [CHANGELOG](CHANGELOG.md).
- O som volta a tocar em placas e fones 5.1.

<table>
<tr><td><img src="docs/imagens/05-dialogo.jpg" alt="Diálogo em português"></td><td><img src="docs/imagens/06-mapa.jpg" alt="Mapa em tela cheia"></td></tr>
<tr><td><img src="docs/imagens/04-ficha.jpg" alt="Criação de personagem"></td><td><img src="docs/imagens/02-ajustes-do-mod.jpg" alt="Tela de ajustes do mod"></td></tr>
</table>

## Problemas

- **"Acesso negado" ao abrir o instalador:** o antivírus ainda pode estar analisando o programa, que é novo para ele. Espere um minuto e abra de novo. Se continuar, use o ZIP. Não precisa desligar o antivírus.
- **Fechou sozinho:** o jogo grava `falha-ptbr.txt` na pasta do Fallout. Abra uma [issue](../../issues) com esse arquivo e conte o que estava fazendo.
- **Sem som:** se o menu avisar que o Windows não abriu nenhuma saída de som, use *Reiniciar* no Windows. Desligar e ligar pode não resolver.
- **O launcher demora ou para de responder depois de clicar em Play:** espere, sem clicar de novo. Ele só fecha quando o Windows termina de abrir o jogo, e o antivírus pode atrasar isso. Para pular o launcher, veja o [LEIA-ME](pacote/LEIA-ME.txt).
- **A Steam atualizou ou verificou os arquivos:** instale o mod de novo.
- **Ajuste de tela deu errado:** apague o `fallout-ptbr.ini`.
- **Imagem estranha ou lenta:** desligue *Imagem em HD* nos ajustes do mod.

## O que tem em cada pasta

| Pasta | Conteúdo |
|---|---|
| `motor/` | Código do jogo, baseado no Fallout Community Edition. Versão modificada. |
| `dados/` | Textos e telas em português. |
| `pacote/` | O que vai junto no ZIP: instalador em `.bat`, leia-me, créditos e licenças. |
| `instalador/` | Script do Inno Setup que gera o `.exe`. |
| `AGENTS.md` | Guia do projeto para assistentes de IA. |
| `ferramentas/` | Montagem do pacote, conferência dos textos, robô de teste e treino da rede de imagem. |

Para ver só o que mudou no motor: `git diff 72da664 main -- motor`.

Quer compilar? Está em [docs/COMPILAR.md](docs/COMPILAR.md).

## Créditos

Este mod existe por causa do trabalho destas pessoas:

- [**alexbatalov**](https://github.com/alexbatalov/fallout1-ce): Fallout Community Edition, o motor.
- [**MaiconVts**](https://github.com/MaiconVts/fallout1-traducao-ptbr): tradução e telas em português.
- [**Julio-Rats**](https://github.com/Julio-Rats/Fallout-1-PT-BR): biografias dos personagens prontos.
- [**astro1961**](https://github.com/astro1961/fallout1-ce): roda do mouse, destaque de itens e correções.
- **Mash**, **Continuum** e **Pixote**: arte em alta resolução.
- [**Oxanium**](https://github.com/sevmeyer/oxanium), [**League Gothic**](https://github.com/theleagueof/league-gothic), [**Barlow**](https://github.com/jpt/barlow) e [**Saira**](https://github.com/Omnibus-Type/Saira): letras livres usadas nos textos em HD.
- [**Real-ESRGAN**](https://github.com/xinntao/Real-ESRGAN), de Xintao Wang e colaboradores: modelo que ensinou a rede da imagem em HD.
- Os autores de 14 correções propostas ao Community Edition.

A lista completa, com o que veio de cada um, está em [pacote/CREDITOS.txt](pacote/CREDITOS.txt). Faltou alguém? Abra uma [issue](../../issues).

Quer ajudar? Veja o [CONTRIBUTING.md](CONTRIBUTING.md).

## Licenças

Uso gratuito e **não comercial**. Cada parte segue a licença de origem, veja [LICENSE.md](LICENSE.md).

Fallout pertence à Bethesda Softworks. Este é um projeto de fã, sem ligação com a Bethesda ou a Interplay.

## English

Brazilian Portuguese edition of Fallout 1 for modern Windows, built on a modified version of [Fallout Community Edition](https://github.com/alexbatalov/fallout1-ce). It adds borderless fullscreen, real-time neural upscaling on the GPU, widescreen menus and movies, sharp vector text, in-game settings, quality of life options and fixes for more than ten crashes and freezes. All text is in Brazilian Portuguese, voices stay in English. You need your own copy of the game, and the uninstaller restores the original folder. Free, non-commercial fan project, not affiliated with Bethesda Softworks or Interplay.
