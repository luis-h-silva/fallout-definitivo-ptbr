# Como ajudar

**Achou um problema?** Abra uma [issue](../../issues/new/choose). Se o jogo fechou sozinho, mande o `falha-ptbr.txt`, que fica na pasta do mod, `Versao Definitiva PT-BR`.

**Quer corrigir um texto?** Os arquivos estão em `dados/DATA/TEXT/PORTUGUESE`. Eles são `cp1252` com fim de linha do Windows, então não salve em UTF-8. Não mude o número entre chaves no começo da linha: é por ele que o jogo acha a frase. Antes de enviar, rode a conferência:

```bash
python3 ferramentas/validar.py PASTA/TEXT/ENGLISH dados/DATA/TEXT/PORTUGUESE
```

**Quer mexer no motor?** Veja [docs/COMPILAR.md](docs/COMPILAR.md). Mudança em leitura de arquivo, mapa, combate ou tela precisa passar no robô de teste:

```bash
./ferramentas/robo.sh /caminho/do/Fallout 1 0-66
```

Correção que serve para qualquer idioma ajuda mais gente se for enviada também ao [Fallout Community Edition](https://github.com/alexbatalov/fallout1-ce).

**Regras**

- Nada de arquivo original do jogo: executável, música, vídeo, mapa ou `.DAT`.
- Usou trabalho de outra pessoa? Diga de quem é, o link e a licença. O crédito entra em `pacote/CREDITOS.txt`.
- O que você enviar segue a licença da pasta, conforme o [LICENSE.md](LICENSE.md).
