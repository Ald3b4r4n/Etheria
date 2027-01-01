Etheria is a native, open-source reimplementation of the Warlords Battlecry III engine for Android
and Windows, written from scratch in C++20 and Vulkan. It is not an emulator, and game data is not
included: you need your own copy of the game.

<p align="center">
  <img src="art/emblem.png" width="160" alt="Etheria" />
</p>

<p align="center">
  <a href="README.md">Português</a> · <a href="README.en.md">English</a> · <b>Español</b>
</p>

<h1 align="center">Etheria</h1>

<p align="center">
  Warlords Battlecry III en el móvil y en Windows, con motor propio en Vulkan, AMD FSR 1.0,
  héroes rehechos, una raza nueva, pantalla panorámica, panel de trucos, mods y actualización automática.
</p>

<p align="center">
  <a href="https://github.com/Ald3b4r4n/Etheria/releases/latest"><img alt="Versión" src="https://img.shields.io/github/v/release/Ald3b4r4n/Etheria?include_prereleases&color=b3261e"></a>
  <a href="https://github.com/Ald3b4r4n/Etheria/releases"><img alt="Descargas" src="https://img.shields.io/github/downloads/Ald3b4r4n/Etheria/total?color=e0a030"></a>
  <a href="LICENSE"><img alt="MIT" src="https://img.shields.io/badge/licencia-MIT-4a90a4"></a>
</p>

> **El juego no está incluido.** Etheria es el motor: las imágenes, los sonidos, los mapas y la historia salen de
> tu copia de Warlords Battlecry III, a la venta en [GOG](https://www.gog.com/game/warlords_battlecry_3) y en
> [Steam](https://store.steampowered.com/app/433280/).

## Qué archivos del juego hacen falta

| | |
| --- | --- |
| **Versión** | Warlords Battlecry III **1.03**, en inglés y sin mods |
| **Formato en Windows** | la **carpeta del juego ya instalado** (unos 920 MB) |
| **Formato en Android** | la misma carpeta, copiada al móvil, o un **`.zip`** de ella |
| **Qué debe haber dentro** | las carpetas `Assets`, `English` y `Scenario`, con los archivos `.xcr` del juego |
| **Qué no sirve** | el instalador (`.exe`, `.msi`, `.bin`), una imagen de CD (`.iso`), `.rar`, `.7z` o solo `Battlecry III.exe` |

**Cómo comprobar la versión:** en la carpeta del juego, haz clic derecho en `Battlecry III.exe` → Propiedades →
Detalles. La versión del archivo debe ser **1.0.3.0**.

**¿Solo tienes el instalador?** Instala el juego en un PC con Windows y usa la carpeta que se crea. Copia la
carpeta entera, sin cambiar los nombres de dentro.

Etheria se probó con la edición 1.03 de GOG. La de Steam, las versiones 1.00 a 1.02 y los parches de la comunidad
(1.03.24, 1.03.25 y otros) aún no se han probado y pueden no funcionar.

## Descargas

En la página de [releases](https://github.com/Ald3b4r4n/Etheria/releases):

| Archivo | Plataforma |
| --- | --- |
| `Etheria-vX.Y.Z-android-arm64.apk` | Android 10 o superior, arm64, con Vulkan |
| `Etheria-vX.Y.Z-windows-setup.exe` | Windows 10/11 de 64 bits, instalador (se actualiza solo) |
| `Etheria-vX.Y.Z-Windows-x64.zip` | Windows, sin instalación, compatible con RecompLauncher |
| `SHA256SUMS.txt` | Sumas de verificación |

## Cómo empezar

**Windows:** abre Etheria y elige la carpeta del juego instalado. Solo se lee, nunca se modifica.

**Android:** copia la carpeta del juego instalado (o un `.zip` de ella) al móvil, abre Etheria y elígela. La
aplicación guarda su propia copia y necesita 1 GB libre; después puedes borrar la carpeta copiada.

La aplicación y la partida están en español, inglés y portugués, en **Ajustes → Idioma**: menús, tropas, hechizos,
objetos, misiones e historia. La narración de la campaña sigue en inglés, como en tu copia.

## Qué funciona

- **Campaña**: la historia del juego, con el mapa de Etheria, 42 lugares, batallas con diálogos y objetivos,
  emboscadas, séquito, mercenarios, objetos, bendiciones, tiendas y la relación con las 16 razas. El héroe viaja
  por el mapa a la vista, a pie o en barco. El mapa muestra qué batallas se pueden repetir. Se guardan tres
  campañas, en cuatro dificultades. Los textos y la narración salen de tu copia del juego.
- **Cazadores de Demonios**, la raza que nació en Etheria: 7 tropas, 7 construcciones, torre, voces en los tres
  idiomas y Antonius Ravel, del juego Mistress of Blood, como héroe.
- **Héroes rehechos** en alta resolución para las 17 razas, en el retrato y en la partida, y los retratos de los
  personajes de la historia. Los originales siguen a un toque, en **Ajustes**.
- **Historia** de cada pueblo, en los tres idiomas, y la línea del tiempo del juego original.
- **Videos** del juego original: el logotipo, la apertura y los ocho episodios, con subtítulos en los tres idiomas.
- **Tutorial** del juego original, de la primera mina a la victoria, adaptado al tacto.
- **Batalla suelta** en los mapas del juego o en mapas al azar, con hasta 8 bandos, equipos, 17 razas, seis niveles
  de la máquina y 13 condiciones de victoria.
- **Juego en red** para hasta 8 jugadores, entre móvil y PC, con sala, conversación y regreso para quien se caiga.
- **Editor de mapas** en el móvil y el PC: terreno, tropas, construcciones, bandos y acontecimientos. Los mapas
  sirven en la batalla suelta y en red; quien entra en la sala sin el mapa lo recibe del anfitrión.
- **Misiones, tiendas, guaridas y cofres** dentro de las batallas, con los 225 objetos del juego, conjuntos y
  pociones. Lo que lleva el héroe queda para la siguiente.
- **Economía y base**: los cuatro recursos, minas, conversión, construcción, niveles del castillo, torres, muros
  e investigaciones de cada raza.
- **Ejército**: tropas de todas las razas, con atributos leídos de tus archivos, experiencia, hechizos, grupos,
  formaciones, actitudes, guardia y producción continua.
- **Un héroe que continúa de una batalla a otra**, con raza, una de las 28 clases, atributos, diez habilidades que
  se abren con el nivel y uno de los 90 retratos del juego original.
- **Los 130 hechizos** de las 13 escuelas, con libro de hechizos y efectos propios.
- **Trucos** en la partida y fuera de ella: dinero, objetos, hechizos, puntos de ejército, amistad con los pueblos
  y el héroe. Se pueden apagar en **Ajustes**.
- **Partidas guardadas**, guardado rápido y automático. Dentro de una batalla puedes abrir cualquier otra.
  Partidas, campañas y héroes se pueden borrar y empezar de nuevo.
- **Mods**: razas, tropas, edificios, mapas e imágenes en archivos de texto y PNG. Consulta
  [docs/MODS.md](docs/MODS.md) (en portugués).

## Qué falta

- Un comportamiento idéntico al original: las fórmulas de combate, los hechizos y la máquina se escribieron para
  este motor. Las diferencias están en [docs/REGRAS.md](docs/REGRAS.md).

## Jugar en red

1. Un jugador abre la sala en **En red → Abrir sala** y elige el mapa y las reglas.
2. Los demás entran en la misma pantalla: la sala aparece sola en la red local, o escriben la dirección que ve el
   anfitrión.
3. Cada uno elige su raza y marca **Estoy listo**. El anfitrión empieza.

Todos necesitan la misma versión de Etheria, su propia copia del juego y los mismos mods activados. Por internet, el
anfitrión libera el puerto **TCP 47330** en el router, o todos usan la misma VPN. En Windows, acepta la petición del
cortafuegos en la primera sala. Cómo funciona por dentro: [docs/REDE.md](docs/REDE.md) (en portugués).

## Imagen

El mundo se dibuja en 1:1 y se amplía en la tarjeta gráfica hasta la resolución de la pantalla, en cualquier
formato (16:9, 21:9, pantallas de móvil).

- **Resolución** automática o elegida: 360p, 480p, 540p, 720p, 900p, Full HD, 1440p, 4K y 8K. Como en el original,
  indica cuántas líneas del mapa caben en la vista: más alta, más campo y tropas más pequeñas. La interfaz no encoge.
- **AMD FSR 1.0** (EASU y RCAS), bicúbica, píxeles nítidos o suave.
- **Contornos suaves** antes de ampliar, para redondear los bordes dentados.
- Brillo de las luces, agua viva, colores, contraste, gamma, temperatura, viñeta, corrección de degradados y
  pantalla de tubo (CRT).
- **Efectos nuevos**: fuego, rayos, explosiones y hechizos a la resolución de la pantalla. Los originales están a un
  toque.
- Estilos listos, para no tener que tocar cada ajuste.

## Controles

| Acción | Ratón y teclado | Táctil |
| --- | --- | --- |
| Seleccionar | clic, o arrastrar una caja | tocar; mantener y arrastrar hace la caja |
| Dar una orden | botón derecho | tocar el destino |
| Soltar la selección | X del panel de selección | X del panel, o el botón atrás |
| Mover la cámara | flechas, borde de la pantalla o botón central | arrastrar con un dedo |
| Ir a otra región | clic o arrastrar en el minimapa | tocar o arrastrar en el minimapa |
| Enviar tropas por el minimapa | botón derecho en él | Mover o Atacar, y tocarlo |
| Acercar | rueda | pellizcar |
| Bolsa del héroe y pociones | I, H y M | botones encima del minimapa |
| Ficha del héroe y libro de hechizos | F6 y F7 | botón Puntos del héroe y el libro en el menú de hechizos |
| Entrenar sin parar | botón derecho en la tropa de la cuadrícula | botón de la espiral y la tropa |
| Héroe, constructor libre, ejército | F1, F2, F3 | botones en pantalla |
| Ver el radio de mando del héroe | R | botón del anillo |
| Convertir todo lo que hay en el radio | Ctrl+C | botón Convertir |
| Girar la construcción | R, antes de construir | botón Girar |
| Grupos | Ctrl+0–9 guarda, 0–9 llama | — |
| Guardado y carga rápida | F5 y F9 | menú |
| Pausa, velocidad | P, `+` y `-` | botones en pantalla |
| Conversación en red | Enter; Ctrl+Enter a los aliados, Shift+Enter a los enemigos | botón del globo |
| Trucos | F10; en la campaña, la varita | botón de las calaveras; en la campaña, la varita |

La lista completa está en la pantalla **Atajos** de la aplicación y en las opciones de la partida.

## Compilar

Requisitos en Windows: JDK 17, Android SDK con NDK 28.2 y CMake 3.31.6, y [MSYS2](https://www.msys2.org/) con
`mingw-w64-ucrt-x86_64-gcc`. No hacen falta Android Studio, aparato ni emulador: todo sale de Gradle.

```powershell
# local.properties: sdk.dir=RUTA_DEL_ANDROID_SDK
# keystore.properties: storeFile, storePassword, keyAlias, keyPassword (solo para firmar el APK)
.\scripts\build.ps1       # pruebas, APK, instalador y zip en dist\, y limpia los residuos
.\scripts\release.ps1     # publica dist\ como release en GitHub
```

| Carpeta | Contenido |
| --- | --- |
| `engine/` | el motor: datos, simulación, Vulkan, interfaz de la partida y pruebas (C++20, SDL2) |
| `core/` | campaña, ajustes, importación, mods, partidas guardadas y versiones (Kotlin) |
| `ui/` | pantallas de la aplicación, comunes a las dos plataformas (Compose) |
| `android/`, `desktop/` | las aplicaciones |
| `docs/` | [formatos](docs/FORMATOS.md), [reglas](docs/REGRAS.md), [red](docs/REDE.md) y [mods](docs/MODS.md), en portugués |
| `tools/data/` | lectores de los formatos en Python |

La organización del proyecto se inspiró en [openaok](https://github.com/Zaydme/openaok).

## Licencia

El código de Etheria está bajo la [licencia MIT](LICENSE). Los componentes de terceros están en
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Warlords Battlecry es marca de sus respectivos dueños. Este proyecto no está afiliado a ellos y no distribuye
ningún archivo del juego.
