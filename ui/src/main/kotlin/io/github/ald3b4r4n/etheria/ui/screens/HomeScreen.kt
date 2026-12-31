package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.animation.animateContentSize
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.ArrowForward
import androidx.compose.material.icons.rounded.AutoStories
import androidx.compose.material.icons.rounded.CheckCircle
import androidx.compose.material.icons.rounded.EmojiEvents
import androidx.compose.material.icons.rounded.ErrorOutline
import androidx.compose.material.icons.rounded.Explore
import androidx.compose.material.icons.rounded.FolderOpen
import androidx.compose.material.icons.rounded.Groups
import androidx.compose.material.icons.rounded.HeartBroken
import androidx.compose.material.icons.rounded.History
import androidx.compose.material.icons.rounded.Inventory2
import androidx.compose.material.icons.rounded.Keyboard
import androidx.compose.material.icons.rounded.Map
import androidx.compose.material.icons.rounded.NewReleases
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.School
import androidx.compose.material.icons.rounded.Terrain
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Shadow
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import io.github.ald3b4r4n.etheria.core.Format
import io.github.ald3b4r4n.etheria.core.GameFolder
import io.github.ald3b4r4n.etheria.core.gameName
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.Screen
import io.github.ald3b4r4n.etheria.ui.Updater
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
import io.github.ald3b4r4n.etheria.ui.components.CardShape
import io.github.ald3b4r4n.etheria.ui.components.Emblem
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.GoldButton
import io.github.ald3b4r4n.etheria.ui.components.GoldProgressBar
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import io.github.ald3b4r4n.etheria.ui.components.rememberImage
import io.github.ald3b4r4n.etheria.ui.theme.Brand

@Composable
fun HomeScreen(state: AppState, wide: Boolean) {
    val data by state.platform.dataState.collectAsState()
    val update by state.updater.state.collectAsState()
    val result by state.result.collectAsState()
    val lobby by state.online.lobby.collectAsState()
    val room = lobby?.room?.collectAsState()?.value

    Page(1000.dp) {
        Banner(state, data, wide)
        (update as? Updater.State.Available)?.let { u ->
            EtheriaCard(Modifier.fillMaxWidth().clickable { state.go(Screen.ABOUT) }, highlight = true) {
                Column(Modifier.padding(16.dp)) {
                    CardHeader(Icons.Rounded.NewReleases, tr("Nova versão ${u.release.version}", "Nueva versión ${u.release.version}", "New version ${u.release.version}"),
                        tr("Toque para ver e instalar", "Toca para ver e instalar", "Tap to view and install")) { Icon(Icons.AutoMirrored.Rounded.ArrowForward, null) }
                }
            }
        }
        if (data !is DataState.Ready) DataCard(state, data)
        room?.let { r ->
            EtheriaCard(Modifier.fillMaxWidth().clickable { state.go(Screen.NETWORK) }, highlight = true) {
                Column(Modifier.padding(16.dp)) {
                    CardHeader(Icons.Rounded.Groups, r.title, if (r.playing) tr("Partida em rede em andamento", "Partida en red en curso", "Online match in progress") else tr("Você está nesta sala", "Estás en esta sala", "You are in this room")) { Icon(Icons.AutoMirrored.Rounded.ArrowForward, null) }
                }
            }
        }
        result?.let { r ->
            EtheriaCard(Modifier.fillMaxWidth()) {
                Column(Modifier.padding(16.dp)) {
                    val time = "%d:%02d".format(r.seconds / 60, r.seconds % 60)
                    CardHeader(
                        if (r.won) Icons.Rounded.EmojiEvents else Icons.Rounded.HeartBroken,
                        if (r.tutorial) if (r.won) tr("Tutorial concluído", "Tutorial completado", "Tutorial complete") else tr("Tutorial interrompido", "Tutorial interrumpido", "Tutorial cut short")
                        else if (r.won) tr("Vitória em ${gameName(r.map)}", "Victoria en ${gameName(r.map)}", "Victory at ${gameName(r.map)}") else tr("Derrota em ${gameName(r.map)}", "Derrota en ${gameName(r.map)}", "Defeat at ${gameName(r.map)}"),
                        tr("$time de batalha · ${r.kills} inimigos abatidos · ${r.lost} tropas perdidas", "$time de batalla · ${r.kills} enemigos abatidos · ${r.lost} tropas perdidas", "$time of battle · ${r.kills} enemies slain · ${r.lost} troops lost"),
                        if (r.won) Brand.Gold else Brand.Red,
                    )
                }
            }
        }
        if (data is DataState.Ready) EtheriaCard(Modifier.fillMaxWidth().clickable { state.startTutorial() }) {
            Column(Modifier.padding(16.dp)) {
                CardHeader(Icons.Rounded.School, tr("Tutorial", "Tutorial", "Tutorial"),
                    tr("Aprenda a jogar em doze minutos: minas, tropas, magias e a primeira vitória", "Aprende a jugar en doce minutos: minas, tropas, hechizos y la primera victoria", "Learn to play in twelve minutes: mines, troops, spells and your first victory")) { Icon(Icons.Rounded.PlayArrow, null) }
            }
        }
        if (data is DataState.Ready) EtheriaCard(Modifier.fillMaxWidth().clickable { state.go(Screen.MAPS) }) {
            Column(Modifier.padding(16.dp)) {
                CardHeader(Icons.Rounded.Terrain, tr("Editor de mapas", "Editor de mapas", "Map editor"),
                    tr("Faça os seus mapas e jogue neles, sozinho ou em rede", "Haz tus propios mapas y juega en ellos, solo o en red", "Make your own maps and play on them, alone or online")) { Icon(Icons.AutoMirrored.Rounded.ArrowForward, null) }
            }
        }
        EtheriaCard(Modifier.fillMaxWidth().clickable { state.go(Screen.LORE) }) {
            Column(Modifier.padding(16.dp)) {
                CardHeader(Icons.Rounded.AutoStories, tr("A história de Etheria", "La historia de Etheria", "The lore of Etheria"),
                    tr("Os dezessete povos e os vídeos do jogo original", "Los diecisiete pueblos y los videos del juego original", "The seventeen peoples and the original game's videos")) { Icon(Icons.AutoMirrored.Rounded.ArrowForward, null) }
            }
        }
        SectionTitle(tr("Comandos", "Controles", "Controls"))
        HintCard(firstHints(state.platform.isDesktop))
        OutlineButton(tr("Ver todos os atalhos", "Ver todos los atajos", "See every shortcut"), { state.go(Screen.KEYS) }, icon = Icons.Rounded.Keyboard)
        if (data is DataState.Ready) DataCard(state, data)
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun Banner(state: AppState, data: DataState, wide: Boolean) {
    val saves by state.saves.collectAsState()
    val journeys by state.campaign.slots.collectAsState()
    val journey = journeys.filterNotNull().maxByOrNull { it.stamp }
    val ready = data as? DataState.Ready
    // A pintura vem da cópia do jogador; antes de importá-la fica só o fundo da marca.
    val art = rememberImage(ready?.catalog?.art("newloadingscreen"))
    Box(Modifier.fillMaxWidth().heightIn(min = if (wide) 290.dp else 330.dp).clip(CardShape).background(Brand.hero).border(1.5.dp, Brand.gold, CardShape)) {
        if (art != null) Image(art, null, Modifier.matchParentSize(), contentScale = ContentScale.Crop, alignment = if (wide) Alignment.CenterEnd else Alignment.BottomCenter)
        Box(
            Modifier.matchParentSize().background(
                if (wide) Brush.horizontalGradient(0f to Brand.Night.copy(alpha = 0.94f), 0.5f to Brand.Night.copy(alpha = 0.6f), 1f to Brand.Night.copy(alpha = 0.1f))
                else Brush.verticalGradient(0f to Brand.Night.copy(alpha = 0.88f), 0.5f to Brand.Night.copy(alpha = 0.6f), 1f to Brand.Night.copy(alpha = 0.95f)),
            ),
        )
        Column(Modifier.fillMaxWidth().padding(if (wide) 28.dp else 20.dp), horizontalAlignment = if (wide) Alignment.Start else Alignment.CenterHorizontally) {
            val title: @Composable () -> Unit = {
                Text(
                    "ETHERIA", maxLines = 1, softWrap = false,
                    style = MaterialTheme.typography.displaySmall.copy(
                        brush = Brand.gold, letterSpacing = 5.sp, fontSize = if (wide) 48.sp else 40.sp,
                        shadow = Shadow(Color.Black.copy(alpha = 0.8f), Offset(0f, 3f), 8f),
                    ),
                )
            }
            if (wide) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Emblem(96.dp)
                    Spacer(Modifier.width(18.dp))
                    title()
                }
            } else {
                Emblem(108.dp)
                Spacer(Modifier.height(4.dp))
                title()
            }
            Spacer(Modifier.height(6.dp))
            Text(
                tr("Heróis, dezessete raças e guerra em tempo real, no celular e no PC", "Héroes, diecisiete razas y guerra en tiempo real, en el móvil y en el PC", "Heroes, seventeen races and real-time war, on your phone and PC"),
                style = MaterialTheme.typography.bodyLarge, color = Color.White.copy(alpha = 0.88f),
            )
            Spacer(Modifier.height(20.dp))
            FlowRow(horizontalArrangement = Arrangement.spacedBy(12.dp), verticalArrangement = Arrangement.spacedBy(10.dp), itemVerticalAlignment = Alignment.CenterVertically) {
                GoldButton(tr("Campanha", "Campaña", "Campaign"), { state.go(Screen.CAMPAIGN) }, if (wide) Modifier else Modifier.fillMaxWidth(), enabled = ready != null, icon = Icons.Rounded.Explore,
                    subtitle = journey?.let { tr("Seguir com ${it.hero.name}, dia ${it.day}", "Seguir con ${it.hero.name}, día ${it.day}", "Go on with ${it.hero.name}, day ${it.day}") }
                        ?: tr("A história do Quinto Cavaleiro", "La historia del Quinto Jinete", "The tale of the Fifth Horseman"))
                OutlineButton(tr("Batalha avulsa", "Batalla suelta", "Skirmish"), { state.go(Screen.BATTLE) }, if (wide) Modifier.height(56.dp) else Modifier.fillMaxWidth(), enabled = ready != null, icon = Icons.Rounded.Map, onDark = true)
                OutlineButton(tr("Jogar em rede", "Jugar en red", "Play online"), { state.go(Screen.NETWORK) }, if (wide) Modifier.height(56.dp) else Modifier.fillMaxWidth(), enabled = ready != null, icon = Icons.Rounded.Groups, onDark = true)
                saves.firstOrNull()?.let { s ->
                    OutlineButton(tr("Continuar: ${s.map} (${s.time})", "Continuar: ${s.map} (${s.time})", "Continue: ${s.map} (${s.time})"), { state.load(s) }, if (wide) Modifier.height(56.dp) else Modifier.fillMaxWidth(),
                        enabled = ready != null, icon = Icons.Rounded.History, onDark = true)
                }
            }
        }
    }
}

/** De onde vêm os arquivos do jogo: escolher, acompanhar a cópia, trocar ou apagar. */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun DataCard(state: AppState, data: DataState) {
    val platform = state.platform
    EtheriaCard(Modifier.fillMaxWidth().animateContentSize(), highlight = data is DataState.Working || data is DataState.Missing) {
        Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
            when (data) {
                DataState.Missing -> {
                    CardHeader(Icons.Rounded.Inventory2, tr("Traga a sua cópia do jogo", "Trae tu copia del juego", "Bring your copy of the game"),
                        tr("Warlords Battlecry III, versão 1.03 em inglês, instalado", "Warlords Battlecry III, versión 1.03 en inglés, instalado", "Warlords Battlecry III, version 1.03 in English, installed"))
                    Text(
                        if (platform.isDesktop) tr("Escolha a pasta onde o jogo está instalado, a que tem Assets, English e Scenario dentro. O Etheria só lê: nada é copiado nem alterado.", "Elige la carpeta donde está instalado el juego, la que tiene Assets, English y Scenario dentro. Etheria solo lee: no copia ni cambia nada.", "Pick the folder where the game is installed, the one with Assets, English and Scenario inside. Etheria only reads it: nothing is copied or changed.")
                        else tr("Copie a pasta do jogo instalado do PC para o celular (ou um .zip dela) e escolha aqui. O Etheria guarda uma cópia própria: depois você pode apagar a original do celular. Precisa de 1 GB livre.", "Copia la carpeta del juego instalado del PC al móvil (o un .zip de ella) y elígela aquí. Etheria guarda su propia copia: luego puedes borrar la original del móvil. Necesita 1 GB libre.", "Copy the installed game folder from your PC to the phone (or a .zip of it) and pick it here. Etheria keeps its own copy, so you can delete the original from the phone afterwards. It needs 1 GB free."),
                        style = MaterialTheme.typography.bodyMedium,
                    )
                    Muted(tr("Não servem o instalador (.exe), imagem de CD (.iso), .rar ou .7z. Para conferir a versão: Battlecry III.exe, Propriedades, Detalhes: 1.0.3.0.", "No sirven el instalador (.exe), una imagen de CD (.iso), .rar ni .7z. Para comprobar la versión: Battlecry III.exe, Propiedades, Detalles: 1.0.3.0.", "The installer (.exe), a CD image (.iso), .rar or .7z won't work. To check the version: Battlecry III.exe, Properties, Details: 1.0.3.0."))
                    Sources(state)
                }
                is DataState.Working -> {
                    CardHeader(Icons.Rounded.FolderOpen, data.title, data.detail)
                    GoldProgressBar(data.progress ?: 0f, indeterminate = data.progress == null)
                    TextButton({ platform.cancelImport() }) { Text(tr("Cancelar", "Cancelar", "Cancel")) }
                }
                is DataState.Failed -> {
                    CardHeader(Icons.Rounded.ErrorOutline, tr("Não deu certo", "No funcionó", "That didn't work"), data.message, Brand.Red)
                    Sources(state)
                }
                is DataState.Ready -> {
                    CardHeader(Icons.Rounded.CheckCircle, tr("Arquivos do jogo prontos", "Archivos del juego listos", "Game files ready"),
                        tr("${data.catalog.maps.size} mapas · ${data.catalog.races.size} raças · ${Format.bytes(data.sizeBytes)}", "${data.catalog.maps.size} mapas · ${data.catalog.races.size} razas · ${Format.bytes(data.sizeBytes)}", "${data.catalog.maps.size} maps · ${data.catalog.races.size} races · ${Format.bytes(data.sizeBytes)}"), Brand.Green)
                    Muted(data.location)
                    if (remember(data) { GameFolder.theme(data.game) == null }) {
                        Muted(tr("Sem música: a pasta Music não veio na cópia.", "Sin música: falta la carpeta Music en la copia.", "No music: the Music folder is missing from this copy."))
                    }
                }
            }
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun Sources(state: AppState) {
    FlowRow(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        state.platform.importSources.forEach { s -> OutlineButton(s.title, { state.platform.startImport(s.id) }, icon = Icons.Rounded.FolderOpen) }
    }
}
