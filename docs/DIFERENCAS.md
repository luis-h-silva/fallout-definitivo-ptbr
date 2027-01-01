# Diferenças entre o mod e o jogo original

O mod usa o `fallout1-ce`, um motor reescrito por fãs a partir do executável original. Alguns trechos foram copiados errado, e por isso o jogo se comportava diferente do original sem ninguém ter decidido isso. Este catálogo separa o que é **erro** do que é **mudança consciente**. Atualizado em 01/01/2027, com o código que vai para a próxima versão.

## Como foi comparado

| O quê | Quanto |
|---|---|
| Funções do jogo rodadas nos dois executáveis com os mesmos dados | cerca de 1.850, de 40 a 150 casos cada |
| Comandos usados pelos roteiros (conversas, armadilhas, eventos) | 186 |
| Tabelas de dados (críticos, armas, perícias, mapas, cidades) | 1.252 |

Cada diferença foi lida nos dois lados antes de entrar aqui. O critério:

- **Erro de cópia:** o original faz outra coisa, ninguém anotou motivo e o resultado é pior. Corrigido, volta a ser como o original.
- **Defeito do original:** o motor copiou certo, mas o jogo já tinha o problema. Corrigido de propósito.
- **Mudança consciente:** melhoria decidida pelos autores do motor ou por este mod. Fica.
- **Dúvida:** não dá para saber se foi de propósito. Está dito o que foi feito.

## Erros de cópia do motor, corrigidos

| Gravidade | Onde | O que acontecia |
|---|---|---|
| Alta | Andares diferentes | Personagens viam os de outro andar, e a luta começava mesmo assim. Quem atacava não estava na lista, e o jogador atirava em si mesmo. É o "tiro do rato" do Refúgio 15. |
| Alta | Caravanas do Hub e outras viagens feitas por roteiro | Mapas fora de cidade contavam como Refúgio 15. A cada emboscada o grupo era levado para lá no mapa-múndi e gastava os dias da viagem, inclusive do prazo da água. |
| Alta | Lista da luta | Quando alguém saía da luta, outro era tirado no lugar dele. Um inimigo parava de agir, e quem saiu continuava na lista, mesmo destruído. |
| Alta | Vício | O jogo olhava as variáveis erradas. Dizia que você era viciado sem ser, não tirava o aviso depois da cura, e às vezes a droga nunca viciava. Jogos salvos com o aviso preso são corrigidos ao carregar. |
| Alta | Comando `anim` dos roteiros | Apagava todos os estados do personagem. Mortos voltavam a contar como vivos, e membros quebrados eram curados. |
| Alta | Inimigos destruídos (explosão, plasma) | Só metade dos itens caía no chão. O resto sumia com o corpo. |
| Alta | Corpos com o passar dos dias | Quem deixa uma pilha de restos perdia tudo o que carregava. O último estágio, depois de 14 dias, nunca acontecia. Corpos que o original preserva sumiam, e os do Brilho também. |
| Alta | Personagem que empunha uma arma sem desenho | A animação ficava aberta e ninguém mais se mexia, nem o jogador. |
| Alta | Avisos de erro dos roteiros | Seis avisos eram escritos sem dizer o nome do roteiro. O motor lia um texto que não existia e podia fechar o jogo, sem ligação aparente com o que o jogador fazia. |
| Média | Armadura de personagens | Vestir ou destruir um inimigo de armadura mudava a classe de armadura de todos os iguais a ele, até você sair do lugar. Esse trecho é do Fallout 2. |
| Média | Trocar o item de uma mão para a outra | Quando a troca não era possível, um item podia se perder, e a mão esquerda recebia o número errado. |
| Média | Carregar um jogo salvo | Um roteiro podia matar um personagem de novo a cada carregamento. |
| Média | Primeiro lugar ocupado do mapa | Tudo o que estava nele era visitado duas vezes: curado, envelhecido e avisado em dobro. |
| Média | Companheiros ao trocar de mapa | A busca de lugar livre não parava no primeiro. Eles iam parar longe, e até dentro de parede. |
| Média | Inimigo sem munição e sem arma por perto | Perdia a vez. Agora luta com as mãos. |
| Média | Tiro que erra | Quase nunca acertava quem estava entre o atirador e o alvo. Agora pode acertar, como no original. Vale para os dois lados: cuidado com companheiros na linha de tiro. |
| Média | Traço Noturno | A penalidade durava das 0h às 18h. O certo é das 6h às 18h. |
| Média | Overdose | A mensagem não aparecia. |
| Média | Descanso em Necrópole | A regra dos andares estava trocada: dava para descansar onde não devia, e o contrário. |
| Média | Prazo da água | Com pouco tempo, o vídeo de aviso podia vir na ordem errada, antes do final. |
| Média | Inimigo que foge | Corria em vez de andar. No limite da distância, não fugia. |
| Baixa | Objetos guardados em variáveis de roteiro | A lista não diminuía quando um roteiro saía do mapa, e outro podia ler um objeto no lugar de um número. Nenhum roteiro do jogo usa isso nos testes. |
| Baixa | Experiência por roubar | Tinha um limite de 300 menos a perícia. Esse limite é do Fallout 2. |
| Baixa | Escada na luta | Gastava pontos de ação mesmo sem chegar nela. |
| Baixa | Abrir baú, armário e caixa | A ação acontecia antes de a mão chegar. |
| Baixa | Falas de luta corpo a corpo | Quem batia dizia a fala de quem apanhou. |
| Baixa | Queda na luta | Tocava o som errado. |
| Baixa | Primeiros Socorros em um morto | O aviso não aparecia. |
| Baixa | Munição e cargas | Podiam ficar negativas. |
| Baixa | Armadilha | O mouse voltava antes de o dano ser contado. |
| Baixa | Luz de objetos | Um número trocado, 65.636 em vez de 65.536. |

## Defeitos do jogo original, corrigidos de propósito

| Gravidade | Onde | O que acontecia |
|---|---|---|
| Alta | Comandos `attack` e `critter_damage` | Se o ataque era pedido durante uma conversa, o personagem parava de reagir até o mapa ser carregado de novo. |
| Alta | Personagem destruído no meio da luta | Os outros continuavam atrás dele, lendo memória de outra coisa. Podia travar. |
| Alta | Tiro que passa por criaturas grandes (escorpiões, Brahmins, Destroçadores) | O jogo congelava. Com duas juntas, ou uma no mesmo lugar de outro personagem, a conta da linha de tiro ia de uma para a outra sem fim. Raro, mas bastava passar a mira. |
| Alta | Armadilha com muitas animações ao mesmo tempo | O mouse não voltava mais. Agora o dano é aplicado sem a animação. |
| Alta | Carregar um jogo salvo no meio de uma luta, depois da morte de um companheiro | O jogo fechava. O corpo era apagado e continuava na lista da luta. |
| Alta | Corpo de companheiro morto | Sumia com tudo o que carregava ao carregar o jogo ou voltar ao mapa. O jogo confundia o corpo com uma cópia repetida do companheiro. |
| Alta | Jogo salvo no meio de uma luta em que alguém entrou ou saiu | Não carregava mais. O jogo conferia o número de personagens e desistia. |
| Alta | Evento de alguém que não está mais no jogo salvo | Rodava sem dono e podia travar. |
| Média | Guardar um item numa bolsa cheia, com o personagem no limite de peso | O item sumia. |
| Média | Mesa de troca com a lista rolada | Depois de um negócio, os itens postos em seguida ficavam invisíveis. Clicar no lugar vazio lia memória de outra coisa. |
| Média | Relógio e Código de Honra da Irmandade na mão | O desenho é mais alto que o botão e escrevia fora da memória dele. |
| Média | Luta retomada de um jogo salvo | O pedido para continuar podia se perder, e o jogo ficava em modo de luta sem turnos. |
| Média | Companheiro novo no lugar de outro, ao trocar de mapa | As variáveis dele podiam ficar no mesmo lugar das de outro personagem, e um mudava o que o outro lembrava. |
| Média | ENTER logo depois de atacar | A luta acabava com o golpe no ar. A experiência da morte se perdia, e quem caiu ficava no chão. Agora a luta espera o golpe. |
| Média | Morte no primeiro ataque da luta | Sem animação, sem roteiro e sem experiência. |
| Média | Morte instantânea com dano zero | O personagem morria sem dar experiência. |
| Média | Quem está caído quando a luta acaba | Ficava no chão. Agora levanta. Quem está desmaiado acorda na hora certa. |
| Média | Personagem morto ou derrubado pelo próprio roteiro | Ainda agia naquele turno. |
| Baixa | Clique em um lugar sem caminho | Nada era dito. Agora aparece "Você não consegue chegar lá". |
| Baixa | Golpe que erra um alvo que não sabe desviar | O ataque não era mostrado. |
| Baixa | Arma arremessada com animação cheia | Ficava invisível no chão. |

Os defeitos do original corrigidos antes desta comparação estão em [VARREDURA.md](VARREDURA.md).

## Mudanças conscientes dos autores do motor

| Onde | O que muda | Motivo |
|---|---|---|
| Vantagem Movimento Bônus | O turno só acaba quando o movimento extra também acaba | O original cortava o movimento |
| Descrições de 90 personagens e objetos | Aparecem | O original procurava o nome errado e nunca as mostrava |
| Traço Mão Pesada | A penalidade dos críticos vale | O original limitava em zero |
| Desmaio | Só um por vez | Vários se somavam |
| Sinthia, em Junktown | Anda até o lugar certo | Erro do roteiro |
| Contagem de itens dentro de recipientes | Certa | O original somava errado |
| Janela de pegar itens | Mostra o peso | Conforto |
| Rever a conversa | Mostra a resposta certa | O original guardava o número errado |
| Sinalizador aceso na mão | Ilumina o caminho | Vem do Fallout 2 |
| Clique em um lugar ocupado | O personagem anda até o lado | Vem do Fallout 2 |
| Item na mão ou armadura de quem não é o jogador | O jogo procura no personagem certo | O original olhava sempre o inventário do jogador quando a janela estava aberta |
| Armas sem desenho | Não são empunhadas | Evita personagem invisível |

## Mudanças conscientes deste mod

Tela cheia, textos e botões em HD, português, guia e dicas, salvamento automático, CTRL+clique no inventário, luz suave nas paredes, limite de espera para animação presa e as proteções contra travamento. A lista inteira está no [CHANGELOG](../CHANGELOG.md).

## Dúvidas

| Onde | Situação |
|---|---|
| Comando `obj_can_hear_obj` | No original a condição está invertida, e ninguém nunca ouve ninguém. Fica assim, porque os guardas foram feitos com isso. Só a parte que travava foi tirada. |
| Tempo de viagem | O arredondamento difere em uma parte em 84. Não faz diferença, ficou como está. |
| Comando `metarule` com número desconhecido | O original não devolve nada e desarruma a pilha do roteiro. O motor devolve zero. Fica. |

## O que ficou de fora

As funções de desenho de tela foram comparadas, mas as diferenças delas são do HD e não entram aqui. Vídeo, som e arquivos usam bibliotecas novas e não têm equivalente para comparar.
