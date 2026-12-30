Etheria is a native, open-source reimplementation of the Warlords Battlecry III engine for Android
and Windows, written from scratch in C++20 and Vulkan. It is not an emulator, and game data is not
included: you need your own copy of the game.

<p align="center">
  <img src="art/emblem.png" width="160" alt="Etheria" />
</p>

<h1 align="center">Etheria</h1>

<p align="center">
  Warlords Battlecry III no celular e no Windows, com motor próprio em Vulkan, AMD FSR 1.0,
  widescreen, painel de trapaças, mods e atualização automática.
</p>

<p align="center">
  <a href="https://github.com/Ald3b4r4n/Etheria/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/Ald3b4r4n/Etheria?include_prereleases&color=b3261e"></a>
  <a href="https://github.com/Ald3b4r4n/Etheria/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/Ald3b4r4n/Etheria/total?color=e0a030"></a>
  <a href="LICENSE"><img alt="MIT" src="https://img.shields.io/badge/licença-MIT-4a90a4"></a>
</p>

**English:** play Warlords Battlecry III skirmishes on Android and Windows with a new engine: Vulkan,
AMD FSR 1.0, any resolution and aspect ratio, touch controls, cheats panel, mods and automatic
updates. The app is available in English, Portuguese and Spanish. Game data is not included: you need
the folder of your installed copy, version 1.03.

**Español:** juega las batallas de Warlords Battlecry III en Android y Windows con un motor nuevo:
Vulkan, AMD FSR 1.0, cualquier resolución y formato, controles táctiles, panel de trucos, mods y
actualizaciones automáticas. La aplicación está en español, inglés y portugués. Los datos del juego no
están incluidos: necesitas la carpeta de tu copia instalada, versión 1.03.

> **Os dados do jogo não estão incluídos.** É preciso a pasta do Warlords Battlecry III instalado,
> versão 1.03 (com `Assets`, `English` e `Scenario` dentro). O jogo é vendido na
> [GOG](https://www.gog.com/game/warlords_battlecry_3) e na Steam.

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

**Android:** copie a pasta do jogo instalado para o celular, abra o Etheria e escolha essa pasta. O
aplicativo guarda uma cópia própria (cerca de 1 GB); depois disso a pasta copiada pode ser apagada.

## O que funciona

- **Batalha avulsa** nos mapas do jogo, com até 8 lados, times, as 16 raças e a máquina em vários
  níveis de dificuldade.
- **Economia e base**: os quatro recursos, minas, conversão, construção, níveis do castelo, torres,
  muros e pesquisas de cada raça.
- **Exército**: tropas de todas as raças, atributos lidos dos seus arquivos, experiência, magias e
  grupos.
- **Herói que continua de uma batalha para a outra**, com nível, atributos e classe.
- **Partidas salvas**, salvamento rápido e automático.
- **Mods**: raças, tropas, prédios, mapas e imagens em arquivos de texto e PNG. Veja
  [docs/MODS.md](docs/MODS.md).

## O que ainda não existe

- Campanha e missões do original.
- Jogo em rede.
- Um comportamento idêntico ao original: as fórmulas de combate, as magias e a máquina foram escritas
  para este motor. As diferenças estão em [docs/REGRAS.md](docs/REGRAS.md).

## Imagem

O mundo é desenhado em 1:1 e ampliado na placa de vídeo até a resolução da tela, em qualquer formato
(16:9, 21:9, telas de celular).

- **AMD FSR 1.0** (EASU e RCAS), bicúbica, pixels nítidos ou suave.
- **Contornos suaves** antes da ampliação, para arredondar o serrilhado dos sprites.
- Brilho das luzes, água viva, cores, contraste, gama, temperatura, vinheta, correção de degradês e
  tela de tubo (CRT).
- Estilos prontos, para não precisar mexer em cada ajuste.

## Controles

| Ação | Mouse e teclado | Toque |
| --- | --- | --- |
| Selecionar | clique, ou arrastar uma caixa | toque; segurar e arrastar faz a caixa |
| Dar ordem | botão direito | toque no destino |
| Mover a câmera | setas, borda da tela ou botão do meio | arrastar com um dedo |
| Aproximar | roda | pinça |
| Herói, construtor parado, exército | F1, F2, F3 | botões na tela |
| Grupos | Ctrl+0–9 grava, 0–9 chama | — |
| Salvar e carregar rápido | F5 e F9 | menu |
| Pausa, velocidade | P, `+` e `-` | botões na tela |
| Trapaças | F10 | botão das caveiras |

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
| `core/` | configurações, importação, mods, partidas salvas e versões (Kotlin) |
| `ui/` | telas do aplicativo, comuns às duas plataformas (Compose) |
| `android/`, `desktop/` | os aplicativos |
| `docs/` | [formatos](docs/FORMATOS.md), [regras](docs/REGRAS.md) e [mods](docs/MODS.md) |
| `tools/data/` | leitores dos formatos em Python |

A organização do projeto foi inspirada no [openaok](https://github.com/Zaydme/openaok).

## Licença

O código do Etheria está sob a [licença MIT](LICENSE). Os componentes de terceiros estão em
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Warlords Battlecry é marca dos respectivos donos. Este projeto não é afiliado a eles e não distribui
nenhum arquivo do jogo.
