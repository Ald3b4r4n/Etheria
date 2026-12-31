# Jogo em rede

Um aparelho abre a sala e os outros se ligam a ele por TCP, na porta 47330 (se ela estiver ocupada, a sala mostra
outra). Não há servidor do Etheria, conta nem nada na internet: tudo passa pelo aparelho do anfitrião.

## Como a partida corre

Ninguém envia o que acontece no mapa, só as **ordens**. A simulação usa apenas números inteiros e sorteios com semente:
com as mesmas ordens, na mesma sequência, dá sempre o mesmo resultado, seja no Windows ou no Android.

1. O motor manda cada ordem do jogador à sala.
2. A cada 100 ms a sala fecha um **turno** com as ordens de todos e o envia, igual, a cada um.
3. Cada motor joga os dois passos do turno e segue para o próximo.

De dez em dez turnos os motores enviam uma soma da partida inteira. Se a de alguém não bater, vale a da maioria, e ele
recebe uma cópia da partida de quem está certo, sem sair do jogo. A mesma cópia serve a quem volta depois de cair.

- Quem fica mais de 3,5 s para trás faz todos esperarem, por até 20 s. Depois disso a máquina assume o lugar dele, e
  o devolve quando ele alcança os outros.
- Sem sinal por 12 s, a ligação é dada como morta; com 8 s de queda a máquina assume. O aparelho tenta voltar sozinho
  por dez minutos, e o botão **Voltar à partida** reabre o jogo se ele tiver fechado.
- Se a sala acabar, a partida segue em cada aparelho com a máquina nos outros lados.

## Segurança

- O motor só fala com o próprio aparelho (`127.0.0.1`), com uma senha nova a cada partida. Quem cuida da rede é o
  aplicativo.
- As ordens dos outros são conferidas antes de valer: tropas que não são de quem manda, lugares fora do mapa e
  trapaças são recusados, e todos recusam a mesma ordem.
- O herói e as regras que vêm de outro aparelho passam por uma lista do que é aceito, com cada número dentro dos
  limites do jogo. Nenhum caminho de arquivo é aceito.
- O mapa que vem do anfitrião tem de ter a marca anunciada, até 4 MB e um formato que se lê por inteiro. Ele é gravado
  com a marca no nome, numa pasta à parte, e o que estiver fora do terreno é descartado ao abrir.
- A senha da sala não viaja: vai uma prova dela, com um número que muda a cada ligação. A conversa e as ordens não são
  cifradas; na internet, uma VPN resolve isso.

## O que é preciso ser igual

A versão do Etheria, as regras do jogo (o que inclui os mods que mexem nelas) e o mapa escolhido. A sala confere os três
antes de começar, por marcas calculadas dos arquivos de cada um. Nenhum arquivo do jogo é enviado.

A exceção é o mapa feito no **editor**. A sala o conhece pela marca (os 16 primeiros bytes do SHA-256 do arquivo): quem
não o tem pede (`Ask.MAP`), recebe (`Tell.MAP`), confere e guarda em `maps/net/MARCA.SCN`. Ficam ali os 24 mais recentes.
A partida abre esse arquivo em todos os aparelhos, para que ninguém dependa do nome que o mapa tem em cada um.

## Recados

Todos têm o mesmo formato: tamanho (`u32`, com o tipo), tipo (`u8`) e conteúdo. Entre os aparelhos, os maiores que
2 KB vão comprimidos (bit `0x80` do tipo).

| Entre o motor e o aplicativo | |
| --- | --- |
| sobe | `HELLO` senha · `READY` soma do mapa aberto · `ORDER` ordem · `DONE` turno e soma · `STATE` cópia da partida · `CHAT` · `BYE` |
| desce | `GO` · `TURN` turno e ordens · `ASK` pede uma cópia · `LOAD` cópia · `CHAT` · `SEATS` quem está em cada lugar · `ALONE` |

Os recados entre os aparelhos estão em [`Room.kt`](../core/src/main/kotlin/io/github/ald3b4r4n/etheria/core/net/Room.kt),
os turnos em [`Hub.kt`](../core/src/main/kotlin/io/github/ald3b4r4n/etheria/core/net/Hub.kt) e o lado do motor em
[`engine/src/net`](../engine/src/net). A busca na rede local é um pacote UDP de 400 bytes na porta 47331, respondido só a
endereços locais e com menos bytes do que chegou.

## Testes

- `HubTest` e `RoomTest`: quedas, voltas, contas erradas, lentidão, senhas e intrusos, com motores de mentira.
- `RoomTest.realEngines`, com `-Petheria.game`, `-Petheria.catalog` e `-Petheria.bot=net_bot.exe`: três motores sem tela
  numa partida de verdade, com ordens sorteadas, um que erra a conta e um que cai e volta.
- `RoomTest.realEnginesOnAHomemadeMap`, com as mesmas opções: a partida num mapa que só o anfitrião tinha.
- `twin_test`: a mesma partida, compilada por dois compiladores, tem de dar a mesma soma.
