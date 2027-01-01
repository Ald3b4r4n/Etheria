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

Uma folha de quadros: colunas são os quadros da animação, linhas são as direções, a partir do norte e no sentido
horário. Nas de projétil com 16 linhas, as oito primeiras são essas e as outras oito são as direções do meio. Na folha
`IMAP`, a linha 4 é o baú, fechado e aberto.

| Posição | Conteúdo |
| --- | --- |
| 0 | `RS` (sombra em trechos) ou `RL` (um byte por pixel, sombra pela paleta) |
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

Nas folhas `RL` a sombra são os índices `FA` a `FE` com a paleta em magenta escuro, sem verde: `(140, 0, 140)`
para a sombra cheia até `(247, 0, 247)` na borda. Nos dois tipos, os índices 239 a 249 em magenta cheio com
algum verde, como `(255, 90, 255)`, são um brilho translúcido em volta da figura.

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
| `SIDH` | 44 bytes por lado: ativo, raça, time em `08`, sem herói em `0A`, recursos em `0C`, inteligência em `10`, sem séquito em `12` (todos `u16`) e posição inicial em `14` e `18` |
| `SM24` | minimapa de 128 × 128 em BGR |
| `MAPH` | 16 bytes por ladrilho de 10 × 10 células: código do terreno (4 letras) e quadrante em `06` (bit 0 = x, bit 1 = y) |
| `FTRH` | enfeite ou obstáculo: código, posição em pixels em `10` e `14` |
| `BLDH` | construção já colocada: código, posição em `10` e `14`, lado em `64` |
| `ARMH` | tropa já colocada: código, posição em `08` e `0C`, lado em `94` |
| `ITMH` | baú: posição em `10` e `14`; o item é sorteado no começo da batalha |
| `EFFH` | efeito preso ao mapa: nome nos 20 primeiros bytes, posição em `14` e `18` |
| `EVSH` | gatilhos do cenário (abaixo) |

O lado 6 é o dos animais e das construções sem dono.

**`EVSH`** guarda registros de 1196 bytes, e o primeiro não conta. Valem tantos registros quantos têm o byte
`4A9` igual a 1, e só os que têm o `u32` em `480` diferente de zero; o resto é sobra do editor.

| Posição | Conteúdo |
| --- | --- |
| `00` `02` `04` | lado, condição e quantidade (na de tempo, quantas vezes) |
| `08` | argumento, ou o código de uma tropa ou construção |
| `0C` `0E` | marcas exigidas (uma por bit) e raio |
| `10` | 4 efeitos de 284 bytes: ligado, quem, lado, tipo, dois parâmetros, código em `0C`, texto em `10` (260 bytes), posição em `114` e `118` |
| `486` | repetições (0 é sem fim) |
| `49E` | condição de tempo: segundos até disparar e entre uma vez e outra |
| `4A0` `4A4` | posição da condição |

As condições e os efeitos conhecidos são os `enum` `Cond` e `Effect` de
[`scenario.h`](../engine/src/data/scenario.h), no `namespace trig`.

O texto de uma mensagem é um código da lista de textos do jogo ou, quando não há código igual, o próprio texto:
`Nome: fala` põe o nome em cima e `|` separa as páginas.

### Terrenos

As quatro letras de um ladrilho dizem o que ele liga: `T`, o terreno de base, o vizinho e, por último, quais dos quatro
cantos são do vizinho. `X` no lugar do vizinho é o ladrilho liso (`TGX0`), `R` é estrada e `B`, mureta; nesses dois a
última letra diz para que lados o caminho sai. As tabelas estão em [`terrain.cpp`](../engine/src/data/terrain.cpp).

### Mapas do jogador

O editor grava o mesmo formato em `maps/NOME.SCN`, na pasta `user`; o nome do mapa fica em Latin-1, com até 31 letras. O
que ainda não foi gravado fica em `NOME.SCN.draft`. No motor esses mapas têm `@` na frente do nome, e nunca se confundem
com os do jogo nem com os dos mods. Uma partida salva num deles leva uma cópia do mapa ao lado, em `saves/NOME.scn`.

## Campanha

| Arquivo | Conteúdo |
| --- | --- |
| `English/Campaign.xcr` | lugares, ações, emboscadas, mapas, bênçãos e dicas, em XML |
| `English/Items.xcr` | itens e conjuntos (`Items.xml`) |
| `English/Quest.xcr` | missões dos santuários (`Bmsh.dat`) e dos mausoléus (`Bzma.dat`), com os textos em `Quest.cfg` |
| `Video/*.bik` | logotipo, abertura e os oito episódios |
| `English/Mercenaries.xcr` | bandos de mercenários (`Mercenaries.xml`) |
| `English/Campaign/*.xml` | cenas: textos, tempo de cada um e o arquivo da narração |
| `NamingSets/*.nam` | regras para sortear nomes |
| `RandomData.xcr` | blocos de 3 × 3 ladrilhos dos mapas aleatórios |
| `Assets/Heroes/Portraits.xcr` | 90 retratos de herói, de `Portrait00.bmp` a `Portrait89.bmp` |

**`Bmsh.dat` e `Bzma.dat`**: quantidade (`u16`) em `06`, um byte por missão a partir de `08` (0 = desligada) e, a
partir de `D0`, registros de 102 bytes:

| Posição | Conteúdo |
| --- | --- |
| `00` `02` | prazo e descanso, em segundos |
| `04` `09` | código do retrato e lista de nomes de quem oferece |
| `0A` `0C` `0E` | tipo, quantidade e código da tropa, construção ou recurso |
| `1E` a `22` | quais prêmios valem: recursos, líder, tropas, pesquisa e item |
| `24` | ouro, metal, cristal e pedra |
| `2C` `32` | código e experiência do líder |
| `34` `36` `3C` `3E` | tropas: quantas, código, experiência, se têm nome e de qual lista |
| `40` `4E` | código da pesquisa e número do item |

Os tipos são trazer recursos (0), matar (1), destruir (2), converter (3), matar um herói (5), matar uma tropa (6),
destruir uma construção (7) e ter uma construção (9). Os textos se chamam `[BMSH_nnn_NEWQ]`, com `NAME`, `NEWQ`,
`INST`, `CONT`, `CMPL` e `REPT` no fim.

O XML do jogo não é bem formado (marcas sem barra ou sem fechamento, fechamentos com espaço, como
`</ Action >`, e texto fora de lugar), por isso há um leitor tolerante em [`LooseXml.kt`](../core/src/main/kotlin/io/github/ald3b4r4n/etheria/core/campaign/LooseXml.kt).

O aplicativo e o motor conversam por dois arquivos de texto: `match.ini`, com a batalha a jogar, e
`result.ini`, com o que aconteceu. Na campanha os dois levam a mesma marca (`campanha:ação:semente`), e um
resultado com outra marca é ignorado. O retrato escolhido vai em `portrait` (−1 é o da raça), no `match.ini`, no
`hero.ini` e, como `hero.portrait`, no arquivo da campanha.

Os itens vão nos três em `worn` (11 números, na ordem dos lugares), `bag` (12) e `potions` (vida e mana), com o
prefixo `hero.` quando o herói vem no `match.ini`. Com o mesmo prefixo vão `race` (a letra), `class` (o nome em
`heroes.txt`), `attr0` a `attr3`, `points`, `skills` (`habilidade:pontos`, separados por vírgula), `skillpoints` e
`omni` (a trapaça de todas as magias). Só no `match.ini` há `hero.bonus` e `hero.gifts`, o que as bênçãos da campanha
dão em bônus e em habilidades. Um `hero.ini` sem `class` é de antes da 0.15.0. O tutorial é uma batalha com a marca `tutorial`. No lugar do
arquivo do mapa pode vir a receita de um mapa sorteado:
`random:tamanho,terreno,templos,feras,recursos,jogadores,semente,lugares`.

Na primeira abertura de cada versão o motor tira da cópia do jogador o que o aplicativo mostra e guarda no cache,
nunca no pacote. Para a campanha são `campaign/` (mapa-múndi, itens e as folhas `walk_<raça>.png` e
`walk_<raça>_new.png`, com 8 passos por 8 direções a partir do norte), `portraits/` e `sounds/`. O `catalog.json`
(versão 4) traz os mapas, as raças e as tropas, e os nomes das classes, habilidades, escolas e magias em inglês; o
aplicativo os traduz com o `gametext.tsv`. O `mark` geral é a marca das regras do jogo, já com os mods, e o de cada
mapa é a do arquivo dele: em rede, só começa quem tem as mesmas.

## Arquivos próprios do Etheria

No Windows, `heroes.pack` e `files.pack` ficam ao lado de `etheria-engine.exe`, na pasta `app/resources`. No Android,
vão dentro da biblioteca do motor.

**`heroes.pack`** (`ETPK`): os bonecos em alta resolução. Depois da marca e da quantidade (`u32`), 16 bytes por
arte: código, reserva, início e tamanho. Cada arte (`ESP1`) tem a escala (`float`, pixels da folha por pixel do
mapa), uma paleta de 256 cores RGBA e as animações, com 52 bytes de medidas cada, a posição dos quadros, uma folha
em JPEG e a máscara. Os 16 tons da paleta a partir do 224 recebem a cor do time.

**`files.pack`** (`ETPF`): a raça que vem com o aplicativo, o baú, os frascos das poções e os retratos da história. Depois da marca e da quantidade, 32 bytes por arquivo
(nome em 24, início e tamanho) e os arquivos em seguida. É feito por
[`pack_files.py`](../scripts/pack_files.py) a partir de `engine/assets/race`, `engine/assets/art` e `art/story`. Um
mod com um arquivo de mesmo nome vale mais.

**[`heroes.txt`](../shared/heroes.txt)**: o herói, em texto, igual para o motor e o aplicativo. `race` e `class` trazem os
quatro atributos e as habilidades como `número:nível em que abre:pontos`; `class` tem ainda vida, vida por nível, mana
e armadura. `school` tem o custo das dez magias de uma escola, e `skill`, quanto vale cada ponto e o texto nas três
línguas. Os nomes não estão nele: vêm da cópia do jogador.

**`gametext.tsv`**: a tradução dos textos do jogo. Cada linha tem a marca do texto em inglês (um número de 64 bits,
nunca o texto) e a versão em português e em espanhol. Assim nenhum texto do original é distribuído.

**`match.ini`** em rede: além das chaves da batalha, `net.port` e `net.token` (onde o motor encontra o aplicativo, neste
aparelho) e `net.me` (o lado daqui). Cada jogador tem `pN.ctl=human` e o herói dele em `pN.hero.*`. Os recados da
rede estão em [REDE.md](REDE.md).

## BIK: vídeos

Os vídeos são Bink, revisão `i` (`BIKi`): 640 × 320 (o logotipo, 640 × 480), 15 quadros por segundo e uma
faixa de som. O decodificador é nosso, em Kotlin puro
([`core/.../video`](../core/src/main/kotlin/io/github/ald3b4r4n/etheria/core/video)), e lê o arquivo direto da cópia
do jogador. A narração e o tempo das legendas vêm da cena de mesmo nome em `English/Campaign`.

## TER e FEA: terreno e enfeites

`TER`: 4 bytes de cabeçalho e uma grade de 20 × 20 células de 4 bytes, coluna por coluna. O byte alto
do primeiro `u16` é o tipo (3 água, 5 lava, 9 abismo); o segundo `u16` diz se a célula é livre.

`FEA`: largura e altura em `18` e `19` e, a partir de `1A`, uma linha de `u16` por fileira com as
células livres.

## Tabelas de texto

`Army.cfg`, `Building.cfg`, `Help.cfg` e companhia são texto em Latin-1, com seções `[NOME]` e
comentários `//`. O custo e o tempo das pesquisas ficam no executável do original; aqui eles são uma
tabela de números em [`research_costs.inc`](../engine/src/data/research_costs.inc).
