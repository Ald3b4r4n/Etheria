package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.Edit
import androidx.compose.material.icons.rounded.FileOpen
import androidx.compose.material.icons.rounded.FolderOpen
import androidx.compose.material.icons.rounded.MoreVert
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Terrain
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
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
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Battle
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.GameMap
import io.github.ald3b4r4n.etheria.core.MapFile
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
import io.github.ald3b4r4n.etheria.ui.components.CardShape
import io.github.ald3b4r4n.etheria.ui.components.ChoiceChips
import io.github.ald3b4r4n.etheria.ui.components.ConfirmDialog
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.FullDialog
import io.github.ald3b4r4n.etheria.ui.components.GoldButton
import io.github.ald3b4r4n.etheria.ui.components.MapImage
import io.github.ald3b4r4n.etheria.ui.components.Menu
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.PickRow
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import kotlin.random.Random

/** Os mapas do jogador: fazer, mexer, jogar, trazer e levar. O editor em si é do motor. */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun MapsScreen(state: AppState) {
    val data by state.platform.dataState.collectAsState()
    val catalog = (data as? DataState.Ready)?.catalog
    val maps by state.maps.collectAsState()
    var making by remember { mutableStateOf(false) }
    var renaming by remember { mutableStateOf<GameMap?>(null) }
    var deleting by remember { mutableStateOf<GameMap?>(null) }

    Page {
        SectionTitle(tr("Meus mapas", "Mis mapas", "My maps"))
        if (catalog == null) {
            DataCard(state, data)
            return@Page
        }
        EtheriaCard(Modifier.fillMaxWidth(), highlight = maps.isEmpty()) {
            Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
                CardHeader(Icons.Rounded.Terrain, tr("Editor de mapas", "Editor de mapas", "Map editor"),
                    tr("Pinte o terreno, espalhe minas e feras, ponha tropas e faça acontecimentos. Os mapas valem na batalha e em rede, onde quem não tem recebe o seu.",
                        "Pinta el terreno, reparte minas y fieras, coloca tropas y crea acontecimientos. Los mapas valen en la batalla y en red, donde quien no lo tiene recibe el tuyo.",
                        "Paint the ground, scatter mines and beasts, place troops and script events. Your maps work in battles and online, where anyone missing one gets it from you."))
                FlowRow(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalArrangement = Arrangement.spacedBy(8.dp), itemVerticalAlignment = Alignment.CenterVertically) {
                    GoldButton(tr("Novo mapa", "Nuevo mapa", "New map"), { making = true }, icon = Icons.Rounded.Add)
                    OutlineButton(tr("Trazer um .scn", "Traer un .scn", "Bring a .scn"), { state.importMap() }, icon = Icons.Rounded.FileOpen)
                    if (state.platform.canOpenFolders) OutlineButton(tr("Abrir a pasta", "Abrir la carpeta", "Open the folder"), { state.platform.openFolder(state.platform.workspace.maps.dir.apply { mkdirs() }) }, icon = Icons.Rounded.FolderOpen)
                }
            }
        }
        maps.forEach { m -> MapCard(state, catalog, m, onRename = { renaming = m }) { deleting = m } }
    }
    if (making && catalog != null) FullDialog({ making = false }) {
        NewMap(state, catalog, { making = false })
    }
    renaming?.let { m ->
        var title by remember(m.file) { mutableStateOf(m.name) }
        AlertDialog(
            { renaming = null }, shape = CardShape, title = { Text(tr("Nome do mapa", "Nombre del mapa", "Map name")) },
            text = { TitleField(title) { title = it } },
            confirmButton = { TextButton({ renaming = null; state.renameMap(m, title) }, enabled = MapFile.titled(title).isNotEmpty()) { Text(tr("Mudar", "Cambiar", "Rename")) } },
            dismissButton = { TextButton({ renaming = null }) { Text(tr("Cancelar", "Cancelar", "Cancel")) } },
        )
    }
    deleting?.let { m ->
        ConfirmDialog(tr("Apagar este mapa?", "¿Borrar este mapa?", "Delete this map?"),
            tr("${m.name} some para sempre. As partidas salvas nele continuam abrindo.", "${m.name} desaparece para siempre. Las partidas guardadas en él siguen abriéndose.", "${m.name} will be gone for good. Games saved on it still open."),
            tr("Apagar", "Borrar", "Delete"), { deleting = null }) { state.deleteMap(m) }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun MapCard(state: AppState, catalog: Catalog, m: GameMap, onRename: () -> Unit, onDelete: () -> Unit) {
    var menu by remember { mutableStateOf(false) }
    EtheriaCard(Modifier.fillMaxWidth()) {
        Box {
            Row(Modifier.padding(14.dp)) {
                MapImage(catalog, m, 92.dp)
                Spacer(Modifier.width(14.dp))
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(3.dp)) {
                    Text(m.name, Modifier.padding(end = 36.dp), style = MaterialTheme.typography.titleMedium, maxLines = 2, overflow = TextOverflow.Ellipsis)
                    Muted(mapInfo(m))
                    if (m.draft) Text(
                        if (m.own == null) tr("Só em rascunho: grave no editor para jogar", "Solo en borrador: guárdalo en el editor para jugar", "Draft only: save it in the editor to play") else tr("Há mudanças que não foram gravadas", "Hay cambios sin guardar", "There are unsaved changes"),
                        style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.primary,
                    )
                    FlowRow(Modifier.padding(top = 6.dp), horizontalArrangement = Arrangement.spacedBy(10.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlineButton(tr("Editar", "Editar", "Edit"), { state.editMap(m) }, icon = Icons.Rounded.Edit)
                        if (m.own != null) OutlineButton(tr("Jogar", "Jugar", "Play"), { state.playMap(m) }, icon = Icons.Rounded.PlayArrow)
                    }
                }
            }
            Box(Modifier.align(Alignment.TopEnd).padding(4.dp)) {
                IconButton({ menu = true }) { Icon(Icons.Rounded.MoreVert, tr("Mais", "Más", "More")) }
                Menu(menu, { menu = false }) {
                    @Composable
                    fun item(text: String, action: () -> Unit) = DropdownMenuItem({ Text(text) }, { menu = false; action() })
                    item(tr("Mudar o nome", "Cambiar el nombre", "Rename"), onRename)
                    item(tr("Fazer uma cópia", "Hacer una copia", "Make a copy")) { state.duplicateMap(m) }
                    if (m.own != null) item(tr("Levar para fora (.scn)", "Llevar fuera (.scn)", "Export (.scn)")) { state.exportMap(m) }
                    if (m.draft && m.own != null) item(tr("Esquecer o rascunho", "Olvidar el borrador", "Drop the draft")) { state.dropDraft(m) }
                    item(tr("Apagar", "Borrar", "Delete"), onDelete)
                }
            }
        }
    }
}

@Composable
private fun TitleField(title: String, onChange: (String) -> Unit) = OutlinedTextField(
    title, { onChange(it.take(MapFile.TITLE)) }, Modifier.fillMaxWidth(), singleLine = true, shape = CutCornerShape(6.dp), label = { Text(tr("Nome", "Nombre", "Name")) },
)

/** De onde nasce um mapa novo. */
private enum class Start { BLANK, RANDOM, COPY }

@Composable
private fun NewMap(state: AppState, catalog: Catalog, onClose: () -> Unit) {
    val rules by state.campaign.rules.collectAsState()
    val names = rules?.data?.battleNames.orEmpty()
    var title by rememberSaveable { mutableStateOf("") }
    var start by rememberSaveable { mutableStateOf(Start.BLANK) }
    var size by rememberSaveable { mutableIntStateOf(1) }
    var ground by rememberSaveable { mutableStateOf('G') }
    var players by rememberSaveable { mutableIntStateOf(2) }
    var dice by remember { mutableStateOf(Battle()) }
    var model by remember { mutableStateOf<GameMap?>(null) }
    var picking by remember { mutableStateOf(false) }
    if (picking) return MapPicker(catalog, emptyList(), names, model?.file.orEmpty(), Modifier.fillMaxSize().padding(14.dp), random = false) {
        model = it
        picking = false
    }
    Column(Modifier.padding(vertical = 18.dp)) {
        Column(Modifier.weight(1f, fill = false).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            Text(tr("Novo mapa", "Nuevo mapa", "New map"), Modifier.padding(horizontal = 18.dp), style = MaterialTheme.typography.titleLarge)
            Box(Modifier.padding(horizontal = 18.dp)) { TitleField(title) { title = it } }
            ChoiceChips(tr("Começar de", "Empezar con", "Start from"), listOf(Start.BLANK to tr("Um campo vazio", "Un campo vacío", "An empty field"), Start.RANDOM to tr("Um mapa sorteado", "Un mapa al azar", "A random map"), Start.COPY to tr("Um mapa do jogo", "Un mapa del juego", "One of the game's maps")), start) { start = it }
            when (start) {
                Start.BLANK -> {
                    ChoiceChips(tr("Tamanho", "Tamaño", "Size"), listOf(tr("Pequeno", "Pequeño", "Small"), tr("Médio", "Mediano", "Medium"), tr("Grande", "Grande", "Large"), tr("Enorme", "Enorme", "Huge")).mapIndexed { i, n -> i to "$n (${SIZES[i]})" }, size) { size = it }
                    ChoiceChips(tr("Terreno", "Terreno", "Ground"), grounds(), ground) { ground = it }
                }
                Start.RANDOM -> {
                    PickRow(tr("Lados", "Bandos", "Sides"), null, (2..6).map { it to "$it" }, players) { players = it }
                    Box(Modifier.padding(horizontal = 14.dp)) { RandomMapCard(dice, towers = false) { f -> dice = f(dice) } }
                }
                Start.COPY -> Row(Modifier.fillMaxWidth().clickable { picking = true }.padding(horizontal = 18.dp), verticalAlignment = Alignment.CenterVertically) {
                    model?.let { MapImage(catalog, it, 92.dp) }
                    if (model != null) Spacer(Modifier.width(14.dp))
                    Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        model?.let {
                            Text(it.title(names), style = MaterialTheme.typography.titleMedium)
                            Muted(mapInfo(it))
                        }
                        OutlineButton(if (model == null) tr("Escolher o mapa", "Elegir el mapa", "Choose the map") else tr("Trocar mapa", "Cambiar mapa", "Change map"), { picking = true })
                    }
                }
            }
        }
        Row(Modifier.fillMaxWidth().padding(start = 18.dp, end = 18.dp, top = 14.dp), horizontalArrangement = Arrangement.spacedBy(10.dp, Alignment.End), verticalAlignment = Alignment.CenterVertically) {
            TextButton(onClose) { Text(tr("Cancelar", "Cancelar", "Cancel")) }
            GoldButton(tr("Abrir o editor", "Abrir el editor", "Open the editor"), {
                onClose()
                val from = when (start) {
                    Start.BLANK -> ""
                    Start.RANDOM -> dice.random.file(players, Random.Default)
                    Start.COPY -> model!!.file
                }
                state.newMap(title.ifBlank { if (start == Start.COPY) model!!.title(names) else "" }, from, size, ground)
            }, enabled = start != Start.COPY || model != null, icon = Icons.Rounded.Edit)
        }
    }
}

private val SIZES = listOf(64, 128, 192, 256)

/** Os terrenos em que dá para começar, com a letra que o motor conhece. */
private fun grounds() = listOf(
    'G' to tr("Grama", "Hierba", "Grass"), 'H' to tr("Grama alta", "Hierba alta", "Tall grass"), 'D' to tr("Terra", "Tierra", "Dirt"), 'S' to tr("Areia", "Arena", "Sand"),
    'I' to tr("Neve", "Nieve", "Snow"), 'J' to tr("Selva", "Selva", "Jungle"), 'M' to tr("Pântano", "Pantano", "Swamp"), 'W' to tr("Água", "Agua", "Water"),
)
