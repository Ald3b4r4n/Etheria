package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.animation.animateContentSize
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.ContentCopy
import androidx.compose.material.icons.rounded.DeleteOutline
import androidx.compose.material.icons.rounded.ExpandLess
import androidx.compose.material.icons.rounded.ExpandMore
import androidx.compose.material.icons.rounded.Extension
import androidx.compose.material.icons.rounded.FolderOpen
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.ImagePreset
import io.github.ald3b4r4n.etheria.core.Language
import io.github.ald3b4r4n.etheria.core.Mod
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
import io.github.ald3b4r4n.etheria.ui.components.ChoiceChips
import io.github.ald3b4r4n.etheria.ui.components.ConfirmDialog
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import io.github.ald3b4r4n.etheria.ui.components.SliderRow
import io.github.ald3b4r4n.etheria.ui.components.SwitchRow

/** As mesmas alturas da tela de opções do jogo (kLines, em game.h). */
private val kResolutions: List<Pair<Int, String>>
    get() = listOf(0 to tr("Automática", "Automática", "Automatic"), 360 to "360p", 480 to "480p", 540 to "540p", 720 to "720p", 900 to "900p", 1080 to "Full HD", 1440 to "1440p", 2160 to "4K", 4320 to "8K")

@Composable
fun SettingsScreen(state: AppState) {
    val config by state.config.collectAsState()
    val desktop = state.platform.isDesktop
    fun num(key: String, default: Float) = config[key]?.toFloatOrNull() ?: default
    fun on(key: String, default: Boolean) = config[key]?.let { it != "0" } ?: default
    val percent = { v: Float -> "${(v * 100).toInt()}%" }

    Page {
        SectionTitle(tr("Imagem", "Imagen", "Picture"))
        EtheriaCard(Modifier.fillMaxWidth().animateContentSize()) {
            var details by rememberSaveable { mutableStateOf(false) }
            Column(Modifier.padding(vertical = 8.dp)) {
                ChoiceChips(tr("Estilo", "Estilo", "Style"), ImagePreset.entries.map<ImagePreset, Pair<ImagePreset?, String>> { it to it.label }, ImagePreset.of(config)) { p -> if (p != null) state.setConfig(p.values) }
                Muted((ImagePreset.of(config))?.hint ?: tr("Ajustes seus, diferentes dos estilos prontos.", "Ajustes tuyos, distintos de los estilos listos.", "Your own settings, different from the ready-made styles."), Modifier.padding(horizontal = 18.dp))
                val lines = num("video.height", 0f).toInt()
                ChoiceChips(tr("Resolução", "Resolución", "Resolution"), kResolutions, lines) { state.setConfig(mapOf("video.height" to it, "video.zoom" to 0f)) }
                Muted(
                    if (lines == 0) tr("O tamanho do mapa é escolhido para a sua tela.", "El tamaño del mapa se elige para tu pantalla.", "The map size is picked for your screen.")
                    else tr(
                        "Como no jogo original: a vista mostra $lines linhas do mapa. Quanto maior o número, mais mapa aparece e menores ficam as tropas. Os botões não encolhem.",
                        "Como en el juego original: la vista muestra $lines líneas del mapa. Cuanto mayor el número, más mapa se ve y más pequeñas son las tropas. Los botones no encogen.",
                        "As in the original game: the view shows $lines lines of the map. The higher the number, the more map you see and the smaller the troops. Buttons do not shrink.",
                    ) + if (lines >= 2160) tr(" Pede uma boa placa de vídeo.", " Pide una buena tarjeta gráfica.", " Needs a good graphics card.") else "",
                    Modifier.padding(horizontal = 18.dp),
                )
                ChoiceChips(
                    tr("Ampliação", "Ampliación", "Upscaling"),
                    listOf("fsr" to "AMD FSR 1.0", "bicubic" to tr("Bicúbica", "Bicúbica", "Bicubic"), "sharp" to tr("Pixels nítidos", "Píxeles nítidos", "Sharp pixels"), "nearest" to tr("Original", "Original", "Original")),
                    config["video.upscale"] ?: "fsr",
                ) { state.setConfig("video.upscale", it) }
                SliderRow(tr("Nitidez", "Nitidez", "Sharpness"), num("video.sharpness", 0.6f), 0f..1f, percent) { state.setConfig("video.sharpness", it) }
                SwitchRow(tr("Contornos suaves", "Contornos suaves", "Smooth outlines"), tr("Arredonda as bordas serrilhadas antes de ampliar", "Redondea los bordes dentados antes de ampliar", "Rounds jagged edges before upscaling"), on("video.smooth", false)) { state.setConfig("video.smooth", it) }
                ChoiceChips(
                    tr("Heróis", "Héroes", "Heroes"),
                    listOf("remade" to tr("Recriados", "Recreados", "Remade"), "original" to tr("Originais", "Originales", "Original")), config["video.heroes"] ?: "remade",
                ) { state.setConfig("video.heroes", it) }
                Muted(tr("Vale para os retratos dos heróis, para os bonecos na batalha e para os baús.", "Vale para los retratos de los héroes, para los personajes en la batalla y para los cofres.", "Applies to the hero portraits, to the figures in battle and to the chests."), Modifier.padding(horizontal = 18.dp))
                ChoiceChips(
                    tr("Retratos da história", "Retratos de la historia", "Story portraits"),
                    listOf("remade" to tr("Recriados", "Recreados", "Remade"), "original" to tr("Originais", "Originales", "Original")), config["video.portraits"] ?: "remade",
                ) { state.setConfig("video.portraits", it) }
                Muted(tr("Os personagens das conversas da campanha.", "Los personajes de las conversaciones de la campaña.", "The characters of the campaign conversations."), Modifier.padding(horizontal = 18.dp))
                ChoiceChips(
                    tr("Efeitos", "Efectos", "Effects"),
                    listOf("new" to tr("Novos", "Nuevos", "New"), "original" to tr("Originais", "Originales", "Original")), config["video.effects"] ?: "new",
                ) { state.setConfig("video.effects", it) }
                Muted(tr("Fogo, raios, explosões e magias.", "Fuego, rayos, explosiones y hechizos.", "Fire, lightning, explosions and spells."), Modifier.padding(horizontal = 18.dp))
                SwitchRow(tr("Água viva", "Agua viva", "Living water"), null, on("video.water", true)) { state.setConfig("video.water", it) }
                ChoiceChips(
                    tr("Quadros por segundo", "Cuadros por segundo", "Frames per second"),
                    listOf(0 to tr("Os da tela", "Los de la pantalla", "Match the screen"), 30 to "30", 60 to "60", 120 to "120"), num("video.fps", 0f).toInt(),
                ) { state.setConfig("video.fps", it) }
                if (desktop) {
                    ChoiceChips(tr("Janela", "Ventana", "Window"), listOf("full" to tr("Tela cheia", "Pantalla completa", "Full screen"), "window" to tr("Em janela", "En ventana", "Windowed")), config["window.mode"] ?: "full") { state.setConfig("window.mode", it) }
                    if (config["window.mode"] == "window") Muted(tr("Em janela, a resolução também é o tamanho dela, até onde a tela deixar.", "En ventana, la resolución también es su tamaño, hasta donde la pantalla lo permita.", "In a window, the resolution is also its size, as far as the screen allows."), Modifier.padding(horizontal = 18.dp))
                    SwitchRow(tr("Sincronizar com a tela", "Sincronizar con la pantalla", "Vertical sync"), tr("Evita cortes na imagem", "Evita cortes en la imagen", "Prevents tearing"), on("video.vsync", true)) { state.setConfig("video.vsync", it) }
                }
                Row(Modifier.fillMaxWidth().clickable { details = !details }.padding(horizontal = 18.dp, vertical = 12.dp), verticalAlignment = Alignment.CenterVertically) {
                    Text(tr("Cor, luz e filtros", "Color, luz y filtros", "Colour, light and filters"), Modifier.weight(1f), style = MaterialTheme.typography.titleSmall, color = MaterialTheme.colorScheme.primary)
                    Icon(if (details) Icons.Rounded.ExpandLess else Icons.Rounded.ExpandMore, null, tint = MaterialTheme.colorScheme.primary)
                }
                if (details) {
                    SliderRow(tr("Brilho das luzes", "Brillo de las luces", "Light glow"), num("video.glow", 0.35f), 0f..1f, percent) { state.setConfig("video.glow", it) }
                    SliderRow(tr("Cores vivas", "Colores vivos", "Vibrance"), num("video.vibrance", 0.12f), 0f..1f, percent) { state.setConfig("video.vibrance", it) }
                    SliderRow(tr("Contraste", "Contraste", "Contrast"), num("video.contrast", 1.03f), 0.7f..1.4f, percent) { state.setConfig("video.contrast", it) }
                    SliderRow(tr("Gama", "Gamma", "Gamma"), num("video.gamma", 1f), 0.6f..1.6f, { "%.2f".format(it) }) { state.setConfig("video.gamma", it) }
                    SliderRow(tr("Claridade", "Claridad", "Brightness"), num("video.brightness", 0f), -0.2f..0.2f, percent) { state.setConfig("video.brightness", it) }
                    SliderRow(tr("Temperatura", "Temperatura", "Warmth"), num("video.warmth", 0f), -1f..1f, percent) { state.setConfig("video.warmth", it) }
                    SliderRow(tr("Vinheta", "Viñeta", "Vignette"), num("video.vignette", 0.12f), 0f..1f, percent) { state.setConfig("video.vignette", it) }
                    SliderRow(tr("Sem faixas nos degradês", "Sin bandas en los degradados", "Debanding"), num("video.deband", 1f), 0f..1f, percent) { state.setConfig("video.deband", it) }
                    SliderRow(tr("Tela de tubo (CRT)", "Pantalla de tubo (CRT)", "CRT screen"), num("video.crt", 0f), 0f..1f, percent) { state.setConfig("video.crt", it) }
                }
            }
        }

        SectionTitle(tr("Som", "Sonido", "Sound"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            Column(Modifier.padding(vertical = 8.dp)) {
                SliderRow(tr("Efeitos", "Efectos", "Effects"), num("audio.effects", 0.8f), 0f..1f, percent) { state.setConfig("audio.effects", it) }
                SliderRow(tr("Vozes", "Voces", "Voices"), num("audio.voices", 0.9f), 0f..1f, percent) { state.setConfig("audio.voices", it) }
                SliderRow(tr("Música", "Música", "Music"), num("audio.music", 0.45f), 0f..1f, percent) { state.setConfig("audio.music", it) }
            }
        }

        SectionTitle(tr("Durante o jogo", "Durante el juego", "In the game"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            Column(Modifier.padding(vertical = 8.dp)) {
                SliderRow(tr("Tamanho da interface", "Tamaño de la interfaz", "Interface size"), num("ui.scale", 1f), 0.6f..1.6f, percent) { state.setConfig("ui.scale", it) }
                SliderRow(tr("Velocidade da câmera", "Velocidad de la cámara", "Camera speed"), num("ui.scroll", 100f), 20f..300f, { "${it.toInt()}%" }) { state.setConfig("ui.scroll", it.toInt()) }
                if (desktop) {
                    SwitchRow(tr("Rolar pela borda da tela", "Desplazar por el borde", "Scroll at the screen edge"), null, on("ui.edge", true)) { state.setConfig("ui.edge", it) }
                    SwitchRow(tr("Modo de toque", "Modo táctil", "Touch mode"), tr("Botões grandes, para telas sensíveis ao toque", "Botones grandes, para pantallas táctiles", "Big buttons, for touch screens"), on("ui.touch", false)) { state.setConfig("ui.touch", it) }
                } else {
                    ChoiceChips(tr("Arrastar com um dedo", "Arrastrar con un dedo", "One-finger drag"), listOf("pan" to tr("Move a câmera", "Mueve la cámara", "Moves the camera"), "select" to tr("Seleciona tropas", "Selecciona tropas", "Selects troops")), config["touch.drag"] ?: "pan") { state.setConfig("touch.drag", it) }
                }
                SwitchRow(tr("Barras de vida sempre à vista", "Barras de vida siempre visibles", "Always show health bars"), null, on("ui.health", false)) { state.setConfig("ui.health", it) }
                SwitchRow(tr("Mostrar quadros por segundo", "Mostrar cuadros por segundo", "Show frames per second"), null, on("ui.fps", false)) { state.setConfig("ui.fps", it) }
                SwitchRow(
                    tr("Painel de trapaças", "Panel de trucos", "Cheats panel"),
                    tr(
                        "Na partida, o botão das caveiras: recursos, mapa revelado, tropas imortais, criar qualquer tropa… Fora dela, a varinha na campanha e na tela Herói: dinheiro, itens, magias, pontos, amizades.",
                        "En la partida, el botón de las calaveras: recursos, mapa revelado, tropas inmortales, crear cualquier tropa… Fuera de ella, la varita en la campaña y en la pantalla Héroe: dinero, objetos, hechizos, puntos, amistades.",
                        "In the game, the skulls button: resources, revealed map, immortal troops, create any troop… Outside it, the wand in the campaign and on the Hero screen: money, items, spells, points, friendships.",
                    ),
                    on("ui.cheats", true),
                ) { state.setConfig("ui.cheats", it) }
            }
        }

        SectionTitle("Mods")
        ModsCard(state)

        SectionTitle(tr("Aplicativo", "Aplicación", "App"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            val dark by state.dark.collectAsState()
            val language by state.language.collectAsState()
            val auto by state.autoUpdate.collectAsState()
            val opening by state.opening.collectAsState()
            Column(Modifier.padding(vertical = 8.dp)) {
                ChoiceChips(tr("Idioma", "Idioma", "Language"), Language.entries.map { it to it.label }, language) { state.setLanguage(it) }
                SwitchRow(tr("Tema escuro", "Tema oscuro", "Dark theme"), null, dark) { state.setDark(it) }
                SwitchRow(tr("Vídeos de abertura", "Videos de apertura", "Opening videos"), tr("O logotipo e a abertura do jogo original, sempre que o Etheria abre", "El logotipo y la apertura del juego original, cada vez que se abre Etheria", "The original game's logo and opening, every time Etheria starts"), opening) { state.setOpening(it) }
                if (state.platform.updatesEnabled) {
                    SwitchRow(tr("Procurar atualizações ao abrir", "Buscar actualizaciones al abrir", "Check for updates on start"), null, auto) { state.setAutoUpdate(it) }
                }
            }
        }
        FilesCard(state)
        Spacer(Modifier.height(8.dp))
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun ModsCard(state: AppState) {
    val platform = state.platform
    var version by remember { mutableIntStateOf(0) }
    val mods = remember(version) { platform.workspace.mods.list() }
    var removing by remember { mutableStateOf<Mod?>(null) }
    fun changed() {
        version++
        platform.rebuildCatalog()
    }
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            CardHeader(Icons.Rounded.Extension, tr("Raças, tropas, mapas e imagens suas", "Tus razas, tropas, mapas e imágenes", "Your races, troops, maps and pictures"),
                tr("Um mod é uma pasta ou um .zip que vale por cima dos arquivos do jogo.", "Un mod es una carpeta o un .zip que vale por encima de los archivos del juego.", "A mod is a folder or .zip that overrides the game files."))
            mods.forEach { m ->
                HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant)
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        Text(m.name, style = MaterialTheme.typography.titleSmall)
                        if (m.description.isNotEmpty()) Muted(m.description)
                    }
                    IconButton({ removing = m }) { Icon(Icons.Rounded.DeleteOutline, tr("Apagar", "Borrar", "Delete")) }
                    Switch(m.enabled, {
                        platform.workspace.mods.setEnabled(m, it)
                        changed()
                    })
                }
            }
            FlowRow(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlineButton(tr("Instalar mod (.zip)", "Instalar mod (.zip)", "Install mod (.zip)"), {
                    platform.installMod { error -> if (error == null) changed() else state.toast(error) }
                }, icon = Icons.Rounded.Add)
                if (platform.canOpenFolders) OutlineButton(tr("Abrir a pasta", "Abrir la carpeta", "Open the folder"), { platform.openFolder(platform.workspace.modsDir.apply { mkdirs() }) }, icon = Icons.Rounded.FolderOpen)
            }
        }
    }
    removing?.let { m ->
        ConfirmDialog(tr("Apagar este mod?", "¿Borrar este mod?", "Delete this mod?"), m.name, tr("Apagar", "Borrar", "Delete"), { removing = null }) {
            platform.workspace.mods.remove(m)
            changed()
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun FilesCard(state: AppState) {
    val data by state.platform.dataState.collectAsState()
    val platform = state.platform
    var confirm by remember { mutableStateOf(false) }
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            CardHeader(Icons.Rounded.AutoAwesome, tr("Arquivos", "Archivos", "Files"), (data as? DataState.Ready)?.location)
            FlowRow(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                platform.importSources.forEach { s -> OutlineButton(s.title, { platform.startImport(s.id) }, icon = Icons.Rounded.FolderOpen) }
                if (data is DataState.Ready) {
                    OutlineButton(if (platform.isDesktop) tr("Esquecer a pasta", "Olvidar la carpeta", "Forget the folder") else tr("Apagar os arquivos do jogo", "Borrar los archivos del juego", "Delete the game files"), { confirm = true }, icon = Icons.Rounded.DeleteOutline)
                }
                OutlineButton(tr("Copiar o registro", "Copiar el registro", "Copy the log"), {
                    val log = platform.workspace.log
                    if (log.isFile) {
                        platform.copyText(log.readText().takeLast(20000))
                        state.toast(tr("Registro da última partida copiado", "Registro de la última partida copiado", "Log of the last game copied"))
                    } else state.toast(tr("Ainda não há registro", "Aún no hay registro", "There is no log yet"))
                }, icon = Icons.Rounded.ContentCopy)
            }
        }
    }
    if (confirm) {
        ConfirmDialog(
            if (platform.isDesktop) tr("Esquecer a pasta do jogo?", "¿Olvidar la carpeta del juego?", "Forget the game folder?") else tr("Apagar os arquivos do jogo?", "¿Borrar los archivos del juego?", "Delete the game files?"),
            if (platform.isDesktop) tr("O jogo instalado não é tocado. Herói e partidas salvas continuam.", "El juego instalado no se toca. El héroe y las partidas guardadas permanecen.", "The installed game is left alone. Your hero and saved games stay.")
            else tr("Libera o espaço da cópia guardada no aplicativo. Herói e partidas salvas continuam.", "Libera el espacio de la copia guardada en la aplicación. El héroe y las partidas guardadas permanecen.", "Frees the space of the copy kept by the app. Your hero and saved games stay."),
            tr("Confirmar", "Confirmar", "Confirm"), { confirm = false },
        ) { platform.removeGameData() }
    }
}
