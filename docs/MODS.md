# Mods: raças, tropas, prédios, mapas e imagens

Um mod é uma pasta com arquivos de texto e imagens. Não é preciso compilar nada.

## Onde fica

| Sistema | Pasta |
| --- | --- |
| Windows | `%APPDATA%\Etheria\user\mods\` |
| Android | importe pelo aplicativo, em **Ajustes → Mods** (um `.zip` com a pasta dentro) |

Cada mod tem a própria pasta, com um `mod.ini`:

```ini
name = Guardiões do Cristal
description = Raça de exemplo.
```

O que está num mod substitui o arquivo de mesmo nome do jogo. Os `.cfg` são somados aos do jogo.
Os arquivos originais nunca são alterados. Um exemplo completo está em
[`exemplo-mod/Guardioes do Cristal`](exemplo-mod/Guardioes%20do%20Cristal).

Partidas salvas dependem dos mods: carregue com os mesmos mods ligados.

## Códigos

Tropas, prédios e pesquisas têm um código de 4 letras. O nome do arquivo é o código: `AZGX.unit` cria
a tropa `AZGX`. No jogo original, tropas começam com `A`, prédios com `B` e pesquisas com `P`; a
segunda letra costuma ser a da raça.

## Raça: `Nome.race`

```ini
# letra livre: C I J N Q S T Y Z (X é a dos Caçadores de Demônios)
letter = Z
name = Guardiões do Cristal
# interface e retrato de uma raça do jogo
art = HighElf
hero = AEHX
# o que o construtor levanta; o castelo vem primeiro
build = BKE0, BATG, BASR
towers = BWTM
# muros e portões que o construtor levanta (opcional)
walls = BWG0, BWG1, BWG2
# tropas, pesquisas e o próximo nível de cada prédio
make.BKE0 = AEBX, AZGX, BKE1
# o que uma coisa exige
need.AZLX = BASR
```

Comentários começam com `#` e ficam em linha própria.

Um exemplo maior é a raça que vem com o Etheria: os Caçadores de Demônios estão em
[`engine/assets/race`](../engine/assets/race), nos mesmos formatos desta página.

O castelo precisa treinar um construtor (`AEBX` no exemplo) e ter os níveis em `make.`.

## Tropa: `CODIGO.unit`

Parte de uma tropa existente (`base`) e muda só o que for escrito:

`base`, `art`, `race`, `name`, `description`, `life`, `combat`, `speed`, `view`, `armor`, `resist`,
`damage`, `damagetype`, `range`, `time`, `buildskill`, `xp`, `projectile`, `gold`, `metal`, `crystal`,
`stone`, e mais:

| Chave | O que faz |
| --- | --- |
| `versus` | dano multiplicado contra um tipo de inimigo: `evil 2` dobra contra os maus. Tipos: `buildings`, `cavalry`, `large`, `small`, `hero`, `evil`, `good` ou a letra de uma raça |
| `abilities` | troca as habilidades da tropa de base: `ignorearmor`, `terror`, `fear`, `awe`, `chaos`, `poison`, `disease`, `splash`, `converter`, `vampirism`, `fastattack`, `slowattack`, `critical`, `resistmissile`, `miner`, `builder` |
| `general` | `1` se a tropa é general; só conta junto com `abilities` |
| `info` | a linha de habilidades mostrada no painel |

As pesquisas que melhoram a tropa de base valem também para a nova.

## Prédio: `CODIGO.build`

`base`, `art`, `name`, `description`, `life`, `armor`, `view`, `time`, `damage`, `range`, `combat`,
`armylimit`, `level`, `keep`, `gold`, `metal`, `crystal`, `stone`.

## Imagens

Coloque `CODIGO.png` (e `CODIGOW.png`, `CODIGOF.png`… para as outras animações) com a mesma
disposição da folha original: colunas são quadros, linhas são direções. Verde puro (só o canal verde)
vira a cor do time. Os sufixos estão em [FORMATOS.md](FORMATOS.md).

## Sons

Coloque `CODIGO` + `Ready`, `Select1`, `Select2`, `Order1`, `Order2` ou `Deathblow` + `.wav` (PCM ou IMA ADPCM).
Para falar mais de uma língua, ponha `_pt`, `_es` ou `_en` antes de `.wav`: `AZGXSelect1_pt.wav`. Sem a língua do
jogador, vale o arquivo sem sufixo e, na falta dele, o inglês.

## Mapas

Um `.SCN` dentro do mod aparece na lista de mapas da batalha.

## Se algo não aparecer

Veja `log.txt` na pasta `user`. Um `.unit` ou `.build` sem `base` válida, ou uma raça com letra já
usada, é ignorado.
