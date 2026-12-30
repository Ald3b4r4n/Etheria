# Formatos de arquivo

Notas de interoperabilidade do Warlords Battlecry III 1.03, levantadas a partir dos arquivos de uma
instalação e conferidas pelo motor. Tudo é little-endian. Os leitores de referência estão em
[`engine/src/data`](../engine/src/data) (C++) e [`tools/data`](../tools/data) (Python).

Este repositório descreve os formatos; ele não contém nenhum arquivo do jogo.

## XCR: contêiner

`Assets/*.xcr`, `English/*.xcr` e semelhantes.

| Posição | Conteúdo |
| --- | --- |
| 0 | assinatura `xcr File 1.00` em 20 bytes |
| 20 | `u32` quantidade de entradas |
| 24 | `u32` tamanho total do arquivo |
| 28 | tabela: um registro de 532 bytes por entrada |

Registro: nome (256 bytes, terminado em zero), caminho original (256 bytes), `u32` posição, `u32`
tamanho, `u32` reservado, `u32` soma de verificação e `u32` marcas. O bit 0 das marcas indica que o
conteúdo está cifrado por substituição de bytes. A tabela de substituição sai de um gerador
congruencial de 16 bits (`x = x * 0x6255 + 0x3619`, semente `0x2D8`): cada valor inédito é a cifra do
próximo byte em claro.

Quando o mesmo nome existe em vários contêineres, vale o do patch.

## RLE: sprites

Uma folha de quadros: colunas são os quadros da animação, linhas são as direções.

| Posição | Conteúdo |
| --- | --- |
| 0 | `RS` (com sombra) ou `RL` (sem sombra) |
| 2 | `u32` tamanho do corpo |
| 6 | `u16` largura, `u16` altura |
| 10 | 8 paletas de 256 cores RGB 5-6-5 |
| 4106 | `u32` bytes por tabela de linhas, `u32` bytes das tabelas, `u16` quantidade de tabelas, `u16` reservado |
| 4118 | corpo: tabelas com a posição de cada linha e, depois, os códigos |

| Código | Significado |
| --- | --- |
| `00`–`F9` | um pixel com essa cor da paleta |
| `FA n` | `n` pixels de sombra cheia (só em `RS`) |
| `FB`–`FE` | um pixel de borda de sombra, da mais escura à mais clara (só em `RS`) |
| `FF n` | `n` pixels transparentes; `FF FF` no começo é uma linha vazia |

As cores 224 a 239 da paleta são a **cor do time**. A maioria das folhas usa uma rampa verde; várias
usam uma rampa azul ou vermelha pura. O motor reconhece as três e pinta com a cor do jogador.

Animações de uma tropa `AXXX`: `AXXX` parada, `AXXXW` andando, `AXXXF` lutando, `AXXXD` morrendo,
`AXXXA` ociosa, `AXXXZ` construindo, `AXXXC` convertendo, `AXXXS` lançando magia, `AXXXI` ícone.

## ANI: medidas das animações

Nove registros de 26 bytes, na ordem da lista acima: presente (`u8`), quadros (`u8`), e depois, a
partir do byte 4 e em `i16`: ponto de apoio x/y, largura e altura do quadro, elipse de seleção
(x, y, largura, altura). O `i16` do byte 24 é o quadro em que o golpe acerta.

## ARM e BUI: tropas e construções

Registros de tamanho fixo com `i16`. Campos usados pelo motor:

| ARM | Campo | BUI | Campo |
| --- | --- | --- | --- |
| `1C` | tempo de treino | `1A` | tempo de obra |
| `1E` | combate | `1C`–`22` | ouro, metal, cristal, pedra |
| `20` | velocidade | `24` | combate |
| `22` | resistência | `28` | armadura |
| `24` | vida | `2A` | vida |
| `26` | visão | `2C` | visão |
| `28` | armadura | `2E` | dificuldade de conversão |
| `32` | dano | `38` | dano |
| `34` | tipo de dano | `3A` | tipo de dano |
| `36` | alcance | `3C` | alcance |
| `5E`–`64` | ouro, metal, cristal, pedra | `3E`, `3F` | largura e altura em células (`u8`) |
| `6C` | habilidade de construir | `40` | 16 linhas de `u16`: células livres da base |
| `CA` | experiência que vale | | |

## SCN: mapas

Sequência de blocos: nome de 4 letras, `u32` tamanho (contando os 8 bytes do cabeçalho), conteúdo.

| Bloco | Conteúdo |
| --- | --- |
| `SCNH` | nome em `20` (32 bytes), jogadores em `40`, largura e altura em células em `44` e `48` |
| `SIDH` | 44 bytes por lado: ativo (`u16`), raça (`u16`), posição inicial em `14` e `18` |
| `SM24` | minimapa de 128 × 128 em BGR |
| `MAPH` | 16 bytes por ladrilho: código do terreno (4 letras) e quadrante em `06` |
| `FTRH` | enfeite ou obstáculo: código, posição em pixels em `10` e `14` |
| `BLDH` | construção já colocada: código, lado em `0C`, posição |
| `ARMH` | tropa já colocada: código, lado em `04`, posição |

## TER e FEA: terreno e enfeites

`TER`: 4 bytes de cabeçalho e uma grade de 20 × 20 células de 4 bytes, coluna por coluna. O byte alto
do primeiro `u16` é o tipo (3 água, 5 lava, 9 abismo); o segundo `u16` diz se a célula é livre.

`FEA`: largura e altura em `18` e `19` e, a partir de `1A`, uma linha de `u16` por fileira com as
células livres.

## Tabelas de texto

`Army.cfg`, `Building.cfg`, `Help.cfg` e companhia são texto em Latin-1, com seções `[NOME]` e
comentários `//`. O custo e o tempo das pesquisas ficam no executável do original; aqui eles são uma
tabela de números em [`research_costs.inc`](../engine/src/data/research_costs.inc).
