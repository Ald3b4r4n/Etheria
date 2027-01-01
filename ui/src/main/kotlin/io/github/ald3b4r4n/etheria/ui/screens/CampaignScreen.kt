package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInVertically
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.ArrowBack
import androidx.compose.material.icons.automirrored.rounded.DirectionsWalk
import androidx.compose.material.icons.automirrored.rounded.MenuBook
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.AutoFixHigh
import androidx.compose.material.icons.rounded.DeleteOutline
import androidx.compose.material.icons.rounded.DirectionsBoat
import androidx.compose.material.icons.rounded.ExpandLess
import androidx.compose.material.icons.rounded.ExpandMore
import androidx.compose.material.icons.rounded.Flag
import androidx.compose.material.icons.rounded.Groups
import androidx.compose.material.icons.rounded.Handshake
import androidx.compose.material.icons.rounded.Lightbulb
import androidx.compose.material.icons.rounded.Map
import androidx.compose.material.icons.rounded.Paid
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Replay
import androidx.compose.material.icons.rounded.Shield
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.clipToBounds
import androidx.compose.ui.draw.rotate
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.HeroBook
import io.github.ald3b4r4n.etheria.core.Level
import io.github.ald3b4r4n.etheria.core.campaign.Campaign
import io.github.ald3b4r4n.etheria.core.campaign.CampaignState
import io.github.ald3b4r4n.etheria.core.campaign.Deed
import io.github.ald3b4r4n.etheria.core.campaign.DeedKind
import io.github.ald3b4r4n.etheria.core.campaign.Place
import io.github.ald3b4r4n.etheria.core.campaign.Relations
import io.github.ald3b4r4n.etheria.core.campaign.Replay
import io.github.ald3b4r4n.etheria.core.campaign.attitude
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.CampaignHost
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.Trip
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
import io.github.ald3b4r4n.etheria.ui.components.ChoiceChips
import io.github.ald3b4r4n.etheria.ui.components.ConfirmDialog
import io.github.ald3b4r4n.etheria.ui.components.CutShape
import io.github.ald3b4r4n.etheria.ui.components.DangerButton
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Framed
import io.github.ald3b4r4n.etheria.ui.components.FullDialog
import io.github.ald3b4r4n.etheria.ui.components.GoldButton
import io.github.ald3b4r4n.etheria.ui.components.GoldProgressBar
import io.github.ald3b4r4n.etheria.ui.components.IconBadge
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import io.github.ald3b4r4n.etheria.ui.theme.Brand

@Composable
fun CampaignScreen(state: AppState, wide: Boolean) {
    val data by state.platform.dataState.collectAsState()
    val host = state.campaign
    val rules by host.rules.collectAsState()
    val error by host.error.collectAsState()
    val slots by host.slots.collectAsState()
    val slot by host.slot.collectAsState()
    val catalog = (data as? DataState.Ready)?.catalog
    val c = rules
    if (catalog == null || c == null) {
        Page {
            SectionTitle(tr("Campanha", "Campaña", "Campaign"))
            if (catalog == null) DataCard(state, data)
            else error?.let { Muted(tr("Não foi possível ler a campanha desta cópia: $it", "No se pudo leer la campaña de esta copia: $it", "Could not read the campaign from this copy: $it")) }
        }
        return
    }
    val s = slots.getOrNull(slot - 1)
    if (s == null) SlotList(host, c, catalog, slots, wide) else Journey(state, host, c, catalog, s, wide)
    CampaignDialogs(host, c, catalog, s)
}

// ---- lista e criação

@Composable
private fun SlotList(host: CampaignHost, c: Campaign, catalog: Catalog, slots: List<CampaignState?>, wide: Boolean) {
    var creating by remember { mutableIntStateOf(0) }
    var deleting by remember { mutableIntStateOf(0) }
    Page {
        SectionTitle(tr("Campanha", "Campaña", "Campaign"))
        Text(
            tr("Viaje por Etheria, faça alianças, junte um séquito e descubra o que saiu do portal da Ilha Partida. Cada campanha tem o seu próprio herói.",
                "Viaja por Etheria, haz alianzas, reúne un séquito y descubre qué salió del portal de la Isla Partida. Cada campaña tiene su propio héroe.",
                "Travel across Etheria, forge alliances, gather a retinue and find out what came through the portal on the Sundered Isle. Each campaign has its own hero."),
            style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        slots.forEachIndexed { i, s ->
            EtheriaCard(Modifier.fillMaxWidth().clickable { if (s != null) host.open(i + 1) else creating = i + 1 }, highlight = s != null) {
                Row(Modifier.padding(14.dp), verticalAlignment = Alignment.CenterVertically) {
                    if (s == null) IconBadge(Icons.Rounded.Add, size = 72.dp) else HeroFace(catalog, raceLetter(s.race), s.hero.portrait, 72.dp)
                    Spacer(Modifier.width(14.dp))
                    Column(Modifier.weight(1f)) {
                        if (s == null) {
                            Text(tr("Nova campanha", "Nueva campaña", "New campaign"), style = MaterialTheme.typography.titleLarge)
                            Muted(tr("Crie um herói e escolha a raça e a classe dele", "Crea un héroe y elige su raza y su clase", "Create a hero and choose their race and class"))
                        } else {
                            Text(s.hero.name, style = MaterialTheme.typography.titleLarge, maxLines = 1, overflow = TextOverflow.Ellipsis)
                            Muted(tr("Nível ${s.hero.level}", "Nivel ${s.hero.level}", "Level ${s.hero.level}") + " · ${raceName(catalog, s.race)} · ${s.level.label}")
                            Muted("${episodeText(s)} · ${c.data.places[s.place]?.name.orEmpty()} · ${date(s.time)}")
                        }
                    }
                }
                if (s != null) Row(Modifier.fillMaxWidth().padding(start = 14.dp, end = 14.dp, bottom = 14.dp), horizontalArrangement = Arrangement.spacedBy(10.dp, Alignment.End)) {
                    DangerButton(tr("Excluir", "Eliminar", "Delete"), { deleting = i + 1 })
                    GoldButton(tr("Continuar", "Continuar", "Continue"), { host.open(i + 1) }, icon = Icons.Rounded.PlayArrow)
                }
            }
        }
    }
    if (creating > 0) NewCampaign(catalog, wide, { creating = 0 }) { name, race, cls, level, portrait ->
        host.begin(creating, name, race, cls, level, portrait)
        creating = 0
    }
    if (deleting > 0) slots[deleting - 1]?.let { s ->
        val slot = deleting
        DeleteCampaign(s, { deleting = 0 }) {
            host.delete(slot)
            creating = slot
        }
    }
}

/** Confirma antes de apagar; depois disso a posição fica livre para outra campanha. */
@Composable
private fun DeleteCampaign(s: CampaignState, onDismiss: () -> Unit, onDelete: () -> Unit) = ConfirmDialog(
    tr("Excluir esta campanha?", "¿Eliminar esta campaña?", "Delete this campaign?"),
    tr("${s.hero.name}, o séquito, os itens e as batalhas salvas somem para sempre. A posição fica livre para uma campanha nova.", "${s.hero.name}, el séquito, los objetos y las batallas guardadas desaparecen para siempre. La ranura queda libre para una campaña nueva.", "${s.hero.name}, the retinue, the items and the saved battles will be gone for good. The slot becomes free for a new campaign."),
    tr("Excluir", "Eliminar", "Delete"), onDismiss, onDelete,
)

@Composable
private fun NewCampaign(catalog: Catalog, wide: Boolean, onDismiss: () -> Unit, onCreate: (String, Int, String, Level, Int) -> Unit) {
    var name by remember { mutableStateOf("") }
    var race by remember { mutableIntStateOf(0) }
    var cls by remember { mutableStateOf(HeroBook.FIRST) }
    var level by remember { mutableStateOf(Level.NORMAL) }
    var portrait by remember { mutableIntStateOf(-1) }
    FullDialog(onDismiss) {
        Column(Modifier.padding(16.dp)) {
            Column(Modifier.weight(1f, fill = false).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Text(tr("Nova campanha", "Nueva campaña", "New campaign"), style = MaterialTheme.typography.headlineSmall)
                Row(horizontalArrangement = Arrangement.spacedBy(14.dp), verticalAlignment = Alignment.CenterVertically) {
                    HeroFace(catalog, raceLetter(race), portrait, 112.dp)
                    Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedTextField(
                            name, { v -> name = v.filter { it >= ' ' && it != '=' }.take(24) }, Modifier.fillMaxWidth(), singleLine = true, shape = CutCornerShape(6.dp),
                            label = { Text(tr("Nome do herói", "Nombre del héroe", "Hero's name")) },
                        )
                        PortraitButton(catalog, raceLetter(race), portrait) { portrait = it }
                    }
                }
                ChoiceChips(tr("Dificuldade", "Dificultad", "Difficulty"), Level.campaign.map { it to it.label }, level) { level = it }
                Text(tr("Raça: ${raceName(catalog, race)}", "Raza: ${raceName(catalog, race)}", "Race: ${raceName(catalog, race)}"), Modifier.padding(horizontal = 18.dp), style = MaterialTheme.typography.titleSmall)
                RaceGrid(catalog, raceLetter(race), wide) { id -> race = Relations.LETTERS.indexOf(id) }
                Muted(tr("A raça decide as suas tropas e como os outros povos recebem o herói no começo.", "La raza decide tus tropas y cómo reciben al héroe los demás pueblos al comienzo.", "Your race decides your troops and how other peoples see the hero at the start."))
                ClassPicker(catalog, raceLetter(race), cls) { cls = it }
            }
            Row(Modifier.fillMaxWidth().padding(top = 12.dp), horizontalArrangement = Arrangement.spacedBy(10.dp), verticalAlignment = Alignment.CenterVertically) {
                OutlineButton(tr("Cancelar", "Cancelar", "Cancel"), onDismiss)
                GoldButton(tr("Partir", "Partir", "Set out"), { onCreate(name.ifBlank { tr("Herói", "Héroe", "Hero") }, race, cls, level, portrait) }, Modifier.weight(1f), icon = Icons.Rounded.PlayArrow)
            }
        }
    }
}

// ---- a campanha aberta

private enum class Tab(private val pt: String, private val es: String, private val en: String, val icon: ImageVector) {
    MAP("Mapa", "Mapa", "Map", Icons.Rounded.Map),
    HERO("Herói", "Héroe", "Hero", Icons.Rounded.Shield),
    ARMY("Séquito", "Séquito", "Retinue", Icons.Rounded.Groups),
    JOURNAL("Diário", "Diario", "Journal", Icons.AutoMirrored.Rounded.MenuBook),
    PEOPLES("Povos", "Pueblos", "Peoples", Icons.Rounded.Handshake),

    /** Fora da linha de abas: abre pelo botão ao lado das coroas. */
    CHEATS("Trapaças", "Trucos", "Cheats", Icons.Rounded.AutoFixHigh);

    val label get() = tr(pt, es, en)
}

@Composable
private fun Journey(state: AppState, host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState, wide: Boolean) {
    var tab by remember { mutableStateOf(Tab.MAP) }
    var deleting by remember { mutableStateOf(false) }
    val slot by host.slot.collectAsState()
    val trip by host.trip.collectAsState()
    val config by state.config.collectAsState()
    val cheats = config["ui.cheats"] != "0"
    if (!cheats && tab == Tab.CHEATS) tab = Tab.MAP
    Column(Modifier.fillMaxSize()) {
        Row(Modifier.fillMaxWidth().padding(start = 4.dp, end = 12.dp, top = 4.dp), verticalAlignment = Alignment.CenterVertically) {
            IconButton({ host.close() }) { Icon(Icons.AutoMirrored.Rounded.ArrowBack, tr("Campanhas", "Campañas", "Campaigns")) }
            Column(Modifier.weight(1f)) {
                Text(s.hero.name, style = MaterialTheme.typography.titleMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                Muted("${date(s.time + daysGone(trip))} · ${episodeText(s)}")
            }
            Icon(Icons.Rounded.Paid, null, Modifier.size(20.dp), tint = Brand.Gold)
            Spacer(Modifier.width(6.dp))
            Text("${s.crowns}", style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.primary)
            Spacer(Modifier.width(6.dp))
            if (cheats) {
                val on = tab == Tab.CHEATS
                IconButton({ tab = if (on) Tab.MAP else Tab.CHEATS }, if (on) Modifier.border(1.dp, Brand.gold, CutShape) else Modifier) { Icon(Tab.CHEATS.icon, Tab.CHEATS.label, tint = MaterialTheme.colorScheme.primary) }
            }
            IconButton({ deleting = true }) { Icon(Icons.Rounded.DeleteOutline, tr("Excluir campanha", "Eliminar campaña", "Delete campaign"), tint = MaterialTheme.colorScheme.error) }
        }
        // Uma campanha de antes da 0.15: o herói ganha a classe aqui. No meio de uma batalha, espera ela acabar.
        if (s.hero.cls.isEmpty() && s.pending == null) CallingDialog(catalog, s.hero, raceLetter(s.race), freeRace = false, wide, { host.close() }) { race, cls -> host.update { _, now -> now.copy(hero = now.hero.recast(race, cls)) } }
        if (deleting) DeleteCampaign(s, { deleting = false }) { host.delete(slot) }
        Row(Modifier.fillMaxWidth().padding(horizontal = 8.dp, vertical = 4.dp), horizontalArrangement = Arrangement.spacedBy(4.dp)) {
            Tab.entries.filter { it != Tab.CHEATS }.forEach { t ->
                val on = t == tab
                val tint = if (on) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurfaceVariant
                val dot = t == Tab.HERO && (s.hero.points > 0 || s.hero.skillPoints > 0) || t == Tab.ARMY && s.veterans.isNotEmpty()
                Row(
                    Modifier.weight(1f).clip(CutShape).then(if (on) Modifier.border(1.dp, Brand.gold, CutShape) else Modifier).clickable { tab = t }.padding(vertical = 8.dp),
                    horizontalArrangement = Arrangement.Center, verticalAlignment = Alignment.CenterVertically,
                ) {
                    if (wide) {
                        Icon(t.icon, null, Modifier.size(18.dp), tint = tint)
                        Spacer(Modifier.width(6.dp))
                    }
                    Text(t.label, style = MaterialTheme.typography.labelMedium, color = tint, maxLines = 1)
                    if (dot) Text(" •", style = MaterialTheme.typography.labelMedium, color = Brand.Ember)
                }
            }
        }
        when (tab) {
            Tab.MAP -> MapTab(host, c, catalog, s, wide)
            Tab.HERO -> HeroTab(host, c, catalog, s, wide)
            Tab.ARMY -> ArmyTab(host, c, catalog, s)
            Tab.JOURNAL -> JournalTab(c, s)
            Tab.PEOPLES -> PeoplesTab(catalog, s)
            Tab.CHEATS -> CheatsTab(host, c, catalog, s, wide)
        }
    }
}

@Composable
private fun MapTab(host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState, wide: Boolean) {
    var chosen by remember(s.place) { mutableStateOf(s.place) }
    val place = c.data.places[chosen] ?: c.data.places.getValue(s.place)
    val trip by host.trip.collectAsState()
    // Na estrada o mapa ocupa tudo, como no original: o painel sai de lado (ou para baixo) e volta na chegada.
    val away by animateFloatAsState(if (trip != null) 1f else 0f, tween(320))
    val pick: (String) -> Unit = { if (trip == null) chosen = it else host.hurry() }
    val density = LocalDensity.current
    val scroll = rememberScrollState()
    LaunchedEffect(chosen) { scroll.scrollTo(0) }
    var card by remember { mutableStateOf(0.dp) } // a altura do cartão da viagem, que fica embaixo do mapa
    BoxWithConstraints(Modifier.fillMaxSize().padding(horizontal = 10.dp, vertical = if (wide) 10.dp else 0.dp).clipToBounds()) {
        val gone = away > 0.999f
        if (wide) {
            val side = maxWidth * 0.4f
            WorldMap(catalog, c, s, place.code, trip, Modifier.height(maxHeight - card * away).width(maxWidth - side * (1 - away)), pick)
            if (!gone) Column(Modifier.align(Alignment.TopEnd).offset(x = side * away).width(side).fillMaxHeight().padding(start = 12.dp).verticalScroll(scroll), verticalArrangement = Arrangement.spacedBy(10.dp)) { PlacePanel(host, c, catalog, s, place, pick) }
        } else {
            val low = maxHeight * 0.54f
            WorldMap(catalog, c, s, place.code, trip, Modifier.fillMaxWidth().height(maxHeight - low * (1 - away) - card * away), pick)
            if (!gone) Column(Modifier.align(Alignment.BottomCenter).offset(y = low * away).fillMaxWidth().height(low).verticalScroll(scroll).padding(vertical = 10.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) { PlacePanel(host, c, catalog, s, place, pick) }
        }
        TripCard(c, trip, Modifier.align(Alignment.BottomCenter).onSizeChanged { if (it.height > 0) card = with(density) { it.height.toDp() } }.padding(vertical = 10.dp).widthIn(max = 460.dp))
    }
}

/** Quantos dias da viagem já passaram. */
@Composable
private fun daysGone(trip: Trip?): Int {
    val days by produceState(0, trip) {
        value = 0
        while (trip != null) withFrameNanos { value = (trip.at(System.nanoTime()) * trip.road.days).toInt() }
    }
    return if (trip == null) 0 else days
}

/** Para onde se vai e em que dia da viagem se está. */
@Composable
private fun TripCard(c: Campaign, trip: Trip?, modifier: Modifier) {
    var shown by remember { mutableStateOf(trip) }
    if (trip != null) shown = trip
    AnimatedVisibility(trip != null, modifier, enter = fadeIn() + slideInVertically { it }, exit = fadeOut()) {
        val t = shown ?: return@AnimatedVisibility
        val done by produceState(0f, t) { while (true) withFrameNanos { value = t.at(System.nanoTime()) } }
        val name = c.data.places[t.road.to]?.name.orEmpty()
        Column(
            Modifier.fillMaxWidth().clip(CutShape).background(Color(0xE6120D09)).border(1.dp, Brand.gold, CutShape).padding(horizontal = 16.dp, vertical = 12.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Icon(if (t.road.sea) Icons.Rounded.DirectionsBoat else Icons.AutoMirrored.Rounded.DirectionsWalk, null, tint = if (t.road.sea) Brand.Ether else Brand.Gold)
                Spacer(Modifier.width(10.dp))
                Text(tr("A caminho: $name", "De camino: $name", "On the way: $name"), Modifier.weight(1f), style = MaterialTheme.typography.titleMedium, color = Brand.GoldLight, maxLines = 1, overflow = TextOverflow.Ellipsis)
                Spacer(Modifier.width(10.dp))
                val day = (done * t.road.days).toInt().coerceIn(0, t.road.days)
                Text(tr("Dia $day de ${t.road.days}", "Día $day de ${t.road.days}", "Day $day of ${t.road.days}"), style = MaterialTheme.typography.labelLarge, color = Color(0xFFF0E6D4))
            }
            GoldProgressBar(done)
        }
    }
}

@Composable
private fun ColumnScope.PlacePanel(host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState, place: Place, pick: (String) -> Unit) {
    val here = place.code == s.place
    s.pending?.let { p ->
        Interrupted(host, c, c.data.deed(p.code))
        return
    }
    val mood = attitude(s.relation(place.owner))
    Row(verticalAlignment = Alignment.CenterVertically) {
        Framed(catalog.keepImage(raceLetter(place.owner)), 64.dp)
        Spacer(Modifier.width(12.dp))
        Column(Modifier.weight(1f)) {
            Text(place.name, style = MaterialTheme.typography.titleLarge)
            Row(verticalAlignment = Alignment.CenterVertically) {
                Muted(raceName(catalog, place.owner))
                Muted(" · ")
                Text(mood.label(), style = MaterialTheme.typography.bodySmall, color = mood.color())
            }
        }
    }
    val road = c.roads(s).firstOrNull { it.to == place.code }
    if (!here) {
        if (road != null) GoldButton(
            tr("Viajar", "Viajar", "Travel"), { host.travel(place.code) }, Modifier.fillMaxWidth(),
            icon = if (road.sea) Icons.Rounded.DirectionsBoat else Icons.AutoMirrored.Rounded.DirectionsWalk, subtitle = travelText(road.days, road.sea),
        ) else Muted(tr("Longe demais para ir direto: viaje de lugar em lugar.", "Demasiado lejos para ir directo: viaja de lugar en lugar.", "Too far to go directly: travel from place to place."))
    }
    place.description.forEach { Text(it, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant) }
    if (here) Around(host, c, s) else if (place.code in s.visited) Battles(c, s, place)
    Replays(host, c, s, pick)
    if (here) Hints(c, s)
}

/** As batalhas que ainda há num lugar por onde já se passou, para saber se vale a pena voltar. */
@Composable
private fun Battles(c: Campaign, s: CampaignState, place: Place) {
    val battles = remember(c, s, place) { c.deeds(s, place.code).filter { it.kind == DeedKind.BATTLE } }
    if (battles.isEmpty()) return Muted(tr("Nenhuma batalha aberta aqui.", "Ninguna batalla abierta aquí.", "No open battle here."))
    SectionTitle(tr("Batalhas aqui", "Batallas aquí", "Battles here"))
    battles.forEach { d ->
        Column(Modifier.padding(horizontal = 8.dp)) {
            Text(d.name, style = MaterialTheme.typography.titleSmall)
            ReplayTag(c.replay(place.code, d), gainsText(d))
        }
    }
}

/** Se a batalha volta ou é uma vez só, com a mesma marca do mapa. */
@Composable
internal fun ReplayTag(r: Replay, more: String = "") {
    Row(verticalAlignment = Alignment.CenterVertically) {
        ReplayMark(r)
        Spacer(Modifier.width(6.dp))
        Text(r.label(), style = MaterialTheme.typography.labelMedium, color = r.color())
        if (more.isNotEmpty()) Muted(" · $more")
    }
}

@Composable
internal fun ReplayMark(r: Replay) = Box(Modifier.size(16.dp), contentAlignment = Alignment.Center) {
    if (r == Replay.ONCE) Box(Modifier.size(8.dp).rotate(45f).background(Brand.gold)) else Icon(Icons.Rounded.Replay, null, tint = r.color())
}

/** Todas as batalhas que dá para repetir. Tocar mostra o lugar no mapa ou, se o herói já está lá, abre a batalha. */
@Composable
private fun Replays(host: CampaignHost, c: Campaign, s: CampaignState, pick: (String) -> Unit) {
    val all = remember(c, s) { c.replays(s).sortedBy { (p, _) -> if (p.code == s.place) "" else p.name } }
    var open by remember { mutableStateOf(false) }
    if (all.isEmpty()) return
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.clickable { open = !open }.padding(14.dp)) {
            CardHeader(
                Icons.Rounded.Replay, tr("Batalhas rejogáveis: ${all.size}", "Batallas repetibles: ${all.size}", "Replayable battles: ${all.size}"),
                tr("Para juntar coroas e experiência, nos lugares por onde você passou", "Para reunir coronas y experiencia, en los lugares por los que pasaste", "To gather crowns and experience, in the places you have been to"), Brand.Ether,
            ) { Icon(if (open) Icons.Rounded.ExpandLess else Icons.Rounded.ExpandMore, null, tint = MaterialTheme.colorScheme.primary) }
        }
        if (open) Column(Modifier.padding(start = 6.dp, end = 6.dp, bottom = 10.dp)) {
            all.forEach { (p, d) ->
                val here = p.code == s.place
                Row(Modifier.fillMaxWidth().clip(CutShape).clickable { if (here) { host.announce(d); DeedChoice.open(d) } else pick(p.code) }.padding(8.dp), verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        Text(d.name, style = MaterialTheme.typography.titleSmall)
                        Muted(p.name + " · " + gainsText(d))
                    }
                    if (here) Text(tr("aqui", "aquí", "here"), style = MaterialTheme.typography.labelMedium, color = Brand.Ether)
                }
            }
        }
    }
}

@Composable
private fun Around(host: CampaignHost, c: Campaign, s: CampaignState) {
    val deeds = c.deeds(s)
    if (deeds.isEmpty()) Muted(tr("Não há nada a fazer aqui por enquanto.", "No hay nada que hacer aquí por ahora.", "There is nothing to do here for now."))
    deeds.forEach { d -> DeedCard(d, if (d.kind == DeedKind.BATTLE) c.replay(s.place, d) else null) { host.announce(d); DeedChoice.open(d) } }
    val roads = c.roads(s)
    if (roads.isNotEmpty()) {
        SectionTitle(tr("Caminhos", "Caminos", "Roads"))
        roads.forEach { r ->
            val to = c.data.places.getValue(r.to)
            val feeling = attitude(s.relation(to.owner))
            Row(Modifier.fillMaxWidth().clip(CutShape).clickable { host.travel(r.to) }.padding(8.dp), verticalAlignment = Alignment.CenterVertically) {
                Icon(if (r.sea) Icons.Rounded.DirectionsBoat else Icons.AutoMirrored.Rounded.DirectionsWalk, null, tint = if (r.sea) Brand.Ether else Brand.Gold)
                Spacer(Modifier.width(12.dp))
                Column(Modifier.weight(1f)) {
                    Text(to.name, style = MaterialTheme.typography.titleSmall)
                    Row {
                        Muted(travelText(r.days, r.sea) + " · ")
                        Text(feeling.label(), style = MaterialTheme.typography.bodySmall, color = feeling.color())
                    }
                }
                if (r.to !in s.visited) Muted(tr("novo", "nuevo", "new"))
            }
        }
    }
}

private fun travelText(days: Int, sea: Boolean) = (if (sea) tr("Pelo mar", "Por mar", "By sea") else tr("Por terra", "Por tierra", "By land")) + " · " + days(days)

/** A ação que o jogador abriu. Fica fora da árvore para sobreviver a girar o celular. */
internal object DeedChoice {
    var deed by mutableStateOf<Deed?>(null)
        private set

    fun open(d: Deed?) {
        deed = d
    }
}

@Composable
private fun DeedCard(d: Deed, replay: Replay?, onClick: () -> Unit) {
    EtheriaCard(Modifier.fillMaxWidth().clickable(onClick = onClick), highlight = replay == Replay.ONCE) {
        Row(Modifier.padding(12.dp), verticalAlignment = Alignment.CenterVertically) {
            IconBadge(d.kind.icon(), d.kind.color())
            Spacer(Modifier.width(12.dp))
            Column(Modifier.weight(1f)) {
                Text(d.name, style = MaterialTheme.typography.titleMedium)
                if (d.help.isNotEmpty()) Muted(d.help)
                val gains = d.prizes.mapNotNull { it.short.ifEmpty { null } }
                if (gains.isNotEmpty()) Text(gains.joinToString(" · "), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.primary)
                if (replay != null) ReplayTag(replay)
            }
        }
    }
}

@Composable
private fun Interrupted(host: CampaignHost, c: Campaign, d: Deed?) {
    val save = remember { host.interrupted() }
    var confirm by remember { mutableStateOf(false) }
    EtheriaCard(Modifier.fillMaxWidth(), highlight = true) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            CardHeader(DeedKind.BATTLE.icon(), d?.name.orEmpty(), tr("Batalha interrompida", "Batalla interrumpida", "Battle interrupted"), Brand.Ember)
            if (save != null) GoldButton(tr("Continuar a batalha", "Continuar la batalla", "Continue the battle"), { host.resume(save) }, Modifier.fillMaxWidth(), icon = Icons.Rounded.PlayArrow, subtitle = save.time)
            else Text(tr("Ela foi fechada antes do primeiro salvamento. Desista para voltar ao mapa e tentar de novo.", "Se cerró antes del primer guardado. Ríndete para volver al mapa e intentarlo de nuevo.", "It was closed before the first save. Give up to go back to the map and try again."), style = MaterialTheme.typography.bodyMedium)
            OutlineButton(tr("Desistir da batalha", "Rendirse", "Give up the battle"), { confirm = true }, Modifier.fillMaxWidth(), icon = Icons.Rounded.Flag)
        }
    }
    if (confirm) ConfirmDialog(
        tr("Desistir da batalha?", "¿Rendirse?", "Give up the battle?"),
        tr("Conta como derrota. O séquito volta como estava, e os mercenários vão embora.", "Cuenta como derrota. El séquito vuelve como estaba y los mercenarios se van.", "It counts as a defeat. Your retinue returns as it was, and the mercenaries leave."),
        tr("Desistir", "Rendirse", "Give up"), { confirm = false },
    ) { host.giveUp() }
}

@Composable
private fun Hints(c: Campaign, s: CampaignState) {
    val hints = c.hint(s)
    var shown by remember(hints) { mutableIntStateOf(0) }
    if (hints.isEmpty()) return
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            CardHeader(Icons.Rounded.Lightbulb, tr("Dica", "Pista", "Hint"), if (shown == 0) tr("Para onde a história aponta", "Hacia dónde apunta la historia", "Where the story points") else null)
            hints.take(shown).forEach { Text(it, style = MaterialTheme.typography.bodyMedium) }
            if (shown < hints.size) OutlineButton(if (shown == 0) tr("Mostrar", "Mostrar", "Show") else tr("Mais direta (${hints.size - shown})", "Más directa (${hints.size - shown})", "More direct (${hints.size - shown})"), { shown++ })
        }
    }
}
