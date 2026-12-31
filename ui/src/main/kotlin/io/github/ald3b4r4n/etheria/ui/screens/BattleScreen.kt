package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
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
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.Casino
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.QuestionMark
import androidx.compose.material.icons.rounded.Search
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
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
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Battle
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.GameMap
import io.github.ald3b4r4n.etheria.core.Level
import io.github.ald3b4r4n.etheria.core.Race
import io.github.ald3b4r4n.etheria.core.RandomMap
import io.github.ald3b4r4n.etheria.core.Seat
import io.github.ald3b4r4n.etheria.core.Tutorial
import io.github.ald3b4r4n.etheria.core.gameName
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.Screen
import io.github.ald3b4r4n.etheria.ui.components.RaceImage
import io.github.ald3b4r4n.etheria.ui.components.ChoiceChips
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Framed
import io.github.ald3b4r4n.etheria.ui.components.FullDialog
import io.github.ald3b4r4n.etheria.ui.components.GoldButton
import io.github.ald3b4r4n.etheria.ui.components.MapImage
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.Picker
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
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
    val map = catalog.map(battle.map) // nulo quando o mapa é sorteado
    val players = map?.players ?: RandomMap.PLAYERS
    val hero by state.hero.collectAsState()
    val rules by state.campaign.rules.collectAsState()
    val names = rules?.data?.battleNames.orEmpty()
    var picking by remember { mutableStateOf(false) }
    fun change(f: (Battle) -> Battle) = state.updateBattle { f(battle) }
    val own by state.maps.collectAsState()
    fun choose(m: GameMap?) = change { it.on(m, catalog) }
    val setup: @Composable () -> Unit = {
        if (map == null) RandomMapCard(battle, change = ::change)
        if (map?.fixed == true) Muted(
            tr("Este mapa já traz a raça, o time e os recursos de cada lado, e cada um começa no lugar dele. Você é o primeiro.", "Este mapa ya trae la raza, el equipo y los recursos de cada bando, y cada uno empieza en su lugar. Tú eres el primero.", "This map comes with each side's race, team and resources, and everyone starts in their own place. You are the first.")
                + if (map.story) " " + tr("A vitória pode vir de um acontecimento.", "La victoria puede venir de un acontecimiento.", "Victory may come from an event.") else "",
        )
        Seats(catalog, battle, map, players, ::change)
        BattleOptions(battle, hero, change = ::change)
    }

    if (wide) {
        Row(Modifier.fillMaxSize().padding(start = 16.dp, top = 12.dp, end = 16.dp), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
            MapPicker(catalog, own, names, battle.map, Modifier.weight(0.42f).fillMaxHeight(), onMake = { state.go(Screen.MAPS) }, onPick = ::choose)
            Column(Modifier.weight(0.58f).fillMaxHeight()) {
                Column(Modifier.weight(1f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                    MapSummary(catalog, names, map, null)
                    setup()
                }
                StartButton(state, catalog)
            }
        }
    } else {
        Column(Modifier.fillMaxSize().padding(horizontal = 14.dp)) {
            Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(top = 14.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                MapSummary(catalog, names, map) { picking = true }
                setup()
            }
            StartButton(state, catalog)
        }
    }
    if (picking) {
        FullDialog({ picking = false }) {
            MapPicker(catalog, own, names, battle.map, Modifier.fillMaxSize().padding(14.dp), onMake = { state.go(Screen.MAPS) }) {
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
internal fun MapSummary(catalog: Catalog, names: Map<String, String>, map: GameMap?, onChange: (() -> Unit)?) {
    EtheriaCard(Modifier.fillMaxWidth().then(if (onChange != null) Modifier.clickable(onClick = onChange) else Modifier)) {
        Row(Modifier.padding(14.dp), verticalAlignment = Alignment.CenterVertically) {
            if (map != null) MapImage(catalog, map, 92.dp) else Dice(Modifier.size(92.dp))
            Spacer(Modifier.width(14.dp))
            Column(Modifier.weight(1f)) {
                Text(map?.title(names) ?: RandomMap.title(), style = MaterialTheme.typography.titleLarge, maxLines = 2, overflow = TextOverflow.Ellipsis)
                Muted(if (map != null) mapInfo(map) else tr("Montado na hora, até ${RandomMap.PLAYERS} jogadores", "Montado al momento, hasta ${RandomMap.PLAYERS} jugadores", "Built on the spot, up to ${RandomMap.PLAYERS} players"))
                if (onChange != null) {
                    Spacer(Modifier.height(8.dp))
                    OutlineButton(tr("Trocar mapa", "Cambiar mapa", "Change map"), onChange)
                }
            }
        }
    }
}

/** O lugar da imagem de um mapa que ainda não existe. */
@Composable
private fun Dice(modifier: Modifier, icon: ImageVector = Icons.Rounded.Casino) {
    Box(modifier.clip(CutCornerShape(5.dp)).background(MaterialTheme.colorScheme.surfaceVariant).border(1.dp, Brand.GoldDark, CutCornerShape(5.dp)), contentAlignment = Alignment.Center) {
        Icon(icon, null, Modifier.size(44.dp), tint = MaterialTheme.colorScheme.primary)
    }
}

internal fun mapInfo(m: GameMap) = (if (m.players == 1) tr("Para um jogador", "Para un jugador", "Single player") else tr("Até ${m.players} jogadores", "Hasta ${m.players} jugadores", "Up to ${m.players} players")) + " · ${m.width} × ${m.height}"

/** [own]: os mapas do jogador, que vêm antes dos do jogo; [selected] é o arquivo do escolhido. [onMake] leva a quem quer fazer um. */
@Composable
internal fun MapPicker(
    catalog: Catalog, own: List<GameMap>, names: Map<String, String>, selected: String, modifier: Modifier, random: Boolean = true, onMake: (() -> Unit)? = null, onPick: (GameMap?) -> Unit,
) {
    var players by rememberSaveable { mutableIntStateOf(0) }
    var query by rememberSaveable { mutableStateOf("") }
    val mine = own.filter { it.own != null }
    val counts = remember(catalog, own) { (mine + catalog.maps).map { it.players }.distinct().sorted() }
    val maps = remember(catalog, own, names, players, query) {
        (mine + if (players == MINE) emptyList() else catalog.maps)
            .filter { !it.file.equals(Tutorial.MAP, true) && (players <= 0 || it.players == players) && (it.title(names).contains(query.trim(), ignoreCase = true) || it.name.contains(query.trim(), ignoreCase = true)) }
    }
    Column(modifier) {
        OutlinedTextField(
            query, { query = it }, Modifier.fillMaxWidth(), singleLine = true, shape = CutCornerShape(6.dp),
            placeholder = { Text(tr("Procurar mapa", "Buscar mapa", "Search map")) }, leadingIcon = { Icon(Icons.Rounded.Search, null) },
        )
        ChoiceChips(null, listOf(0 to tr("Todos", "Todos", "All")) + (if (own.isEmpty()) emptyList() else listOf(MINE to tr("Meus", "Míos", "Mine"))) + counts.map { it to "$it" }, players) { players = it }
        LazyVerticalGrid(
            GridCells.Adaptive(104.dp), Modifier.weight(1f),
            horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            // O mapa sorteado vem primeiro, enquanto a lista não está filtrada.
            if (onMake != null && players <= 0 && query.isBlank()) item {
                Column(Modifier.clip(CutCornerShape(6.dp)).background(MaterialTheme.colorScheme.surfaceContainerHigh).border(1.dp, MaterialTheme.colorScheme.outlineVariant, CutCornerShape(6.dp)).clickable(onClick = onMake).padding(6.dp)) {
                    Dice(Modifier.fillMaxWidth().aspectRatio(1f), Icons.Rounded.Add)
                    Text(tr("Fazer um mapa", "Hacer un mapa", "Make a map"), Modifier.padding(top = 4.dp), style = MaterialTheme.typography.labelMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                    Muted(tr("no editor", "en el editor", "in the editor"))
                }
            }
            items(if (random && players == 0 && query.isBlank()) listOf(null) + maps else maps, key = { it?.file ?: RandomMap.MAP }) { m ->
                val on = (m?.file ?: RandomMap.MAP).equals(selected, true)
                Column(
                    Modifier.clip(CutCornerShape(6.dp)).background(if (on) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surfaceContainerHigh)
                        .border(if (on) 2.dp else 1.dp, if (on) Brand.Gold else MaterialTheme.colorScheme.outlineVariant, CutCornerShape(6.dp))
                        .clickable { onPick(m) }.padding(6.dp),
                ) {
                    val whole = Modifier.fillMaxWidth().aspectRatio(1f)
                    if (m != null) MapImage(catalog, m, 104.dp, whole) else Dice(whole)
                    Text(m?.title(names) ?: RandomMap.title(), Modifier.padding(top = 4.dp), style = MaterialTheme.typography.labelMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                    val most = m?.players ?: RandomMap.PLAYERS
                    Muted(if (most == 1) tr("1 jogador", "1 jugador", "1 player") else tr("$most jogadores", "$most jugadores", "$most players"))
                }
            }
        }
    }
}

/** Na lista de mapas, só os do jogador. */
private const val MINE = -1

@Composable
private fun Seats(catalog: Catalog, battle: Battle, map: GameMap?, players: Int, change: ((Battle) -> Battle) -> Unit) {
    var racing by remember { mutableIntStateOf(-1) }
    fun seat(i: Int, f: (Seat) -> Seat) = change { b -> b.copy(seats = b.seats.mapIndexed { k, s -> if (k == i) f(s) else s }) }
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 8.dp)) {
            battle.seats.forEachIndexed { i, s ->
                if (s.open && i < players) SeatRow(catalog, i, s, map?.seats?.getOrNull(i)?.ai?.takeIf { map.fixed }, canClose = i > 0 && battle.seats.count { it.open } > (map?.least ?: 2), onRace = { racing = i }) { f -> seat(i, f) }
            }
            val free = battle.seats.indices.firstOrNull { it < players && !battle.seats[it].open }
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
private fun SeatRow(catalog: Catalog, i: Int, s: Seat, mind: Int?, canClose: Boolean, onRace: () -> Unit, change: ((Seat) -> Seat) -> Unit) {
    val race = catalog.race(s.race)
    val pickers: @Composable () -> Unit = {
        if (i > 0) Picker(s.level.label, Level.entries.map { it to it.label }) { l -> change { it.copy(level = l) } }
        Picker(tr("Time ${s.team + 1}", "Eq. ${s.team + 1}", "Team ${s.team + 1}"), (0 until 8).map { it to tr("Time ${it + 1}", "Equipo ${it + 1}", "Team ${it + 1}") }) { t -> change { it.copy(team = t) } }
        val funds = startingResources()
        Picker(
            funds.firstOrNull { it.first == s.resources }?.let { tr("Recursos: ${it.second.lowercase()}", "Recursos: ${it.second.lowercase()}", "Resources: ${it.second.lowercase()}") } ?: tr("Recursos", "Recursos", "Resources"),
            listOf(-1 to tr("Os mesmos da batalha", "Los mismos de la batalla", "Same as the battle")) + funds,
        ) { v -> change { it.copy(resources = v) } }
    }
    BoxWithConstraints(Modifier.fillMaxWidth().padding(horizontal = 12.dp, vertical = 5.dp)) {
        val narrow = maxWidth < 620.dp
        Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Box(
                    Modifier.size(width = 22.dp, height = 48.dp).clip(CutCornerShape(5.dp)).background(TeamColors[s.color % TeamColors.size])
                        .border(1.dp, Color.Black.copy(alpha = 0.5f), CutCornerShape(5.dp)).clickable { change { it.copy(color = (it.color + 1) % TeamColors.size) } },
                )
                Row(Modifier.weight(1f).clip(CutCornerShape(5.dp)).clickable(onClick = onRace), verticalAlignment = Alignment.CenterVertically) {
                    RaceFace(catalog, race, 48)
                    Spacer(Modifier.width(10.dp))
                    Column {
                        Text(race?.title ?: tr("Raça sorteada", "Raza al azar", "Random race"), style = MaterialTheme.typography.titleSmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
                        Muted(
                            if (i == 0) tr("Você", "Tú", "You") else tr("Computador", "Ordenador", "Computer") + when (mind) {
                                Battle.STILL -> tr(", só se defende", ", solo se defiende", ", only defends")
                                Battle.MARCH -> tr(", só ataca", ", solo ataca", ", only attacks")
                                else -> ""
                            },
                        )
                    }
                }
                if (!narrow) pickers()
                if (canClose) IconButton({ change { it.copy(open = false) } }, Modifier.size(32.dp)) { Icon(Icons.Rounded.Close, tr("Tirar", "Quitar", "Remove")) }
            }
            if (narrow) Row(Modifier.padding(start = 30.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) { pickers() }
        }
    }
}

@Composable
internal fun RaceFace(catalog: Catalog, race: Race?, size: Int) {
    if (race != null) RaceImage(catalog, race.id, size.dp)
    else Box(Modifier.size(size.dp).clip(CutCornerShape(5.dp)).background(MaterialTheme.colorScheme.surfaceVariant).border(1.dp, Brand.GoldDark, CutCornerShape(5.dp)), contentAlignment = Alignment.Center) {
        Icon(Icons.Rounded.QuestionMark, null, tint = MaterialTheme.colorScheme.primary)
    }
}

@Composable
internal fun RacePicker(catalog: Catalog, selected: String, onPick: (String) -> Unit) {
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
                    r?.units?.joinToString(", ") { gameName(it) } ?: tr("Uma raça diferente a cada batalha", "Una raza distinta en cada batalla", "A different race every battle"),
                    style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 4, overflow = TextOverflow.Ellipsis,
                )
            }
        }
    }
}
