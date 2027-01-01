# Varredura do jogo inteiro

O que o robô de teste e a conferência dos textos acharam no jogo todo, com a gravidade e a situação de cada caso. Atualizada em 01/01/2027, com o código que vai para a próxima versão. Os comandos estão em [COMPILAR.md](COMPILAR.md#robô-de-teste).

## O que foi percorrido

| Parte | Quanto |
|---|---|
| Conversas e lutas | 66 mapas, mais de 1.100 conversas, respostas ao acaso, salvando e carregando em cada mapa |
| Lutas entre personagens | seis por mapa, com gente retirada no meio da luta e dias passando depois |
| Companheiros | os quatro em todos os mapas, com lutas, mortes, e salvando e carregando no meio da luta |
| Chegadas | as 146 saídas de mapa e paradas de elevador, com companheiros: ninguém chega dentro de parede |
| Janelas de itens | inventário, baús, corpos, roubo e troca em todos os mapas, arrastando ao acaso: nada some, nada aparece, e a classe de armadura acompanha a armadura |
| Objetos | 66 mapas, 5.621 objetos: olhar, usar, abrir, pegar, e as perícias em portas, baús e personagens |
| Itens | os 242 itens do jogo: examinar, usar, equipar |
| Viagens | 150 pelo mapa-múndi, com encontros e entrada nas cidades |
| Vídeos e finais | 13 vídeos e 60 combinações de final |
| Telas | 64 telas do menu e do jogo, com foto, letra e velocidade |
| Salvar e carregar | em cada um dos 66 mapas, o estado de tudo (pessoas, itens, variáveis de missão, memória dos roteiros) comparado antes e depois |
| Pouca inteligência | as conversas dos 66 mapas com inteligência 2, 4 e 5, além da normal |
| Roteiros | os 950 do jogo lidos por um programa, à procura de condições impossíveis, respostas que levam ao lugar errado e funções com o tipo errado |
| Chegada por roteiro | os 207 lugares para onde um roteiro leva o jogador: nenhum é parede ou buraco fechado |
| Textos | 36.324 linhas, comparadas uma a uma com o inglês |

O robô roda com verificação de memória. Resultado: nenhum crash, nenhum travamento, nenhum texto faltando. Os defeitos abaixo foram corrigidos, e a varredura foi refeita depois.

## Defeitos corrigidos

| Gravidade | Onde | O que acontecia |
|---|---|---|
| Alta | Lutas longas | O jogo ficava mais lento a cada movimento do mouse. O número no cursor (custo em pontos de ação, chance de acerto) era guardado de novo e nunca saía da lista de textos em HD. Em lutas grandes passava de mil cópias. |
| Alta | Mapa de cidade, ao sair do jogo | Chegar numa cidade já visitada e sair do jogo (F10 ou CTRL+Q) no mapa dela lia memória errada, porque o número da cidade não era preenchido. Podia travar na saída. O defeito era do original. |
| Alta | Armadilhas e outros roteiros do chão | Um roteiro que se apaga ao ser pisado quebrava a lista que o jogo estava percorrendo. Podia travar depois, sem ligação aparente. O defeito era do original. |
| Alta | Armadilha no começo de uma luta | O jogo apagava o autor do dano e depois fazia a conta com ele. Podia travar. O defeito era do original. |
| Média | Escolha de vantagem | Sem nenhuma vantagem disponível, a tela usava a posição -1 da lista. Agora a escolha fica guardada para o próximo nível. O defeito era do original. |
| Média | "Perguntar sobre", com Butch, Decker, Loxley e crianças do Hub | "Mercado", "loja", "comerciantes" e outras palavras em português não davam resposta. Só o nome em inglês servia. Agora os dois servem. |
| Média | Luta com o Gizmo | As seis falas dele ao fugir apareciam em inglês. No arquivo original elas têm `#` na frente e parecem desligadas, mas o jogo lê assim mesmo. |
| Média | Conversas de quem joga sem nome | "Eu sou None", como no original em inglês. Agora é "Eu sou Viajante", e a revisão da conversa mostra "Você". |
| Média | Painel sem o HD | "AP", em inglês, em vez de "PA". |
| Alta | Lutas com criaturas grandes juntas | O jogo congelava ao calcular a linha de tiro. Achado pelo robô de lutas. O defeito era do original. |
| Alta | Lugares com mais de um andar, como o Refúgio 15 | Um bicho de outro andar pedia a luta e o personagem atirava em si mesmo. Podia matar. Achado jogando. O defeito era do motor, e não do jogo original. O robô agora fica em todos os andares de todos os mapas e acusa qualquer ataque em si mesmo ou entre andares. |
| Alta | Holodiscos | 302 linhas mais largas que a tela do Pip-Boy. O robô agora mede todo texto que o jogo desenha: cortado, fora do quadro ou por cima de outro. |
| Média | Ficha (mortes) e inventário (munição e nomes) | Número por cima do nome, e nomes cortados. O primeiro foi achado jogando, os outros pela conferência nova. |
| Média | Me fale sobre | O campo se apagava e a resposta não dizia do que falava. "Hub" não achava "O Hub". Achado jogando. |
| Média | Painel, ao trocar de mão (B) ou de ataque (N) | O nome do ataque anterior ficava por baixo do novo, e "DESARMADO" aparecia embaralhado. O robô não via isso, foi achado jogando. Agora ele conta as letras do painel a cada passo. |
| Média | Guardar na bolsa com o personagem no limite de peso | O item sumia. Achado pelo passeio das janelas. O defeito era do original. |
| Média | Relógio e Código de Honra da Irmandade na mão | O desenho escrevia fora da memória do botão. Achado pelo passeio das janelas. O defeito era do original. |
| Baixa | Letras em HD de imagens descarregadas | A marca da letra continuava na memória e passava para a imagem que ocupasse o lugar. Achado pela conferência nova do painel. |
| Baixa | Paredes perto da luz | Cada pedaço de parede tinha uma luz só, e um trecho iluminado virava um quadrado claro. Achado jogando. O defeito era do original. |
| Baixa | Custo do ataque no painel | Um pontinho amarelo ao lado do número. O defeito era do original. |
| Baixa | Pausa (CTRL+P) e menu do ESC | Em telas largas, só parte do mapa escurecia. |
| Baixa | Menu principal sem a arte em alta resolução | O botão SAIR ficava fora da placa. |
| Baixa | Pip-Boy, mapas | O desenho do mapa não conferia o fim da janela. Nos mapas conferidos o desenho não chega até lá, mas escreveria fora da memória se chegasse. |
| Baixa | Inventário | "Explosão" encostava no número ao lado. |
| Baixa | Pip-Boy, uma mensagem | Dois-pontos repetidos. |
| Baixa | Encontros no deserto | Três descrições em inglês. Não vimos o jogo usar nenhuma delas. |

A comparação do motor com o executável original achou mais defeitos, quase todos de regra do jogo. A leitura dos roteiros achou os de missões e conversas. Os dois estão em [DIFERENCAS.md](DIFERENCAS.md).

## Defeitos do jogo original que ficam como estão

Não travam nem estragam nada, e mexer neles mudaria o jogo.

| Onde | O que é |
|---|---|
| Cerca de 30 roteiros de personagens, portas e robôs | Perguntam quem fez a ação quando ninguém fez. O motor responde "ninguém" e segue. |
| Um diálogo | Consulta um valor que o roteiro não tem. O motor devolve um valor neutro. |
| `raekills.mve` | O jogo tem o nome do vídeo na lista, mas o arquivo nunca foi distribuído. |
| Item 243 | Não existe nos arquivos do jogo. |
| 11 itens, entre eles o Código de Segurança da Base Militar | Não têm descrição no original. Ao examinar, aparece "Você não vê nada de extraordinário". |
| Duas provocações de luta | O número existe e a frase não. O personagem fica calado. |

Dois erros de numeração do original já vinham corrigidos na tradução: dez falas de luta que nunca apareciam e a parte final do "Me fale sobre", que o jogo em inglês não consegue ler.

## Avisos do registro que não são defeito

| Aviso no `registro-ptbr.txt` | Motivo |
|---|---|
| `Missing speech name` | A fala não tem voz gravada. É a maioria. |
| `Heap Warning: Could not allocate block` | O cache de imagens encheu e vai se esvaziar. |
| `Failed to fix party member critter scripts` | O robô reviveu o personagem depois de morrer. Um jogador carregaria um jogo salvo. |
| `Couldn't find LoadSave Message` | O robô salva sem abrir a tela de salvar, que é quem lê essa mensagem. |
| `subtitle: couldn't parse` | Linha em branco no fim da legenda. |
| `Error reading automap database entry data` | O robô pediu o mapa de um andar que não foi visitado. |

## O que esta varredura não garante

- **Missões.** Um robô faz a história principal com as ações de um jogador: pega o chip da água, entrega ao Supervisor, arma a explosão da Base Militar e da Catedral, nas duas ordens, e vai até o final. Ele também confere o fim do prazo da água e as explosões com o jogador dentro. Entre os lugares, ele é levado direto, sem andar o caminho. Nas outras missões o robô escolhe respostas ao acaso: prova que a conversa não trava e que todo texto existe, mas não que cada uma termina como deveria. Essas foram conferidas pela leitura dos roteiros.
- **Placa de vídeo e som de verdade.** Os testes usam processador e som simulado.
- **Tradução boa.** Texto em inglês, faltando ou cortado é achado. Frase estranha, só lendo.

Achou algo? Abra uma [issue](../../../issues).
