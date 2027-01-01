Etheria is a native, open-source reimplementation of the Warlords Battlecry III engine for Android
and Windows, written from scratch in C++20 and Vulkan. It is not an emulator, and game data is not
included: you need your own copy of the game.

<p align="center">
  <img src="art/emblem.png" width="160" alt="Etheria" />
</p>

<p align="center">
  <a href="README.md">Português</a> · <b>English</b> · <a href="README.es.md">Español</a>
</p>

<h1 align="center">Etheria</h1>

<p align="center">
  Warlords Battlecry III on your phone and on Windows, with its own Vulkan engine, AMD FSR 1.0,
  remade heroes, a new race, widescreen, a cheats panel, mods and automatic updates.
</p>

<p align="center">
  <a href="https://github.com/Ald3b4r4n/Etheria/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/Ald3b4r4n/Etheria?include_prereleases&color=b3261e"></a>
  <a href="https://github.com/Ald3b4r4n/Etheria/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/Ald3b4r4n/Etheria/total?color=e0a030"></a>
  <a href="LICENSE"><img alt="MIT" src="https://img.shields.io/badge/license-MIT-4a90a4"></a>
</p>

> **The game is not included.** Etheria is the engine: pictures, sounds, maps and story come from your own copy
> of Warlords Battlecry III, sold on [GOG](https://www.gog.com/game/warlords_battlecry_3) and
> [Steam](https://store.steampowered.com/app/433280/).

## Which game files you need

| | |
| --- | --- |
| **Version** | Warlords Battlecry III **1.03**, in English, without mods |
| **Format on Windows** | the **folder of the installed game** (about 920 MB) |
| **Format on Android** | the same folder, copied to the phone, or a **`.zip`** of it |
| **What must be inside** | the `Assets`, `English` and `Scenario` folders, with the game's `.xcr` files |
| **What does not work** | the installer (`.exe`, `.msi`, `.bin`), a CD image (`.iso`), `.rar`, `.7z`, or `Battlecry III.exe` alone |

**How to check the version:** in the game folder, right-click `Battlecry III.exe` → Properties → Details. The
file version must be **1.0.3.0**.

**Only have the installer?** Install the game on a Windows PC and use the folder it creates. Copy the whole
folder and keep the names inside it as they are.

Etheria was tested with the GOG 1.03 edition. The Steam edition, versions 1.00 to 1.02 and the community patches
(1.03.24, 1.03.25 and others) have not been tested yet and may not work.

## Downloads

On the [releases](https://github.com/Ald3b4r4n/Etheria/releases) page:

| File | Platform |
| --- | --- |
| `Etheria-vX.Y.Z-android-arm64.apk` | Android 10 or later, arm64, with Vulkan |
| `Etheria-vX.Y.Z-windows-setup.exe` | Windows 10/11 64-bit, installer (updates itself) |
| `Etheria-vX.Y.Z-Windows-x64.zip` | Windows, no installation, works with RecompLauncher |
| `SHA256SUMS.txt` | Checksums |

## Getting started

**Windows:** open Etheria and choose the folder of the installed game. It is only read, never changed.

**Android:** copy the installed game folder (or a `.zip` of it) to the phone, open Etheria and choose it. The app
keeps its own copy and needs 1 GB free; after that you can delete the folder you copied.

The app and the game are in English, Portuguese and Spanish, under **Settings → Language**: menus, troops, spells,
items, quests and story. The campaign narration stays in English, as in your copy.

## What works

- **Campaign**: the game's story, with the map of Etheria, 42 places, battles with dialogue and objectives,
  ambushes, a retinue, mercenaries, items, blessings, shops and your standing with the 16 races. You watch your
  hero travel the map, on foot or by ship. The map shows which battles can be replayed. Three campaigns
  can be kept, at four difficulty levels. Text and narration come from your copy of the game.
- **Videos** from the original game: the logo, the opening and the eight episodes, with subtitles in three
  languages.
- **Tutorial** from the original game, from the first mine to victory, adapted to touch.
- **Skirmish** on the game's maps or on random ones, with up to 8 sides, teams, 17 races, six AI levels and 13
  victory conditions.
- **Network play** for up to 8 players, across phone and PC, with a room, chat and a way back for anyone who drops.
- **Map editor** on phone and PC: ground, troops, buildings, sides and events. Your maps work in skirmishes and
  online; anyone who joins the room without the map gets it from the host.
- **Quests, shops, lairs and chests** in battle, with the game's 225 items, sets and potions. What the hero
  carries is kept for the next battle.
- **Demon Hunters**, a race born in Etheria: 7 troops, 7 buildings, a tower, voices in three languages and
  Antonius Ravel, from the game Mistress of Blood, as their hero.
- **Remade heroes** in high resolution for all 17 races, in portraits and in battle, plus the portraits of the story
  characters. The originals are one tap away, in **Settings**.
- **Lore** for every people, in three languages, and the original game's timeline.
- **Economy and base**: the four resources, mines, conversion, building, castle levels, towers, walls and each
  race's research.
- **Army**: troops of every race, with stats read from your files, experience, spells, groups, formations,
  stances, guarding and continuous production.
- **A hero who carries over from one battle to the next**, with a race, one of the 28 classes, attributes, ten
  skills that open as they level up and one of the original game's 90 portraits.
- **All 130 spells** from the 13 schools, with a spellbook and effects of their own.
- **Cheats** in the game and outside it: money, items, spells, army points, friendship with the peoples and the
  hero. They can be turned off in **Settings**.
- **Saved games**, quick saves and autosaves. You can open any of them from inside a battle. Saves, campaigns and
  heroes can be deleted and started over.
- **Mods**: races, troops, buildings, maps and pictures in text files and PNG. See [docs/MODS.md](docs/MODS.md)
  (in Portuguese).

## What is missing

- Behaviour identical to the original: combat formulas, spells and the AI were written for this engine. The
  differences are in [docs/REGRAS.md](docs/REGRAS.md).

## Playing online

1. One player opens the room under **Online → Open room** and picks the map and the rules.
2. The others join on the same screen: the room shows up by itself on the local network, or they type the address the
   host sees.
3. Everyone picks a race and taps **I'm ready**. The host starts the match.

Everyone needs the same version of Etheria, their own copy of the game and the same mods turned on. Over the internet,
the host forwards **TCP port 47330** on the router, or everyone uses the same VPN. On Windows, accept the firewall prompt
the first time. How it works inside: [docs/REDE.md](docs/REDE.md) (in Portuguese).

## Picture

The world is drawn at 1:1 and upscaled on the graphics card to your screen's resolution, in any aspect ratio
(16:9, 21:9, phone screens).

- **Resolution**: automatic, or 360p, 480p, 540p, 720p, 900p, Full HD, 1440p, 4K and 8K. As in the original, it sets
  how many lines of the map fit in the view: higher means more battlefield and smaller troops. The interface does
  not shrink.
- **AMD FSR 1.0** (EASU and RCAS), bicubic, sharp pixels or smooth.
- **Smooth outlines** before upscaling, to round off jagged sprites.
- Light glow, living water, colour, contrast, gamma, warmth, vignette, debanding and a CRT screen.
- **New effects**: fire, lightning, explosions and spells at screen resolution. The originals are one tap away.
- Ready-made styles, so you don't have to touch every setting.

## Controls

| Action | Mouse and keyboard | Touch |
| --- | --- | --- |
| Select | click, or drag a box | tap; hold and drag for a box |
| Give an order | right button | tap the destination |
| Let go of the selection | X on the selection panel | X on the panel, or the back button |
| Move the camera | arrows, screen edge or middle button | drag with one finger |
| Jump to another region | click or drag on the minimap | tap or drag on the minimap |
| Send troops through the minimap | right-click on it | Move or Attack, then tap it |
| Zoom | wheel | pinch |
| Hero's bag and potions | I, H and M | buttons above the minimap |
| Hero sheet and spellbook | F6 and F7 | the hero's Points button and the book in the spell menu |
| Keep training | right-click the troop in the grid | spiral button, then the troop |
| Hero, idle builder, army | F1, F2, F3 | on-screen buttons |
| Show the hero's command radius | R | ring button |
| Convert everything in the radius | Ctrl+C | Convert button |
| Turn a building | R, before placing it | Turn button |
| Groups | Ctrl+0–9 stores, 0–9 recalls | — |
| Quick save and load | F5 and F9 | menu |
| Pause, speed | P, `+` and `-` | on-screen buttons |
| Online chat | Enter; Ctrl+Enter to allies, Shift+Enter to enemies | speech bubble button |
| Cheats | F10; in the campaign, the wand | skulls button; in the campaign, the wand |

The full list is on the app's **Shortcuts** screen and in the in-game options.

## Building

Requirements on Windows: JDK 17, the Android SDK with NDK 28.2 and CMake 3.31.6, and
[MSYS2](https://www.msys2.org/) with `mingw-w64-ucrt-x86_64-gcc`. You don't need Android Studio, a device or an
emulator: Gradle does everything.

```powershell
# local.properties: sdk.dir=PATH_TO_ANDROID_SDK
# keystore.properties: storeFile, storePassword, keyAlias, keyPassword (only to sign the APK)
.\scripts\build.ps1       # tests, APK, installer and zip in dist\, then cleans up
.\scripts\release.ps1     # publishes dist\ as a GitHub release
```

| Folder | Contents |
| --- | --- |
| `engine/` | the engine: data, simulation, Vulkan, in-game interface and tests (C++20, SDL2) |
| `core/` | campaign, settings, import, mods, saved games and versions (Kotlin) |
| `ui/` | the app's screens, shared by both platforms (Compose) |
| `android/`, `desktop/` | the apps |
| `docs/` | [formats](docs/FORMATOS.md), [rules](docs/REGRAS.md), [network](docs/REDE.md) and [mods](docs/MODS.md), in Portuguese |
| `tools/data/` | readers for the formats, in Python |

The project layout was inspired by [openaok](https://github.com/Zaydme/openaok).

## License

Etheria's code is under the [MIT license](LICENSE). Third-party components are listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Warlords Battlecry is a trademark of its respective owners. This project is not affiliated with them and does not
distribute any game file.
