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

| Alta | Carregar um jogo | O jogo salvo não tinha as variáveis dos roteiros. Ao carregar, cada roteiro começava de novo e "entrava no mapa" outra vez: cerca de 800 valores perdidos no jogo todo. Agora eles vão no fim do `SAVE.DAT`, onde o jogo original não olha. |
| Alta | Valor do tipo errado num roteiro | Alguns roteiros passam um número onde o jogo espera um objeto. O original usava o número como endereço e podia fechar. Agora vale como "nada", e o roteiro continua. |
| Alta | Roteiro que guarda alguém que já não existe | O jogo lia a memória de outra coisa e podia fechar, na luta, ao trocar de mapa ou ao tirar do mapa um grupo de personagens. Agora quem some vira "ninguém" em todos os roteiros, e os pedidos de conversa, luta, saque ou roubo com ele são cancelados. |
| Média | Primeira ação em objeto criado durante o jogo | O motor iniciava o roteiro e dava a ação de uma vez, e o que o início do roteiro não repassa se perdia. Era o caso da corda no poço do elevador do Refúgio 15: o primeiro clique não fazia nada. Agora o roteiro é iniciado primeiro, como acontece com os objetos do mapa, e depois recebe a ação. |
| Alta | Conversa pedida por alguém que já não está lá, ou logo depois do fim de outra | O jogo fechava. |
| Alta | Item com roteiro perdido, na mochila ou com um companheiro | O jogo fechava na hora de salvar. |
| Média | Número dos objetos | O jogo conferia um número e usava o seguinte, sem olhar o que as pessoas carregam. Havia até 83 repetidos num mapa. Como o jogo salvo só conhece os objetos pelo número, um evento marcado podia ir para o objeto errado. Depois de uns 9 mil objetos criados na mesma sessão, os números chegavam aos do jogador e dos companheiros. |
| Alta | Roteiro que destrói o item em uso | O jogo continuava usando o item já apagado. Acontecia ao dar água ou comida ao Trent. |
| Alta | Mapa com mais de 16 roteiros que não são salvos | O arquivo do mapa saía com a contagem errada e não carregava mais. Achado pelo robô, quase impossível numa partida. |
| Média | Conversa em que todas as respostas pedem mais inteligência do que o personagem tem | Acabava de repente. Agora aparece a resposta mais fácil. São 18 lugares. |
| Média | Resposta que não cabe na janela da conversa | Ficava de fora. Agora as linhas ficam mais juntas e todas aparecem. |
| Média | Conversa que começa por uma fala e continua com respostas | As respostas eram ignoradas. Era o caso da Laura, na Catedral, da segunda conversa em diante. |
| Média | Começo do final | As duas narrações sobre a ordem entre o Mestre e os Tanques estavam trocadas. |

Os defeitos do original corrigidos antes desta comparação estão em [VARREDURA.md](VARREDURA.md).

## Roteiros do jogo

Erros dos roteiros originais, corrigidos na memória quando o jogo lê cada um. A tabela está em [`scrfix.cc`](../motor/src/game/scrfix.cc). Cada entrada confere o tamanho do arquivo e o valor antigo, e não mexe em roteiro alterado por outro mod.

Como foram achados: uma leitura dos 950 roteiros procurou variáveis comparadas com valores que ninguém nunca põe nelas, respostas que apontam para o lugar errado, falas que não existem e funções chamadas com o tipo errado. As listas de correções da comunidade (TeamX 1.3.5, Fixt e Fallout Et Tu) serviram para conferir. Nenhum arquivo delas foi usado.

| Gravidade | Onde | O que acontecia | Agora |
|---|---|---|---|
| Alta | Porta do Set e três portas do Glow | Falha crítica na fechadura tirava da mochila "o objeto número 77", que não existe. | Tira a gazua. |
| Alta | Mestre | Depois de "vou deixar você ir", a conversa recomeçava até virar luta. | Ele puxa conversa uma vez só. |
| Alta | Mercadores de água, no Hub | Quem perguntava o preço da água e não pagava perdia o direito de pedir emprego. | A pergunta do emprego fica na conversa. |
| Alta | Prole da Catedral que cura | "Sim" e "não" ao preço estavam trocados. | Certos. |
| Média | Cerca de 30 personagens de Shady Sands, Junktown e Refúgio 13 | À noite, o roteiro mandava andar "até si mesmo" em vez de até a cama, e o prazo de dez minutos começava com um minuto de atraso. Eles sumiam e apareciam no quarto. | Andam. Se o caminho está trancado ou você está longe, continuam aparecendo lá. |
| Média | Guarda da água, no Refúgio 13 | Entre 6h20 e 6h30, ficava fora do mapa pelo resto do dia. | Volta ao posto às 6h30. |
| Média | Maxson, "1000 tampas" | Quem negociava bem não recebia, e quem negociava mal recebia 500. | Recebe quem negocia bem. |
| Média | Razor | Acusava de matar os Gun Runners quem só tinha conversado com o Zimmerman. | Só acusa quem fez. |
| Média | Guarda da ponte dos Gun Runners | Atacava os inimigos dos Blades. | Ataca os inimigos dos Gun Runners. |
| Média | Pip-Boy: Jarvis, Killian e Destroçador | As missões existem na lista, mas nenhum roteiro as marcava. | Aparecem quando são dadas e são riscadas quando acabam. A de matar Killian some se Gizmo morre ou é preso. |
| Média | Destroçador do Hub | A morte dele ia para uma variável que ninguém lê. Os policiais, o Rutger e os encontros não sabiam. | Todos sabem. |
| Média | Doutor Morbid | "Só estou jogando conversa fora" cobrava um exame. | Ele se despede. |
| Média | Beth | Repetia a mesma fofoca e nunca falava da morte do Decker. | Conta uma de cada vez. |
| Média | Loxley, sobre as novidades | Só falava das caravanas com quem tinha matado o Mestre primeiro. | Fala enquanto o assunto está aberto. |
| Média | Patrick | "Há alguma cidade por perto?" voltava ao assunto anterior, o Hub não ia para o mapa, e o destino de todas as cidades era o de Necrópole. | Certo. |
| Média | Alto Ancião | "Eles invadiram Necrópole" nunca aparecia como argumento. | Aparece depois da invasão. |
| Média | Mutantes do portão da Base Militar | Depois de deixar você entrar, esperavam chegar a um lugar e iam para outro. | Saem do mapa. |
| Baixa | Cleo | "Error" no meio da conversa sobre o Loxley. | A pergunta sobre as caravanas. |
| Baixa | Jain | Dizia uma frase do jogador. | Diz a dela. |
| Baixa | Computador dos Tanques, registros | "Comando inválido" acima da lista. | "Especifique o registro." |
| Baixa | Computador dos robôs | O personagem inteligente dizia "Hnng". | Pergunta quem é. |
| Baixa | Calder | Oferecia uma flor depois de acusar você de matar todo mundo. | Não oferece. |
| Baixa | Gabriel | Agradecia pelo fim dos Reguladores com eles ainda lá. | Cumprimenta. |
| Baixa | Técnico mutante da Base Militar | Não sabia da morte do Mestre. | Sabe. |
| Baixa | Aradesh, Jennifer e Taylor | Liam a reação na variável errada e nunca percebiam quem não gostavam. | Percebem. |
| Baixa | MacRae e Zack | Não lembravam do jogador. | Lembram. |
| Baixa | Maxson e Cleo | Uma resposta sobre o Mestre e a pergunta sobre a Jasmine nunca apareciam. | Aparecem. |
| Baixa | Fazenda do Irwin, xadrez com o ZAX e segurança do Glow | A experiência vinha em silêncio. | O jogo avisa quanto você ganhou. |
| Baixa | Porta explodida do Glow | A descrição pedia duas ações ao mesmo tempo e nunca aparecia. | Aparece. |
| Baixa | Portas do Glow e do Set | "Você percebe uma armadilha" não aparecia, e a porta trancada dizia que já estava aberta. | Certo. |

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

| Dois finais impossíveis | O final bom dos Seguidores e o do Harold dependem de variáveis que só roteiros cortados do jogo mudavam. Fica assim, porque abrir esses finais seria criar conteúdo. |
| Paladinos no ataque à Catedral | O Alto Ancião tem uma resposta que mandaria paladinos para a Catedral, e ela nunca aparece. Os roteiros deles não funcionam lá. Fica assim. |
| Treino do MacRae | Ele treina o personagem por um dia, e nada muda na ficha. O código que daria o bônus não está no roteiro. |
| Seis missões da lista do Pip-Boy, como "Ajude Saul" e "Torne-se um Blade" | Nenhum roteiro as marca, e não está claro quando deveriam aparecer. Ficam fora da lista, como no original. |

## O que ficou de fora

As funções de desenho de tela foram comparadas, mas as diferenças delas são do HD e não entram aqui. Vídeo, som e arquivos usam bibliotecas novas e não têm equivalente para comparar.
