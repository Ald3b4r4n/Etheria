# Regras da simulação

A simulação é determinística, só usa inteiros e anda a 20 passos por segundo. Ela não depende de tela
nem de som, e é o que os testes exercitam. O código está em [`engine/src/sim`](../engine/src/sim).

Atributos, custos, tempos e árvores de tecnologia vêm dos arquivos do jogo. As fórmulas abaixo foram
escritas para este motor. Elas seguem as regras descritas no próprio jogo, mas **não são uma cópia
exata do comportamento original**.

## Combate

- Chance de acerto: `combate do atacante × 100 / (combate do atacante + combate do defensor)`.
- Atirador atacado corpo a corpo defende com um quarto do combate.
- Pelo sorteio do golpe:

| Resultado | Quando | Dano |
| --- | --- | --- |
| Crítico | até 1/12 da chance | 4× |
| Bom golpe | até 1/6 da chance | 2× |
| Normal | até a chance | 1× |
| De raspão | até o dobro da chance | 1/2 |
| Errou | acima disso | 1 |

- Armadura: se vale 4× o dano ou mais, o dano cai para 1/5; 3×, 1/4; 2×, 1/3; 1×, 1/2. Abaixo disso, o
  dano perde metade do valor da armadura.
- Construções com ataque atiram a cada `2500 − 60 × combate` milissegundos.
- **Torre com gente dentro.** Contam até quatro. Cada atirador soma 10 de dano (20 se for avançado ou mago) e 1 de
  alcance, até 3; cada guerreiro, 3 de combate e 1 de cadência (6 e 2 se avançado); o herói, 20 de dano, 6 de
  combate, 2 de cadência e 2 de alcance.
- **Torre reforçada:** 1,5× a vida e o dano, e atira 1,5× mais rápido.

### Ordens de grupo

- **Formações:** bloco, círculo, cunha, espalhada, linha, fila, linha larga e coluna. O grupo fica de frente para
  onde anda, na formação escolhida, e dá para girá-la. Por padrão todos vão no passo do mais lento.
- **Atitudes:** padrão (persegue e volta), covarde (foge), firme (não sai do lugar), defensiva (persegue até 5
  células), agressiva (persegue e não volta), desenfreada (sai à procura de luta) e batedora (explora o mapa). A
  do prédio passa às tropas que saem dele.
- **Guarda:** acompanha o alvo e luta por ele.

## Herói

O herói tem raça e classe. As duas somam nos quatro atributos, que partem de 5, e cada uma traz cinco habilidades,
com o nível em que abrem e os pontos com que começam. Se a raça e a classe têm a mesma habilidade, ela abre no menor
dos dois níveis, soma os pontos e ganha mais 2. As 17 raças, as 28 classes e as 102 habilidades estão em
[`shared/heroes.txt`](../shared/heroes.txt), que o motor e o aplicativo leem.

Cada nível, até o 50, dá 1 ponto de atributo e 1 de habilidade. O herói recebe metade da experiência do que o
exército faz.

| Do herói | Valor, sem itens nem habilidades |
| --- | --- |
| Vida | base da classe + ganho da classe × (nível − 1) + 3 × força |
| Mana | base da classe + 3 × inteligência |
| Combate | 4 + força |
| Dano | 10 + força + nível/2 |
| Armadura | da tropa do herói + base da classe + destreza/2 |
| Resistência | da tropa do herói + destreza + nível/2 |
| Velocidade | 8 + (destreza + 1)/2 |
| Rapidez do ataque | 2 × destreza − 10 %, de 0 a 60 |
| Conversão | +5% por ponto de destreza |
| Moral | carisma/2 |
| Preços | paga `100 × 100 / (2 × (carisma − 5) + 100)` %; a habilidade Mercador soma ao carisma |
| Exército | carisma/2 lugares a mais |
| Raio de comando | 6 + carisma/4 células, até 19 |

**Moral.** Vira combate para as tropas dentro do raio de comando, de −6 a +20, e elas ganham também 2 de velocidade.
As habilidades de senhor de uma raça valem com o exército dela, seja qual for a raça do herói. Generais têm um raio
fixo de 6. A tecla `R` mostra o anel.

**Resistências a dano.** A magia, fogo, gelo, eletricidade e golpes, somam habilidades, itens e magias, até 90%.

**Herói da máquina.** A classe é sorteada entre quatro que combinam com a raça. Metade dos pontos de atributo vai para
força (ou inteligência, se ele tem escola de magia), e os de habilidade se concentram em poucas. O botão
**Distribuir por mim** usa a mesma conta.

**Construir.** Como no original, o herói ergue e conserta construções, menos torres e muros, com habilidade
`7 + inteligência/3`, até 20.

### Itens e poções

- São 11 lugares: arma, armadura, manto, escudo, 2 anéis, cabeça, estandarte, botas e 2 amuletos. A mochila da
  batalha tem 12 espaços. Um conjunto só vale completo.
- A poção de vida cura 20% (no mínimo 50) e a de mana devolve 20% (no mínimo 30). Todo herói entra na batalha com
  pelo menos 4 de vida, mais as de mana da habilidade Mestre das poções; as que sobram ficam para a próxima.
- **Baús.** Na batalha avulsa são de 3 a 14, conforme o mapa, longe dos castelos. Os cenários usam os lugares que
  eles mesmos marcam. Cada um desses tem um item, sorteado pela raridade; o do chefe de um covil tem um melhor.
- **Abrir um baú.** O herói encosta nele e o inventário abre com os quatro espaços do baú. Cada item vai para o corpo,
  para a mochila ou fica; pôr um item sobre outro troca os dois, e o que sobra volta ao baú. O baú vazio continua no
  mapa, aberto. O que se larga no chão vai para o baú ao lado ou para um novo. No máximo são 200 por mapa.
- **Lojas.** Até 6 itens, por 4× o valor do arquivo em ouro, e poções por 75. Compram pela metade do preço. Quem
  ataca uma loja paga 25% a mais em todas; quem a destrói, mais 50%.
- **Morte.** O que está vestido e as poções ficam com o herói; a mochila cai em baús onde ele morreu.
- O herói da máquina também pega o que há nos baús, bebe poções e cumpre missões, do segundo nível em diante.
- Na campanha, o que não couber na mochila dela, ou for repetido, vira coroas pela metade do valor.

### Missões

Santuários e mausoléus oferecem as missões de `Quest.xcr`, uma por vez e só as que dá para cumprir naquela
batalha. O prazo, o descanso depois dela e o prêmio vêm do arquivo; cumprir dá mais 10 de experiência. Onde o
original ensina uma habilidade ao herói, ele ganha 1 ponto numa das que já abriram ou, se nenhuma pode subir, 500 de
cristal.

### Magias

São 13 escolas com 10 magias cada. A escola é uma habilidade: com `S` pontos nela, o herói sabe as `S` primeiras no
nível 1. O 11º ponto leva a primeira ao nível 2, e assim por diante, até o nível 5. O livro de magias (`F7`) mostra as
130, com o mana, a chance e o que falta para aprender cada uma.

- **Alcance.** Toda magia sai em volta do herói, até onde vai o raio de comando. Não há mira.
- **Chance.** `(2 − nível) × 50 + 3 × inteligência + 5 por ponto de Ritual`, mais itens, até 100%. Falhar também gasta
  o mana. O nível usado é o maior que o herói sabe com pelo menos 50% de chance.
- **Espera.** É uma só para todas: `10 × (mana × posição na escola + 2 × (50 + 5 × nível))` milissegundos.
- **Mana.** O custo é o do original. Os descontos somam até 75%.
- **Duração.** As que deixam o herói ou as tropas mais fortes valem 1 minuto por nível, e algumas 2. Muros duram
  10 minutos por nível, e círculos e portais, 1 minuto por nível e mais 1. Ao lado do retrato do herói aparece cada uma
  com o tempo que falta.
- **Resistência.** Maldições medem `8 + 2 × nível + inteligência` contra a resistência do alvo. O dano perde
  `3 × resistência` partes em `100 + 3 × resistência`, e depois o que o alvo tiver contra aquele tipo.
- **Escolha.** Mudar o tempo, Elementalismo, Erguer campeão, Transmutar e Alterar recursos perguntam qual das
  quatro formas usar.
- **Invocadas.** Ficam até morrer, menos as ilusões, os olhos de Oros e as estátuas. Cada nível traz mais tropas ou mais
  experiência.
- **Máquina.** Conjura o que a hora pede: cura quando há feridos, dano quando há inimigos no raio, invocações com mana
  de sobra.

O efeito de cada uma está em [`magic.cpp`](../engine/src/sim/magic.cpp).

**Igual ao original:** quem sabe o quê, o mana, a chance, a espera, o alcance e as durações.

**Medida nossa:** o quanto cada magia cura, fere ou muda, a resistência a ela, e o mana, que volta no dobro da pressa,
com o herói já cheio no começo.

## Economia

Cada mina rende, a cada 10 segundos, `5 × 2^nível + 2 por trabalhador dentro + 2 por pesquisa de
renda`. Os quatro recursos são ouro, metal, cristal e pedra.

## Construções

- **Converter.** O herói avança ao mesmo tempo em todas as construções prontas dentro do raio de comando, neutras
  ou inimigas. Ficam de fora torres, muros, covis e castelos que tenham dono. Cada uma leva metade dos segundos
  do arquivo, menos com destreza (+5% por ponto) e as pesquisas de conversão; as inimigas que não são minas
  levam o dobro.
- **Repetir.** Um prédio pode treinar a mesma tropa sem parar, enquanto houver recursos e lugar no exército.
- **Conserto.** Um prédio se conserta sozinho, devagar ou depressa, cobrando a parte do preço que recupera. Depressa
  sai pelo dobro.
- **Covis.** A cada 90 a 110 segundos soltam de 2 a 4 feras, até 6 vivas por covil, atrás de quem estiver a menos de
  45 células. Quando um cai, aparece o chefe, do nível 10 em diante, com um item.
- **Templos.** Destruídos, voltam a ser neutros e inteiros.
- **Girar.** A arte do jogo tem um só ângulo por construção. Virar espelha o desenho e a base no chão, e por
  isso são duas direções. Outros ângulos exigiriam desenhos novos.
- **Muros.** As raças com três peças usam a de canto nas pontas e nas diagonais, a deitada nos trechos
  horizontais e a em pé nos verticais.

## Batalha avulsa

| Condição | Quem vence |
| --- | --- |
| Padrão | quem sobra quando os outros não têm mais construções nem tropas que contem |
| Assassinato | quem perde o herói está fora |
| Fortaleza | quem perde o último castelo está fora |
| Rei do castelo | o primeiro com um castelo do nível mais alto que a batalha permite |
| Mercadores | o primeiro a juntar a meta dos quatro recursos |
| Arrasar tudo, Matar todos | depois de 5 minutos, quem fica sem construções, ou sem tropas, está fora |
| Festa da demolição, Festa da pancadaria | em 30 minutos, quem destrói mais construções, ou mata mais tropas |
| Contra a horda | o primeiro lado tem 90 pontos de tropas a mais, e os outros são aliados |
| Batalha dos titãs | cada lado começa com um titã, e os heróis da máquina estão no nível máximo |
| Batalha campal | 50 pontos de tropas por lado, sem castelos nem obras |
| Capturar a bandeira | o time que tiver todas as bandeiras |

- **Bandeiras.** Cada lado começa com uma, no lugar livre mais perto do ponto inicial. Ninguém a ataca nem destrói:
  só se converte, como uma mina. A de quem é derrotado fica neutra, à espera de quem a tome. No original, este modo era
  só do jogo em rede; aqui a máquina também o joga.
- **Níveis da máquina.** Do Escudeiro ao Imperador mudam o tempo entre decisões, os construtores, o tamanho e o
  intervalo dos ataques. Os três mais altos recebem uma pequena ajuda de renda.
- **Rendição.** Depois de 5 minutos, a máquina sem herói, general, construtor nem prédio que treine alguém desiste,
  se tiver menos de 5 tropas.
- **Sem castelo.** Cada lado começa só com o herói e pelo menos 10 pontos de tropas, e ninguém pode erguer um.
- **Eu sou o maior!** Névoa ligada, mapa escondido, sem missões nem muros, 5 pontos de tropas, castelo até o nível 5
  e adversários imperadores com heróis no nível 50 (100 no original). A vitória dá 30 de experiência a mais.
- **Herói emprestado.** Do nível 4 ao 50, com a raça e a classe do seu e os pontos para distribuir na partida.
- **Tempo que muda.** Chuva e noite vão e vêm, de um a dois minutos e meio cada.
- **Mapas sorteados.** Usam os blocos do jogo com um gerador próprio; a mesma receita e a mesma semente dão o mesmo
  mapa.

## Em rede

As regras são as da batalha avulsa. A partida corre sempre na velocidade normal, sem pausa, salvamento nem trapaças, e
continua com o menu aberto. Como os aparelhos se entendem está em [REDE.md](REDE.md).

- **Compensação.** Quem enfrenta um herói de nível maior começa com 1 ponto de tropas a mais por nível de diferença
  para o mais forte dos adversários, até 20. O manual diz só que há tropas a mais; a conta é própria.
- **Horda.** É quem estiver no primeiro lugar da mesa.
- **Quem sai** da partida, ou cai e não volta, dá o lugar à máquina, no nível Lorde.

## Campanha

As regras estão em [`core/.../campaign`](../core/src/main/kotlin/io/github/ald3b4r4n/etheria/core/campaign);
lugares, ações, textos, itens e condições vêm dos arquivos do jogo ([FORMATOS.md](FORMATOS.md#campanha)).

**Igual ao original**

- A campanha começa na Ilha Partida, com 0 coroas e as relações iniciais da raça do herói.
- Viajar custa os dias da estrada, que valem nos dois sentidos. Ao sair ou chegar pode haver emboscada: a
  chance vem do arquivo do lugar e depende da relação com o dono dele.
- Na viagem o marcador segue em linha reta, com `Land.wav` ou `Sail.wav`. Com emboscada, para no meio, toca
  `ambush.wav` e só então ela aparece.
- Uma mudança de relação é somada e, se não chegou ao limite dela, somada mais uma vez até ele.
- Treinar dá 10 pontos de experiência por pagamento.
- **Batalhas rejogáveis.** O arquivo de cada ação traz `replayable`. As 26 marcadas não têm condição que as feche:
  ficam abertas, e coroas e experiência são pagas a cada vitória. As outras saem do mapa depois da vitória, menos as
  cinco rodadas do torneio de Bartonia, em que a última devolve a conta à primeira.

**Escolhas do Etheria**

- O herói começa no nível 1, com 1 ponto de atributo e 1 de habilidade, e é separado do herói das batalhas avulsas.
- **Herói de antes das classes.** Ao abrir uma campanha antiga, ou a tela Herói, escolhe-se a raça e a classe. Ele fica
  no nível em que está, e o que tinha gasto volta em pontos. Numa partida salva, a classe sai do atributo mais alto.
- **Viagem à vista.** O marcador do original é um anel que leva 1 segundo. Aqui o herói anda, ou um barco navega,
  por 1,8 segundo, com a câmera e a contagem dos dias; um toque no mapa apressa a chegada.
- **Pontos de exército.** Cada batalha dá os pontos do arquivo do mapa, mais 10 no fácil ou 4 no normal e
  mais a diferença de nível para o herói inimigo, até 10. Uma tropa custa `(soma dos recursos + 30) / 60`,
  de 1 a 12. O que sobra vira tropas sorteadas da raça, sem máquinas. Mercenários não custam pontos, e titãs e
  dragões não entram.
- **Tropas de cada raça.** São as que os prédios dela treinam, mais as marcadas com a letra dela no `Army.cfg`. As
  que mais da metade das raças treina (elementais, arconte) não contam como de nenhuma.
- **Séquito.** Quem cai em batalha não volta. Depois de uma vitória, até 12 sobreviventes podem ser
  chamados para ele.
- **Herói inimigo sem nível no arquivo:** nível do jogador + dificuldade − 1.
- **Itens.** Os mesmos lugares da batalha e uma mochila de 30, que fica em casa: na luta o herói leva o que está
  em uso e volta com o que achar. Os itens que dão habilidades somam pontos a elas, e as bênçãos também
  ([`Gear.kt`](../core/src/main/kotlin/io/github/ald3b4r4n/etheria/core/campaign/Gear.kt)).
- Lojas e tavernas mudam a cada dia, e recarregar a campanha não muda a sorte.
- Os vizinhos de lugares já visitados aparecem no mapa quando a história anda.
- Desistir conta como derrota, mas o séquito volta. Numa emboscada é possível voltar atrás.
- **Reforços do cenário.** Os que vêm de tempos em tempos param enquanto o lado tiver 60 tropas ou 6 construtores.
- **Sons do cenário.** O de um gatilho sem fim só volta a tocar depois de terminar; os longos esperam ainda um tempo
  sorteado, até o dobro da duração.

**Trapaças**

- Coroas até 999 999, até 100 pontos de exército a mais por batalha e relações de −20 a +20. Os pontos a mais valem
  também onde o mapa não dá nenhum, mas não onde a história proíbe levar tropas.
- Com uma batalha em curso o herói não pode ser mudado: o resultado dela traria o antigo de volta.
- A história chega ao fim também com todos os povos aliados ou todos inimigos desde o começo; os testes a jogam
  inteira nos dois casos. Em Kalpaxotl, com os dois lados amigos, a conversa pode precisar ser repetida até um
  deles virar inimigo.

**Correções nos dados**

- `ACT_WASTE_1` e `ACT_WASTE_2b` trazem uma condição trocada que deixaria a história sem saída; ela é
  corrigida ao ler.
- O bando de mercenários 34 cita uma tropa que não existe nas regras do jogo; ela é ignorada.

## Mapas do editor

- Um mapa só de terreno, minas e feras vale como os do jogo: qualquer raça, em qualquer lugar. Se ele traz tropas ou
  construções com dono, ou acontecimentos, cada lado fica no lugar que o mapa manda. Quem joga
  sozinho é o primeiro; em rede, cada um escolhe o seu.
- O lado que já tem castelo no mapa começa nele, com os dois construtores, e não ganha outro.
- Na batalha avulsa e em rede ainda dá para trocar a raça, o time e os recursos de cada lado.
- São até seis lados por mapa, o limite do formato original.
- A mensagem de um acontecimento é o texto escrito no mapa, igual para todos, sem tradução.

## Diferenças conhecidas

- A força das magias, os efeitos especiais e a inteligência da máquina são implementações próprias. Fogo, raios, explosões e
  magias são calculados na placa de vídeo ([`fx.frag`](../engine/shaders/fx.frag)); a opção **Efeitos** volta aos
  desenhos do jogo onde eles existem.
- O castelo também treina o construtor da raça, para ninguém ficar sem saída se perder todos.
