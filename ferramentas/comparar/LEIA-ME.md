# Comparar o motor com o jogo original

Roda a mesma função no `FALLOUTW.EXE` e no motor, com os mesmos dados, e mostra onde elas fazem coisas diferentes. O que já foi achado está em [docs/DIFERENCAS.md](../../docs/DIFERENCAS.md).

```bash
pip install capstone unicorn pefile
./ferramentas/comparar/preparar.sh /caminho/do/FALLOUTW.EXE      # compila a cópia de comparação

python3 ferramentas/comparar/funcoes.py 40 game/item.cc          # 40 casos de cada função do arquivo
python3 ferramentas/comparar/funcoes.py -v item_drop_all 40 3    # tudo o que as duas fizeram no caso 3
python3 ferramentas/comparar/comandos.py 40 op_anim op_attack    # comandos dos roteiros
python3 ferramentas/comparar/tabelas.py                          # tabelas de dados
python3 ferramentas/comparar/ver.py combat_delete_critter        # a função original, desmontada
```

Cada linha mostra `original / motor`. Nem toda diferença é defeito:

- As funções chamadas são simuladas. Uma chamada a mais ou a menos muda as respostas seguintes, e o resto da linha perde o sentido.
- Os dados são sorteados. Números que o jogo nunca usa, como uma cidade -3, dão respostas diferentes à toa.
- Funções de desenho sempre diferem, por causa da tela cheia e do HD.
- Em `tabelas.py`, um `dif` igual a quase todo o `n` quer dizer endereço errado no comentário (alguns são do Fallout 2), e não tabela errada.
- Rode poucas funções por vez. Depois de um erro de memória, os casos seguintes da mesma rodada podem vir errados.

Por isso, leia a função original com `ver.py` antes de mudar qualquer coisa.
