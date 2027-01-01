# Guia do projeto para assistentes de IA

Leia este arquivo antes de responder sobre o projeto ou mudar qualquer coisa nele.

## O que é

**Fallout: Versão Definitiva PT-BR** é um mod gratuito, de fã, para o Fallout 1 (1997) no Windows atual. Ele troca o executável do jogo por uma versão modificada do [Fallout Community Edition](https://github.com/alexbatalov/fallout1-ce) (C++ e SDL2) e instala textos e telas em português do Brasil.

- **Para quem:** quem já tem o Fallout 1, principalmente pela Steam, e quer jogar em português, em tela cheia e sem travar.
- **O que não é:** o jogo completo. Não há executável original, música, vídeo, mapa ou arquivo `.DAT` aqui, e eles não podem ser adicionados.
- **Situação:** versão 1.1.0. Testada no Windows 10 com a versão da Steam. A da GOG não foi testada.
- **Download:** [página do mod no Nexus](https://www.nexusmods.com/fallout/mods/41).
- **Idioma:** documentação, commits e textos do jogo em português do Brasil. Comentários no código em inglês, como no projeto original. Os trechos deste mod são marcados com `// PT-BR:`.

## Onde fica cada coisa

| Caminho | Conteúdo |
|---|---|
| `motor/` | Código do jogo. O primeiro commit deste repositório (`72da664`) guarda o Community Edition sem mudanças, na versão `0609bcf` dele. |
| `dados/DATA/` | Textos (`TEXT/PORTUGUESE`), telas com texto traduzido (`ART/INTRFACE` e `ART/SPLASH`) e biografias (`PREMADE`). |
| `pacote/` | Leia-me, créditos e licenças que vão no ZIP, dentro da pasta do mod. |
| `ferramentas/` | `montar.sh` (compila e empacota), `validar.py` (confere os textos), `robo.sh` (teste automático do jogo), `telas.sh` (abre cada tela e confere imagem e velocidade), `testar_pacote.sh` (confere o ZIP, instala, abre e remove numa cópia do jogo), `holodiscos.py` (quebra as linhas dos holodiscos na largura da tela), `arte_ajuda.py`, `arte_bilhete.py` e `arte_abertura.py` (telas com texto desenhado), `hd/` (treino da rede de imagem e tabela de rótulos), `comparar/` (roda a mesma função no `FALLOUTW.EXE` e no motor e mostra a diferença). |
| `docs/` | `COMPILAR.md`, `VARREDURA.md` (o que o robô achou), `DIFERENCAS.md` (o que é diferente do jogo original, separado entre erro e mudança consciente) e imagens. |
| `saida/` | Gerado. Fica fora do Git. |

Partes do motor que são deste mod:

| Arquivo em `motor/src/` | Função |
|---|---|
| `plib/gnw/svga.cc` | Janela, tela cheia, ampliação e composição do quadro final. |
| `plib/gnw/hd.cc` | Rede neural que amplia a imagem em OpenGL 3.0. Só recalcula as áreas que mudaram. |
| `plib/gnw/textmap.cc` | Anota cada texto que o jogo desenha e acompanha as cópias entre buffers. Nunca descarta texto de janela aberta. Sabe quais pixels de cada texto ainda estão na tela, para não misturar o antigo com o novo. |
| `plib/gnw/hdtext.cc` | Desenha esses textos com letra vetorial. A escala de cada fonte fica na tabela `HdWordFont`. |
| `game/hdlabels.cc`, `game/hdlabels_data.h` | Rótulos que são parte das imagens. O segundo arquivo é gerado por `ferramentas/hd/rotulos.py`: não edite à mão. |
| `game/modopt.cc`, `game/modcfg.cc` | Tela de ajustes do mod, leitura do `fallout-ptbr.ini`, pasta do mod, primeira abertura e número da versão (`MOD_VERSION`). |
| `plib/db/db.cc` | `db_set_mod_path()`: os arquivos do mod são lidos primeiro, sem substituir os do jogo. |
| `plib/gnw/winmain.cc` | Início do programa: espera a cópia anterior fechar, ou mostra a que já está aberta, e grava o `falha-ptbr.txt` se o jogo cair. |
| `game/intface.cc` | `intface_fix_hand()` põe na mão do personagem a arma escolhida no painel. Sem isso, o ataque à distância não começa e o jogo não avisa. |
| `plib/gnw/input.cc` | Digitação com acentos. Vale só enquanto um campo está aberto (`gIsTextInput`). |
| `game/guide.cc` | Guia do jogo e dicas. Os textos ficam em `MODPTBR.MSG` (600 a 813), e o que já foi mostrado, em `TIPS_SEEN` no `fallout-ptbr.ini`. A dica pausa o jogo e não pode aparecer com outra janela aberta. |
| `game/hints.cc` | Tecla D, "e agora?". Cada pista tem uma condição e três textos em `MODPTBR.MSG` (1000 + 3 × número): título, pista e solução. Vale a primeira da lista que servir. Antes de escrever uma, confira no roteiro do jogo que valor a missão recebe de verdade: várias nunca são marcadas. |
| `selftest.cc` | Robô de teste. Só entra na compilação com `-DSELFTEST=ON`. |

## Comandos

```bash
./ferramentas/montar.sh                                   # compila para Windows e gera o ZIP em saida/
python3 ferramentas/validar.py INGLES dados/DATA/TEXT/PORTUGUESE   # confere os textos
./ferramentas/robo.sh /caminho/do/Fallout 1 0-65          # percorre os mapas com ASAN e UBSAN
./ferramentas/telas.sh /caminho/do/Fallout                # abre cada tela e confere letra antiga, menu e velocidade
./ferramentas/testar_pacote.sh saida/ARQUIVO.zip /caminho/do/Fallout   # confere, instala, abre e remove no Wine
git diff 72da664 main -- motor                            # tudo o que mudou no motor
```

Pré-requisitos e opções do robô estão em [docs/COMPILAR.md](docs/COMPILAR.md).

## Regras

1. **Textos do jogo são `cp1252` com fim de linha do Windows.** Salvar em UTF-8 estraga os acentos. O número em `{número}{}{texto}` é a chave da frase: não mude, não repita. Preserve `%s` e `%d`. O `#` não é comentário para o jogo: tudo entre chaves é lido, mesmo com `#` na frente. Se o número se repete, vale o último.
2. **O texto precisa caber na caixa.** Encurte em vez de deixar cortar. A largura é a da fonte do jogo, não a do editor.
3. **A imagem do jogo é de 8 bits com paleta.** Desenhe nos buffers originais. O HD é aplicado depois, em `svga.cc`.
4. **Confira limites de memória.** O código de 1997 escreve fora do lugar em vários pontos, e foi essa a causa da maioria dos crashes. Mudança em leitura de arquivo, mapa, combate, conversa ou tela precisa passar no robô sem erro do ASAN.
5. **Não quebre jogo salvo.** O formato é o do jogo original.
   **Regra do jogo segue o original.** O motor tem trechos copiados errado. Os comentários `// 0x4XXXXX` são o endereço da função no `FALLOUTW.EXE`: na dúvida, leia a função lá com `ferramentas/comparar/ver.py`. Mudou de propósito? Anote o motivo no código e em `docs/DIFERENCAS.md`.
6. **Tela que espera usa `wait_for_tick`**, nunca um laço vazio. Assim o cursor continua andando na velocidade normal.
7. **Opção nova vai para a tela de ajustes do mod**, em `modopt.cc`. Nada de tecla ou botão espalhado.
8. **O ZIP é simples de propósito.** Um executável (`falloutwHR.exe`) e a pasta `Versao Definitiva PT-BR`, com tudo o que é do mod. Nada de instalador, `.bat`, script, outro `.exe` ou arquivo compactado dentro: o Nexus põe o mod em quarentena. Só o `falloutwHR.exe` substitui um arquivo do jogo. O que for preciso mudar na configuração é feito em `modPrepareGame()`, e o idioma nunca é gravado no `fallout.cfg`.
9. **Crédito é obrigatório.** Trabalho de outra pessoa entra em `pacote/CREDITOS.txt` com nome, link e licença, e a licença vai para `pacote/licencas/`.
10. **Nada de uso comercial.** O motor segue a Sustainable Use License 1.0 e os textos, a CC BY-NC-SA 4.0. Veja [LICENSE.md](LICENSE.md).

## Termos

| No jogo original | Aqui |
|---|---|
| Vault | Refúgio |
| Vault Dweller | Habitante do Refúgio |
| Overseer | Supervisor |
| Water chip | Chip de água |
| Action Points (AP) | Pontos de Ação (PA) |

Nomes próprios, como Pip-Boy, Shady Sands e Junktown, ficam como no original.

## Onde continuar lendo

[README.md](README.md) para quem vai jogar, [CHANGELOG.md](CHANGELOG.md) para as mudanças, [CONTRIBUTING.md](CONTRIBUTING.md) para enviar correções e [pacote/CREDITOS.txt](pacote/CREDITOS.txt) para os créditos completos.
