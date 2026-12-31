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

| Atributo do herói | Valor |
| --- | --- |
| Combate | 6 + nível/2 + destreza |
| Dano | 14 + nível + 2 × força |
| Armadura | base + 5 + nível/3 |
| Velocidade | 9 + destreza/3 |

**Raio de comando:** `6 + carisma/3` células, mais o que os itens derem, entre 5 e 16. Dentro dele as tropas
ganham até +8 de combate (2 + carisma/3) e +2 de velocidade. Generais têm um raio fixo de 6. No original o
raio também cresce com o carisma; a medida é nossa. A tecla `R` mostra o anel.

Ele ganha 2 pontos de atributo por nível, até o nível 50, e recebe metade da experiência do que o exército
faz.

**Construir.** Como no original, o herói ergue e conserta construções, menos torres e muros, com habilidade
`7 + inteligência/3`, até 20.

### Itens e poções

- São 11 lugares: arma, armadura, manto, escudo, 2 anéis, cabeça, estandarte, botas e 2 amuletos. A mochila da
  batalha tem 12 espaços. Um conjunto só vale completo.
- A poção de vida cura 20% (no mínimo 50) e a de mana devolve 20% (no mínimo 30). Todo herói entra na batalha com
  pelo menos 4 de vida; as que sobram ficam para a próxima.
- **Baús.** Na batalha avulsa são de 3 a 14, conforme o mapa, longe dos castelos. Os cenários usam os lugares que
  eles mesmos marcam. Três em cada quatro têm um item, sorteado pela raridade.
- **Lojas.** Até 6 itens, por 4× o valor do arquivo em ouro, e poções por 75. Compram pela metade do preço. Quem
  ataca uma loja paga 25% a mais em todas; quem a destrói, mais 50%.
- **Morte.** O que está vestido fica com o herói; a mochila e as poções caem num baú onde ele morreu.
- O herói da máquina também pega baús, bebe poções e cumpre missões, do segundo nível em diante.
- Na campanha, o que não couber na mochila dela, ou for repetido, vira coroas pela metade do valor.

### Missões

Santuários e mausoléus oferecem as missões de `Quest.xcr`, uma por vez e só as que dá para cumprir naquela
batalha. O prazo, o descanso depois dela e o prêmio vêm do arquivo; cumprir dá mais 10 de experiência. Onde o
original ensina uma perícia ao herói, aqui ele aprende uma das magias que ainda não sabe ou, se já sabe todas, ganha
500 de cristal.

### Magias

O mana é `30 + 10 × inteligência + 2 × nível`, mais o dos itens. `P` é a inteligência mais a força das magias dos
itens; os alcances estão em células.

| Magia | Mana | Raio | Espera (s) | Efeito |
| --- | --- | --- | --- | --- |
| Cura | 20 | 7 | 20 | `25 + 6P` de vida; tira veneno e doença |
| Raio | 18 | 1 | 8 | `30 + 8P` de dano elétrico |
| Convocação | 40 | — | 60 | `2 + P/4` tropas |
| Fúria | 25 | 7 | 45 | os aliados atacam mais rápido por `20 + 2P` s |
| Retorno | 30 | 5 | 90 | leva as tropas à base |
| Pavor | 30 | 3 | 45 | os inimigos fogem por `8 + P/2` s |
| Anel de Fogo | 28 | 4 | 20 | `25 + 6P` de dano de fogo; deixa em chamas |
| Tempestade de Gelo | 35 | 3 | 30 | `20 + 5P` de dano de gelo; congela por `5 + P/4` s |
| Nuvem de Veneno | 25 | 8 | 40 | veneno e doença por `40 + 2P` s |
| Rajada Psíquica | 35 | 7 | 60 | atordoa por `4 + P/4` s |
| Assombro | 20 | 8 | 45 | os inimigos ficam lentos e não atiram por `20 + P` s |
| Chama da Alma | 30 | 7 | 60 | `4 + P/2` de experiência às tropas |
| Poder da Terra | 25 | 9 | 45 | conserta `20 + 2P` % das construções |
| Tomar Minas | 45 | 10 | 90 | converte as minas na hora |
| Portão Demoníaco | 80 | — | 150 | um demônio |
| Chamado das Pedras | 55 | — | 90 | `1 + P/15` elementais da terra |
| Chamado de Kargoth | 90 | — | 240 | 8 aranhas e 8 rainhas |
| Armagedom | 100 | 12 | 240 | `60 + 10P` às tropas e `150 + 25P` às construções inimigas |

Todo herói sabe as seis primeiras. As outras vêm das missões ou das trapaças, dentro ou fora da partida. Efeitos que duram podem
ser resistidos.

## Economia

Cada mina rende, a cada 10 segundos, `5 × 2^nível + 2 por trabalhador dentro + 2 por pesquisa de
renda`. Os quatro recursos são ouro, metal, cristal e pedra.

## Construções

- **Converter.** O herói avança ao mesmo tempo em todas as construções prontas dentro do raio de comando, neutras
  ou inimigas. Ficam de fora torres, muros, covis e castelos que tenham dono. Cada uma leva metade dos segundos
  do arquivo, menos com carisma (+5% por ponto) e as pesquisas de conversão; as inimigas que não são minas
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

Capturar a bandeira é só do jogo em rede e chega com ele.

- **Níveis da máquina.** Do Escudeiro ao Imperador mudam o tempo entre decisões, os construtores, o tamanho e o
  intervalo dos ataques. Os três mais altos recebem uma pequena ajuda de renda.
- **Rendição.** Depois de 5 minutos, a máquina sem herói, general, construtor nem prédio que treine alguém desiste,
  se tiver menos de 5 tropas.
- **Sem castelo.** Cada lado começa só com o herói e pelo menos 10 pontos de tropas, e ninguém pode erguer um.
- **Eu sou o maior!** Névoa ligada, mapa escondido, sem missões nem muros, 5 pontos de tropas, castelo até o nível 5
  e adversários imperadores com heróis no nível 50 (100 no original). A vitória dá 30 de experiência a mais.
- **Herói emprestado.** Do nível 4 ao 50, com os pontos para gastar na partida e uma magia a cada quatro níveis.
- **Tempo que muda.** Chuva e noite vão e vêm, de um a dois minutos e meio cada.
- **Mapas sorteados.** Usam os blocos do jogo com um gerador próprio; a mesma receita e a mesma semente dão o mesmo
  mapa.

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

**Escolhas do Etheria**

- O herói começa no nível 1 com 2 pontos de atributo e é separado do herói das batalhas avulsas.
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
  em uso e volta com o que achar. O motor não tem as habilidades de herói do original, então cada poder vira o bônus mais
  parecido ([`Gear.kt`](../core/src/main/kotlin/io/github/ald3b4r4n/etheria/core/campaign/Gear.kt)).
- Lojas e tavernas mudam a cada dia, e recarregar a campanha não muda a sorte.
- Os vizinhos de lugares já visitados aparecem no mapa quando a história anda.
- Desistir conta como derrota, mas o séquito volta. Numa emboscada é possível voltar atrás.
- **Reforços do cenário.** Os que vêm de tempos em tempos param enquanto o lado tiver 60 tropas ou 6 construtores.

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

## Diferenças conhecidas

- Não há jogo em rede nem editor de mapas.
- Faltam as classes, as habilidades e as outras magias do herói original.
- Magias, efeitos especiais e a inteligência da máquina são implementações próprias. Fogo, raios, explosões e
  magias são calculados na placa de vídeo ([`fx.frag`](../engine/shaders/fx.frag)); a opção **Efeitos** volta aos
  desenhos do jogo onde eles existem.
- O castelo também treina o construtor da raça, para ninguém ficar sem saída se perder todos.
