package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.QuestionMark
import androidx.compose.material.icons.rounded.Search
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Surface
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
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import io.github.ald3b4r4n.etheria.core.Battle
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.GameMap
import io.github.ald3b4r4n.etheria.core.Level
import io.github.ald3b4r4n.etheria.core.Race
import io.github.ald3b4r4n.etheria.core.Seat
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.components.CardShape
import io.github.ald3b4r4n.etheria.ui.components.ChoiceChips
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Framed
import io.github.ald3b4r4n.etheria.ui.components.GoldButton
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import io.github.ald3b4r4n.etheria.ui.components.SwitchRow
import io.github.ald3b4r4n.etheria.ui.theme.Brand

/** As mesmas cores do motor (kTeamRgb). */
val TeamColors = listOf(0xFFE02828, 0xFF2C5CFF, 0xFF22C43A, 0xFFB040E8, 0xFFFF8C1A, 0xFFF2D82E, 0xFFE8E8E8, 0xFF18C8C8).map { Color(it) }

@Composable
fun BattleScreen(state: AppState, wide: Boolean) {
    val data by state.platform.dataState.collectAsState()
    val ready = data as? DataState.Ready
    if (ready == null) {
        Page {
            SectionTitle(tr("Batalha", "Batalla", "Battle"))
            DataCard(state, data)
        }
        return
    }
    val catalog = ready.catalog
    val stored by state.battle.collectAsState()
    val battle = remember(stored, catalog) { state.battleFor(catalog) }
    val map = catalog.map(battle.map) ?: return
    var picking by remember { mutableStateOf(false) }
    fun change(f: (Battle) -> Battle) = state.updateBattle { f(battle) }
    fun choose(m: GameMap) = change { it.copy(map = m.file).fit(m.players) }

    if (wide) {
        Row(Modifier.fillMaxSize().padding(start = 16.dp, top = 12.dp, end = 16.dp), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
            MapPicker(catalog, map, Modifier.weight(0.42f).fillMaxHeight(), ::choose)
            Column(Modifier.weight(0.58f).fillMaxHeight()) {
                Column(Modifier.weight(1f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                    MapSummary(catalog, map, null)
                    Seats(catalog, battle, map, ::change)
                    Options(battle, ::change)
                    Spacer(Modifier.height(4.dp))
                }
                StartButton(state, catalog)
            }
        }
    } else {
        Column(Modifier.fillMaxSize().padding(horizontal = 14.dp)) {
            Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(top = 14.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                MapSummary(catalog, map) { picking = true }
                Seats(catalog, battle, map, ::change)
                Options(battle, ::change)
                Spacer(Modifier.height(4.dp))
            }
            StartButton(state, catalog)
        }
    }
    if (picking) {
        FullDialog({ picking = false }) {
            MapPicker(catalog, map, Modifier.fillMaxSize().padding(14.dp)) {
                choose(it)
                picking = false
            }
        }
    }
}

@Composable
private fun StartButton(state: AppState, catalog: Catalog) {
    GoldButton(tr("Começar a batalha", "Comenzar la batalla", "Start the battle"), { state.startBattle(catalog) }, Modifier.fillMaxWidth().padding(vertical = 10.dp), icon = Icons.Rounded.PlayArrow)
}

@Composable
private fun FullDialog(onDismiss: () -> Unit, content: @Composable () -> Unit) {
    Dialog(onDismiss, DialogProperties(usePlatformDefaultWidth = false)) {
        Surface(
            Modifier.padding(12.dp).widthIn(max = 860.dp).fillMaxWidth().heightIn(max = 760.dp),
            shape = CardShape, color = MaterialTheme.colorScheme.surfaceContainer, border = BorderStroke(1.dp, Brand.gold), content = content,
        )
    }
}

@Composable
private fun MapSummary(catalog: Catalog, map: GameMap, onChange: (() -> Unit)?) {
    EtheriaCard(Modifier.fillMaxWidth().then(if (onChange != null) Modifier.clickable(onClick = onChange) else Modifier)) {
        Row(Modifier.padding(14.dp), verticalAlignment = Alignment.CenterVertically) {
            Framed(catalog.mapImage(map), 92.dp, contentScale = ContentScale.FillBounds)
            Spacer(Modifier.width(14.dp))
            Column(Modifier.weight(1f)) {
                Text(map.name, style = MaterialTheme.typography.titleLarge, maxLines = 2, overflow = TextOverflow.Ellipsis)
                Muted(mapInfo(map))
                if (onChange != null) {
                    Spacer(Modifier.height(8.dp))
                    OutlineButton(tr("Trocar mapa", "Cambiar mapa", "Change map"), onChange)
                }
            }
        }
    }
}

private fun mapInfo(m: GameMap) = tr("Até ${m.players} jogadores · ${m.width} × ${m.height}", "Hasta ${m.players} jugadores · ${m.width} × ${m.height}", "Up to ${m.players} players · ${m.width} × ${m.height}")

@Composable
private fun MapPicker(catalog: Catalog, selected: GameMap, modifier: Modifier, onPick: (GameMap) -> Unit) {
    var players by rememberSaveable { mutableIntStateOf(0) }
    var query by rememberSaveable { mutableStateOf("") }
    val counts = remember(catalog) { catalog.maps.map { it.players }.distinct().sorted() }
    val maps = remember(catalog, players, query) {
        catalog.maps.filter { (players == 0 || it.players == players) && it.name.contains(query.trim(), ignoreCase = true) }
    }
    Column(modifier) {
        OutlinedTextField(
            query, { query = it }, Modifier.fillMaxWidth(), singleLine = true, shape = CutCornerShape(6.dp),
            placeholder = { Text(tr("Procurar mapa", "Buscar mapa", "Search map")) }, leadingIcon = { Icon(Icons.Rounded.Search, null) },
        )
        ChoiceChips(null, listOf(0 to tr("Todos", "Todos", "All")) + counts.map { it to "$it" }, players) { players = it }
        LazyVerticalGrid(
            GridCells.Adaptive(104.dp), Modifier.weight(1f),
            horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            items(maps, key = { it.file }) { m ->
                val on = m.file == selected.file
                Column(
                    Modifier.clip(CutCornerShape(6.dp)).background(if (on) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surfaceContainerHigh)
                        .border(if (on) 2.dp else 1.dp, if (on) Brand.Gold else MaterialTheme.colorScheme.outlineVariant, CutCornerShape(6.dp))
                        .clickable { onPick(m) }.padding(6.dp),
                ) {
                    Framed(catalog.mapImage(m), 104.dp, Modifier.fillMaxWidth().aspectRatio(1f), contentScale = ContentScale.FillBounds)
                    Text(m.name, Modifier.padding(top = 4.dp), style = MaterialTheme.typography.labelMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                    Muted(tr("${m.players} jogadores", "${m.players} jugadores", "${m.players} players"))
                }
            }
        }
    }
}

@Composable
private fun Seats(catalog: Catalog, battle: Battle, map: GameMap, change: ((Battle) -> Battle) -> Unit) {
    var racing by remember { mutableIntStateOf(-1) }
    fun seat(i: Int, f: (Seat) -> Seat) = change { b -> b.copy(seats = b.seats.mapIndexed { k, s -> if (k == i) f(s) else s }) }
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 8.dp)) {
            battle.seats.forEachIndexed { i, s ->
                if (s.open && i < map.players) SeatRow(catalog, i, s, canClose = i > 0 && battle.seats.count { it.open } > 2, onRace = { racing = i }) { f -> seat(i, f) }
            }
            val free = battle.seats.indices.firstOrNull { it < map.players && !battle.seats[it].open }
            if (free != null) {
                Row(Modifier.padding(horizontal = 14.dp, vertical = 6.dp)) {
                    OutlineButton(tr("Adicionar adversário", "Añadir adversario", "Add opponent"), {
                        val used = battle.seats.filter { it.open }.map { it.color }
                        seat(free) { it.copy(open = true, color = TeamColors.indices.firstOrNull { c -> c !in used } ?: free) }
                    }, icon = Icons.Rounded.Add)
                }
            }
        }
    }
    if (racing >= 0) {
        FullDialog({ racing = -1 }) {
            RacePicker(catalog, battle.seats[racing].race) { id ->
                seat(racing) { it.copy(race = id) }
                racing = -1
            }
        }
    }
}

@Composable
private fun SeatRow(catalog: Catalog, i: Int, s: Seat, canClose: Boolean, onRace: () -> Unit, change: ((Seat) -> Seat) -> Unit) {
    val race = catalog.race(s.race)
    Row(Modifier.fillMaxWidth().padding(horizontal = 12.dp, vertical = 5.dp), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Box(
            Modifier.size(width = 22.dp, height = 48.dp).clip(CutCornerShape(5.dp)).background(TeamColors[s.color % TeamColors.size])
                .border(1.dp, Color.Black.copy(alpha = 0.5f), CutCornerShape(5.dp)).clickable { change { it.copy(color = (it.color + 1) % TeamColors.size) } },
        )
        Row(Modifier.weight(1f).clip(CutCornerShape(5.dp)).clickable(onClick = onRace), verticalAlignment = Alignment.CenterVertically) {
            RaceFace(catalog, race, 48)
            Spacer(Modifier.width(10.dp))
            Column {
                Text(race?.title ?: tr("Raça sorteada", "Raza al azar", "Random race"), style = MaterialTheme.typography.titleSmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
                Muted(if (i == 0) tr("Você", "Tú", "You") else tr("Computador", "Ordenador", "Computer"))
            }
        }
        if (i > 0) Picker(s.level.label, Level.entries.map { it to it.label }) { l -> change { it.copy(level = l) } }
        Picker(tr("Time ${s.team + 1}", "Eq. ${s.team + 1}", "Team ${s.team + 1}"), (0 until 8).map { it to tr("Time ${it + 1}", "Equipo ${it + 1}", "Team ${it + 1}") }) { t -> change { it.copy(team = t) } }
        if (canClose) IconButton({ change { it.copy(open = false) } }, Modifier.size(32.dp)) { Icon(Icons.Rounded.Close, tr("Tirar", "Quitar", "Remove")) }
    }
}

@Composable
private fun RaceFace(catalog: Catalog, race: Race?, size: Int) {
    if (race != null) Framed(catalog.raceImage(race.id), size.dp)
    else Box(Modifier.size(size.dp).clip(CutCornerShape(5.dp)).background(MaterialTheme.colorScheme.surfaceVariant).border(1.dp, Brand.GoldDark, CutCornerShape(5.dp)), contentAlignment = Alignment.Center) {
        Icon(Icons.Rounded.QuestionMark, null, tint = MaterialTheme.colorScheme.primary)
    }
}

/** Botão pequeno que abre uma lista. */
@Composable
private fun <T> Picker(text: String, options: List<Pair<T, String>>, onPick: (T) -> Unit) {
    var open by remember { mutableStateOf(false) }
    Box {
        Text(
            text,
            Modifier.clip(CutCornerShape(5.dp)).background(MaterialTheme.colorScheme.surfaceContainerHighest).border(1.dp, MaterialTheme.colorScheme.outline, CutCornerShape(5.dp))
                .clickable { open = true }.padding(horizontal = 10.dp, vertical = 10.dp),
            style = MaterialTheme.typography.labelMedium, maxLines = 1,
        )
        DropdownMenu(open, { open = false }) {
            options.forEach { (v, label) ->
                DropdownMenuItem({ Text(label) }, {
                    open = false
                    onPick(v)
                })
            }
        }
    }
}

@Composable
private fun RacePicker(catalog: Catalog, selected: String, onPick: (String) -> Unit) {
    LazyVerticalGrid(
        GridCells.Adaptive(150.dp), Modifier.padding(14.dp),
        horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        items(listOf<Race?>(null) + catalog.races, key = { it?.id ?: "?" }) { r ->
            val on = (r?.id ?: "") == selected
            Column(
                Modifier.heightIn(min = 196.dp).clip(CutCornerShape(8.dp)).background(if (on) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surfaceContainerHigh)
                    .border(if (on) 2.dp else 1.dp, if (on) Brand.Gold else MaterialTheme.colorScheme.outlineVariant, CutCornerShape(8.dp))
                    .clickable { onPick(r?.id ?: "") }.padding(10.dp),
                horizontalAlignment = Alignment.CenterHorizontally,
            ) {
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    RaceFace(catalog, r, 62)
                    if (r != null) Framed(catalog.keepImage(r.id), 62.dp)
                }
                Text(r?.title ?: tr("Sorteada", "Al azar", "Random"), Modifier.padding(top = 6.dp), style = MaterialTheme.typography.titleSmall)
                Text(
                    r?.units?.joinToString(", ") { it.lowercase().replaceFirstChar(Char::uppercase) } ?: tr("Uma raça diferente a cada batalha", "Una raza distinta en cada batalla", "A different race every battle"),
                    style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 4, overflow = TextOverflow.Ellipsis,
                )
            }
        }
    }
}

@Composable
private fun Options(battle: Battle, change: ((Battle) -> Battle) -> Unit) {
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 8.dp)) {
            ChoiceChips(
                tr("Recursos no começo", "Recursos al inicio", "Starting resources"),
                listOf(250 to tr("Poucos", "Pocos", "Low"), 500 to tr("Normais", "Normales", "Normal"), 1000 to tr("Muitos", "Muchos", "High"), 3000 to tr("De sobra", "De sobra", "Plenty")),
                battle.resources,
            ) { v -> change { it.copy(resources = v) } }
            SwitchRow(tr("Heróis", "Héroes", "Heroes"), tr("Cada lado começa com o seu herói", "Cada bando empieza con su héroe", "Each side starts with its hero"), battle.heroes) { v -> change { it.copy(heroes = v) } }
            SwitchRow(tr("Mapa revelado", "Mapa revelado", "Explored map"), tr("O terreno já aparece; o inimigo continua escondido", "El terreno ya se ve; el enemigo sigue oculto", "The terrain is visible; the enemy stays hidden"), battle.explored) { v -> change { it.copy(explored = v) } }
        }
    }
}
