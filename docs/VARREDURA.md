# Varredura do jogo inteiro

O que o robô de teste e a conferência dos textos acharam no jogo todo, com a gravidade e a situação de cada caso. Feita em 31/12/2026, com o código que vai para a próxima versão. Os comandos estão em [COMPILAR.md](COMPILAR.md#robô-de-teste).

## O que foi percorrido

@@TABELA@@

O robô roda com verificação de memória. Resultado: @@RESULTADO@@

## Defeitos corrigidos

| Gravidade | Onde | O que acontecia |
|---|---|---|
| Alta | Lutas longas | O jogo ficava mais lento a cada movimento do mouse. O número no cursor (custo em pontos de ação, chance de acerto) era guardado de novo e nunca saía da lista de textos em HD. Em lutas grandes passava de mil cópias. |
| Média | "Perguntar sobre", com Butch, Decker, Loxley e crianças do Hub | "Mercado", "loja", "comerciantes" e outras palavras em português não davam resposta. Só o nome em inglês servia. Agora os dois servem. |
| Média | Luta com o Gizmo | As seis falas dele ao fugir apareciam em inglês. No arquivo original elas têm `#` na frente e parecem desligadas, mas o jogo lê assim mesmo. |
| Média | Conversas de quem joga sem nome | "Eu sou None", como no original em inglês. Agora é "Eu sou Viajante", e a revisão da conversa mostra "Você". |
| Média | Painel sem o HD | "AP", em inglês, em vez de "PA". |
| Baixa | Pausa (CTRL+P) e menu do ESC | Em telas largas, só parte do mapa escurecia. |
| Baixa | Menu principal sem a arte em alta resolução | O botão SAIR ficava fora da placa. |
| Baixa | Pip-Boy, mapas | O desenho do mapa não conferia o fim da janela. Nenhum mapa do jogo chega até lá, então ninguém via, mas escreveria fora da memória se chegasse. |
| Baixa | Inventário | "Explosão" encostava no número ao lado. |
| Baixa | Pip-Boy, uma mensagem | Dois-pontos repetidos. |
| Baixa | Encontros no deserto | Três descrições em inglês. Não vimos o jogo usar nenhuma delas. |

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

- **Missões.** O robô escolhe respostas ao acaso. Ele prova que a conversa não trava e que todo texto existe, mas não que cada missão termina como deveria.
- **Placa de vídeo e som de verdade.** Os testes usam processador e som simulado.
- **Tradução boa.** Texto em inglês, faltando ou cortado é achado. Frase estranha, só lendo.

Achou algo? Abra uma [issue](../../../issues).
