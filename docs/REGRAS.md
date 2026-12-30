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

O comando do herói vale até 7 células: até +8 de combate (2 + carisma/3) e +2 de velocidade. Ele ganha
2 pontos de atributo por nível, até o nível 50, e recebe metade da experiência do que o exército faz.

## Economia

Cada mina rende, a cada 10 segundos, `5 × 2^nível + 2 por trabalhador dentro + 2 por pesquisa de
renda`. Os quatro recursos são ouro, metal, cristal e pedra.

## Diferenças conhecidas

- A campanha e as missões do original não existem aqui: há batalha avulsa contra a máquina.
- Não há jogo em rede.
- Magias, efeitos especiais e a inteligência da máquina são implementações próprias.
- O castelo também treina o construtor da raça, para ninguém ficar sem saída se perder todos.
