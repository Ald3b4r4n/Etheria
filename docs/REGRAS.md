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

## Economia

Cada mina rende, a cada 10 segundos, `5 × 2^nível + 2 por trabalhador dentro + 2 por pesquisa de
renda`. Os quatro recursos são ouro, metal, cristal e pedra.

## Construções

- **Converter.** O herói avança ao mesmo tempo em todas as construções prontas dentro do raio de comando, neutras
  ou inimigas. Ficam de fora torres, muros, covis e castelos que tenham dono. Cada uma leva metade dos segundos
  do arquivo, menos com carisma (+5% por ponto) e as pesquisas de conversão; as inimigas que não são minas
  levam o dobro.
- **Girar.** A arte do jogo tem um só ângulo por construção. Virar espelha o desenho e a base no chão, e por
  isso são duas direções. Outros ângulos exigiriam desenhos novos.
- **Muros.** As raças com três peças usam a de canto nas pontas e nas diagonais, a deitada nos trechos
  horizontais e a em pé nos verticais.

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
  de 1 a 12. O que sobra vira tropas sorteadas da raça. Mercenários não custam pontos.
- **Séquito.** Quem cai em batalha não volta. Depois de uma vitória, até 12 sobreviventes podem ser
  chamados para ele.
- **Herói inimigo sem nível no arquivo:** nível do jogador + dificuldade − 1.
- **Itens.** Espaços: arma, armadura, manto, escudo, cabeça, estandarte, botas, 2 anéis e 2 amuletos, e uma
  mochila de 30. O motor não tem as habilidades de herói do original, então cada poder vira o bônus mais
  parecido ([`Gear.kt`](../core/src/main/kotlin/io/github/ald3b4r4n/etheria/core/campaign/Gear.kt)).
- Lojas e tavernas mudam a cada dia, e recarregar a campanha não muda a sorte.
- Os vizinhos de lugares já visitados aparecem no mapa quando a história anda.
- Desistir conta como derrota, mas o séquito volta. Numa emboscada é possível voltar atrás.
- **Reforços do cenário.** Os que vêm de tempos em tempos param enquanto o lado tiver 60 tropas ou 6 construtores.
- Os mapas aleatórios usam os blocos do jogo com um gerador próprio.

**Correções nos dados**

- `ACT_WASTE_1` e `ACT_WASTE_2b` trazem uma condição trocada que deixaria a história sem saída; ela é
  corrigida ao ler.
- O bando de mercenários 34 cita uma tropa que não existe nas regras do jogo; ela é ignorada.

## Diferenças conhecidas

- Não há jogo em rede.
- Magias, efeitos especiais e a inteligência da máquina são implementações próprias.
- O castelo também treina o construtor da raça, para ninguém ficar sem saída se perder todos.
