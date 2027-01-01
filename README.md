Etheria is a native, open-source reimplementation of the Warlords Battlecry III engine for Android
and Windows, written from scratch in C++20 and Vulkan. It is not an emulator, and game data is not
included: you need your own copy of the game.

<p align="center">
  <img src="art/emblem.png" width="160" alt="Etheria" />
</p>

<p align="center">
  <b>Português</b> · <a href="README.en.md">English</a> · <a href="README.es.md">Español</a>
</p>

<h1 align="center">Etheria</h1>

<p align="center">
  Warlords Battlecry III no celular e no Windows, com motor próprio em Vulkan, AMD FSR 1.0,
  heróis recriados, uma raça nova, widescreen, painel de trapaças, mods e atualização automática.
</p>

<p align="center">
  <a href="https://github.com/Ald3b4r4n/Etheria/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/Ald3b4r4n/Etheria?include_prereleases&color=b3261e"></a>
  <a href="https://github.com/Ald3b4r4n/Etheria/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/Ald3b4r4n/Etheria/total?color=e0a030"></a>
  <a href="LICENSE"><img alt="MIT" src="https://img.shields.io/badge/licença-MIT-4a90a4"></a>
</p>

> **O jogo não está incluído.** O Etheria é o motor: as imagens, os sons, os mapas e a história saem da sua cópia
> do Warlords Battlecry III, vendido na [GOG](https://www.gog.com/game/warlords_battlecry_3) e na
> [Steam](https://store.steampowered.com/app/433280/).

## Qual arquivo do jogo é preciso

| | |
| --- | --- |
| **Versão** | Warlords Battlecry III **1.03**, em inglês e sem mods |
| **Formato no Windows** | a **pasta do jogo já instalado** (cerca de 920 MB) |
| **Formato no Android** | a mesma pasta, copiada para o celular, ou um **`.zip`** dela |
| **O que tem de haver dentro** | as pastas `Assets`, `English` e `Scenario`, com os arquivos `.xcr` do jogo |
| **O que não serve** | o instalador (`.exe`, `.msi`, `.bin`), imagem de CD (`.iso`), `.rar`, `.7z` ou só o `Battlecry III.exe` |

**Como conferir a versão:** na pasta do jogo, clique com o botão direito em `Battlecry III.exe` →
Propriedades → Detalhes. A versão do arquivo deve ser **1.0.3.0**.

**Só tem o instalador?** Instale o jogo num PC com Windows e use a pasta que ele criar. Copie a pasta inteira,
sem mudar os nomes de dentro.

O Etheria foi testado com a edição 1.03 da GOG. A da Steam, as versões 1.00 a 1.02 e os remendos da comunidade
(1.03.24, 1.03.25 e outros) ainda não foram testados e podem não funcionar.

## Downloads

Na página de [releases](https://github.com/Ald3b4r4n/Etheria/releases):

| Arquivo | Plataforma |
| --- | --- |
| `Etheria-vX.Y.Z-android-arm64.apk` | Android 10 ou superior, arm64, com Vulkan |
| `Etheria-vX.Y.Z-windows-setup.exe` | Windows 10/11 64 bits, instalador (atualiza sozinho) |
| `Etheria-vX.Y.Z-Windows-x64.zip` | Windows, sem instalação, compatível com o RecompLauncher |
| `SHA256SUMS.txt` | Somas de verificação |

## Como começar

**Windows:** abra o Etheria e escolha a pasta do jogo instalado. Ela só é lida, nunca alterada.

**Android:** copie a pasta do jogo instalado (ou um `.zip` dela) para o celular, abra o Etheria e escolha-a. O
aplicativo guarda uma cópia própria e precisa de 1 GB livre; depois disso a pasta copiada pode ser apagada.

O aplicativo e a partida estão em português, inglês e espanhol, em **Ajustes → Idioma**: menus, tropas, magias,
itens, missões e história. A narração da campanha continua em inglês, como na sua cópia.

## O que funciona

- **Campanha**: a história do jogo, com o mapa de Etheria, 42 lugares, batalhas com conversas e
  objetivos, emboscadas, séquito, mercenários, itens, bênçãos, lojas e a relação com as 16 raças. O herói
  viaja pelo mapa à vista, a pé ou de barco. O mapa mostra quais batalhas dá para repetir. São três
  campanhas guardadas, em quatro dificuldades. Os textos e a narração saem da sua cópia do jogo.
- **Vídeos** do jogo original: o logotipo, a abertura e os oito episódios, com legendas nas três línguas.
- **Tutorial** do jogo original, da primeira mina à vitória, adaptado ao toque.
- **Batalha avulsa** nos mapas do jogo ou em mapas sorteados, com até 8 lados, times, 17 raças, a máquina em seis
  níveis e 13 condições de vitória.
- **Jogo em rede** para até 8 jogadores, entre celular e PC, com sala, conversa e volta para quem cair.
- **Editor de mapas** no celular e no PC: terreno, tropas, construções, lados e acontecimentos. Os mapas valem na
  batalha avulsa e em rede; quem entra na sala sem o mapa o recebe do anfitrião.
- **Missões, lojas, covis e baús** dentro das batalhas, com os 225 itens do jogo, conjuntos e poções. O que o
  herói carrega fica para a próxima.
- **Caçadores de Demônios**, a raça que nasceu no Etheria: 7 tropas, 7 construções, torre, vozes nas três línguas
  e Antonius Ravel, do jogo Mistress of Blood, como herói.
- **Heróis recriados** em alta resolução para as 17 raças, no retrato e na partida, e os retratos dos personagens da
  história. Os originais continuam a um toque, em **Ajustes**.
- **História** de cada povo, nas três línguas, e a linha do tempo do jogo original.
- **Economia e base**: os quatro recursos, minas, conversão, construção, níveis do castelo, torres,
  muros e pesquisas de cada raça.
- **Exército**: tropas de todas as raças, atributos lidos dos seus arquivos, experiência, magias,
  grupos, formações, atitudes, guarda e produção contínua.
- **Herói que continua de uma batalha para a outra**, com raça, uma das 28 classes, atributos, dez habilidades que
  abrem com o nível e um dos 90 retratos do jogo original.
- **As 130 magias** das 13 escolas, com livro de magias e efeitos próprios.
- **Trapaças** na partida e fora dela: dinheiro, itens, magias, pontos de exército, amizade com os povos e o
  herói. Dá para desligar em **Ajustes**.
- **Partidas salvas**, salvamento rápido e automático. Dentro de uma partida dá para abrir qualquer outra. Partidas,
  campanhas e heróis podem ser apagados e recomeçados.
- **Mods**: raças, tropas, prédios, mapas e imagens em arquivos de texto e PNG. Veja
  [docs/MODS.md](docs/MODS.md).

## O que ainda não existe

- Um comportamento idêntico ao original: as fórmulas de combate, as magias e a máquina foram escritas
  para este motor. As diferenças estão em [docs/REGRAS.md](docs/REGRAS.md).

## Jogar em rede

1. Um jogador abre a sala em **Em rede → Abrir sala** e escolhe o mapa e as regras.
2. Os outros entram na mesma tela: a sala aparece sozinha na rede local, ou se digita o endereço que o anfitrião vê.
3. Cada um escolhe a raça e marca **Estou pronto**. O anfitrião começa.

Todos precisam da mesma versão do Etheria, da própria cópia do jogo e dos mesmos mods ligados. Pela internet, o
anfitrião libera a porta **TCP 47330** no roteador, ou todos usam a mesma VPN. No Windows, aceite o pedido do firewall
na primeira sala. Como funciona por dentro: [docs/REDE.md](docs/REDE.md).

## Imagem

O mundo é desenhado em 1:1 e ampliado na placa de vídeo até a resolução da tela, em qualquer formato
(16:9, 21:9, telas de celular).

- **Resolução** automática ou escolhida: 360p, 480p, 540p, 720p, 900p, Full HD, 1440p, 4K e 8K. Como no original,
  ela diz quantas linhas do mapa cabem na vista: mais alta, mais campo e tropas menores. A interface não encolhe.
- **AMD FSR 1.0** (EASU e RCAS), bicúbica, pixels nítidos ou suave.
- **Contornos suaves** antes da ampliação, para arredondar o serrilhado dos sprites.
- Brilho das luzes, água viva, cores, contraste, gama, temperatura, vinheta, correção de degradês e
  tela de tubo (CRT).
- **Efeitos novos**: fogo, raios, explosões e magias na resolução da tela. Os originais ficam a um toque.
- Estilos prontos, para não precisar mexer em cada ajuste.

## Controles

| Ação | Mouse e teclado | Toque |
| --- | --- | --- |
| Selecionar | clique, ou arrastar uma caixa | toque; segurar e arrastar faz a caixa |
| Dar ordem | botão direito | toque no destino |
| Soltar a seleção | X do painel de seleção | X do painel, ou o botão voltar |
| Mover a câmera | setas, borda da tela ou botão do meio | arrastar com um dedo |
| Ir para outra região | clicar ou arrastar no minimapa | tocar ou arrastar no minimapa |
| Mandar tropas pelo minimapa | botão direito nele | Mover ou Atacar, e tocar nele |
| Aproximar | roda | pinça |
| Bolsa do herói e poções | I, H e M | botões acima do minimapa |
| Ficha do herói e livro de magias | F6 e F7 | botão Pontos do herói e o livro no menu de magias |
| Treinar sem parar | botão direito na tropa da grade | botão da espiral e a tropa |
| Herói, construtor parado, exército | F1, F2, F3 | botões na tela |
| Ver o raio de comando do herói | R | botão do anel |
| Converter tudo no raio | Ctrl+C | botão Converter |
| Girar a construção | R, antes de construir | botão Girar |
| Grupos | Ctrl+0–9 grava, 0–9 chama | — |
| Salvar e carregar rápido | F5 e F9 | menu |
| Pausa, velocidade | P, `+` e `-` | botões na tela |
| Conversa em rede | Enter; Ctrl+Enter aos aliados, Shift+Enter aos inimigos | botão do balão |
| Trapaças | F10; na campanha, a varinha | botão das caveiras; na campanha, a varinha |

A lista completa está na tela **Atalhos** do aplicativo e nas opções da partida.

## Compilar

Requisitos no Windows: JDK 17, Android SDK com NDK 28.2 e CMake 3.31.6, e o
[MSYS2](https://www.msys2.org/) com `mingw-w64-ucrt-x86_64-gcc`. Não é preciso Android Studio,
aparelho nem emulador: tudo sai do Gradle.

```powershell
# local.properties: sdk.dir=CAMINHO_DO_ANDROID_SDK
# keystore.properties: storeFile, storePassword, keyAlias, keyPassword (só para assinar o APK)
.\scripts\build.ps1       # testes, APK, instalador e zip em dist\, e limpa os resíduos
.\scripts\release.ps1     # publica dist\ como release no GitHub
```

| Pasta | Conteúdo |
| --- | --- |
| `engine/` | o motor: dados, simulação, Vulkan, interface da partida e testes (C++20, SDL2) |
| `core/` | campanha, jogo em rede, configurações, importação, mods, partidas salvas e versões (Kotlin) |
| `ui/` | telas do aplicativo, comuns às duas plataformas (Compose) |
| `android/`, `desktop/` | os aplicativos |
| `docs/` | [formatos](docs/FORMATOS.md), [regras](docs/REGRAS.md), [rede](docs/REDE.md) e [mods](docs/MODS.md) |
| `tools/data/` | leitores dos formatos em Python |

A organização do projeto foi inspirada no [openaok](https://github.com/Zaydme/openaok).

## Licença

O código do Etheria está sob a [licença MIT](LICENSE). Os componentes de terceiros estão em
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Warlords Battlecry é marca dos respectivos donos. Este projeto não é afiliado a eles e não distribui
nenhum arquivo do jogo.
