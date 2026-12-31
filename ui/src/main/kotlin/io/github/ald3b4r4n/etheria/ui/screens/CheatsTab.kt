package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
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
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.AutoFixHigh
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.Paid
import androidx.compose.material.icons.rounded.Remove
import androidx.compose.material.icons.rounded.Search
import androidx.compose.material.icons.rounded.Warning
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.MutableIntState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.Magic
import io.github.ald3b4r4n.etheria.core.campaign.Campaign
import io.github.ald3b4r4n.etheria.core.campaign.CampaignState
import io.github.ald3b4r4n.etheria.core.campaign.Item
import io.github.ald3b4r4n.etheria.core.campaign.ItemSlot
import io.github.ald3b4r4n.etheria.core.campaign.Relations
import io.github.ald3b4r4n.etheria.core.campaign.attitude
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.CampaignHost
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
import io.github.ald3b4r4n.etheria.ui.components.ChoiceChips
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.FullDialog
import io.github.ald3b4r4n.etheria.ui.components.GoldButton
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.RaceImage
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import io.github.ald3b4r4n.etheria.ui.components.SwitchRow
import io.github.ald3b4r4n.etheria.ui.theme.Brand

// As trapaças fora da partida. As de dentro da batalha ficam no motor, no painel das caveiras.

private enum class Cheat(private val pt: String, private val es: String, private val en: String) {
    PURSE("Geral", "General", "General"),
    HERO("Herói", "Héroe", "Hero"),
    ITEMS("Itens", "Objetos", "Items"),
    SPELLS("Magias", "Hechizos", "Spells"),
    PEOPLES("Povos", "Pueblos", "Peoples");

    val label get() = tr(pt, es, en)
}

@Composable
fun CheatsTab(host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState, wide: Boolean) {
    var at by rememberSaveable { mutableStateOf(Cheat.PURSE) }
    Column(Modifier.fillMaxSize()) {
        ChipLine(Cheat.entries.map { it to it.label }, at) { at = it }
        when (at) {
            Cheat.PURSE -> PurseCheats(host, s)
            Cheat.HERO -> HeroCheats(host, catalog, s, wide)
            Cheat.ITEMS -> ItemCheats(host, c, catalog, s)
            Cheat.SPELLS -> Page(760.dp) { SpellCheats(s.hero) { change -> host.update { _, now -> now.copy(hero = change(now.hero)) } } }
            Cheat.PEOPLES -> PeopleCheats(host, catalog, s)
        }
    }
}

/** Fichas numa linha só, que rola para o lado quando não cabe. */
@Composable
private fun <T> ChipLine(options: List<Pair<T, String>>, selected: T, onSelect: (T) -> Unit) =
    Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState())) { ChoiceChips(null, options, selected, onSelect = onSelect) }

// ---- dinheiro e exército

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun PurseCheats(host: CampaignHost, s: CampaignState) = Page(760.dp) {
    SectionTitle(tr("Coroas", "Coronas", "Crowns"))
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            CardHeader(Icons.Rounded.Paid, crowns(s.crowns), tr("Pagam itens, mercenários, treinos e entradas de batalha.", "Pagan objetos, mercenarios, entrenamientos y entradas de batalla.", "They pay for items, mercenaries, training and battle fees."), Brand.Gold)
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                for (n in listOf(100, 1_000, 10_000)) OutlineButton("+$n", { host.update { _, now -> now.copy(crowns = minOf(Campaign.CROWNS, now.crowns + n)) } }, enabled = s.crowns < Campaign.CROWNS)
                OutlineButton(tr("Zerar", "Poner a cero", "Set to zero"), { host.update { _, now -> now.copy(crowns = 0) } }, enabled = s.crowns > 0)
            }
        }
    }
    SectionTitle(tr("Pontos de exército", "Puntos de ejército", "Army points"))
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 10.dp)) {
            Dial(tr("A mais em cada batalha", "De más en cada batalla", "Extra in every battle"), s.army, 0..Campaign.ARMY, text = { if (it > 0) "+$it" else "0" }) { n -> host.update { _, now -> now.copy(army = n) } }
            Muted(
                tr(
                    "Compram tropas na tela que monta o exército, antes da batalha. O que sobrar vira tropas sorteadas da sua raça.",
                    "Compran tropas en la pantalla que forma el ejército, antes de la batalla. Lo que sobre se convierte en tropas al azar de tu raza.",
                    "They buy troops on the screen where you build your army, before the battle. Whatever is left becomes random troops of your race.",
                ),
                Modifier.padding(horizontal = 18.dp, vertical = 6.dp),
            )
        }
    }
}

// ---- herói

@Composable
private fun HeroCheats(host: CampaignHost, catalog: Catalog, s: CampaignState, wide: Boolean) = Page {
    if (s.pending != null) {
        // O resultado da batalha devolve o herói que entrou nela: mudar agora seria perdido.
        EtheriaCard(Modifier.fillMaxWidth()) {
            Box(Modifier.padding(16.dp)) {
                CardHeader(
                    Icons.Rounded.Warning, tr("Há uma batalha em curso", "Hay una batalla en curso", "A battle is under way"),
                    tr("Termine essa batalha ou desista dela, na aba Mapa, para mudar o herói.", "Termina esa batalla o abandónala, en la pestaña Mapa, para cambiar al héroe.", "Finish that battle or give it up, on the Map tab, to change the hero."), Brand.Ember,
                )
            }
        }
        return@Page
    }
    fun edit(change: (Hero) -> Hero) = host.update { _, now -> now.copy(hero = change(now.hero)) }
    var name by remember { mutableStateOf(s.hero.name) }
    Row(verticalAlignment = Alignment.CenterVertically) {
        HeroFace(catalog, raceLetter(s.race), s.hero.portrait, 72.dp)
        Spacer(Modifier.width(14.dp))
        OutlinedTextField(
            name, { v ->
                name = heroName(v)
                if (name.isNotBlank()) edit { it.copy(name = name) }
            }, Modifier.weight(1f), singleLine = true, shape = CutCornerShape(6.dp), label = { Text(tr("Nome", "Nombre", "Name")) },
        )
    }
    HeroDials(s.hero, ::edit)
    SectionTitle(tr("Raça", "Raza", "Race"))
    Muted(tr("Muda o herói e as tropas que ele leva às próximas batalhas. A história e o séquito continuam.", "Cambia al héroe y las tropas que lleva a las próximas batallas. La historia y el séquito continúan.", "Changes the hero and the troops taken to the next battles. The story and the retinue go on."))
    RaceGrid(catalog, raceLetter(s.race), wide) { id -> Relations.LETTERS.indexOf(id).takeIf { it >= 0 }?.let { r -> host.update { _, now -> now.copy(race = r) } } }
    Spacer(Modifier.padding(4.dp))
}

/** Nível, pontos e atributos à vontade: serve ao herói da campanha e ao das partidas rápidas. */
@Composable
fun HeroDials(hero: Hero, onChange: ((Hero) -> Hero) -> Unit) {
    SectionTitle(tr("Nível e atributos", "Nivel y atributos", "Level and attributes"))
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 10.dp)) {
            Dial(tr("Nível", "Nivel", "Level"), hero.level, 1..Hero.MAX_LEVEL) { n -> onChange { it.atLevel(n) } }
            Dial(tr("Pontos para gastar", "Puntos para gastar", "Points to spend"), hero.points, 0..Hero.MAX_POINTS) { n -> onChange { it.copy(points = n) } }
            attributeNames().forEachIndexed { i, name ->
                Dial(name, hero.attributes[i], 1..Hero.MAX_ATTRIBUTE) { n -> onChange { h -> h.copy(attributes = h.attributes.mapIndexed { k, v -> if (k == i) n else v }) } }
            }
        }
    }
}

fun attributeNames() = listOf(tr("Força", "Fuerza", "Strength"), tr("Destreza", "Destreza", "Dexterity"), tr("Inteligência", "Inteligencia", "Intelligence"), tr("Carisma", "Carisma", "Charisma"))

/** Um número com menos, mais e um controle para arrastar. Só grava quando o dedo solta. */
@Composable
private fun Dial(title: String, value: Int, range: IntRange, text: (Int) -> String = { "$it" }, onChange: (Int) -> Unit) {
    val live = remember(value) { mutableIntStateOf(value) }
    Column(Modifier.fillMaxWidth().padding(horizontal = 18.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(title, Modifier.weight(1f), style = MaterialTheme.typography.titleSmall)
            Text(text(live.intValue), style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.primary)
        }
        DialSlider(live, range, onChange)
    }
}

/** [live] é um estado, e não um número: um toque na barra muda o valor e termina antes de a tela se redesenhar. */
@Composable
private fun DialSlider(live: MutableIntState, range: IntRange, onChange: (Int) -> Unit) = Row(verticalAlignment = Alignment.CenterVertically) {
    IconButton({ onChange(live.intValue - 1) }, enabled = live.intValue > range.first) { Icon(Icons.Rounded.Remove, tr("Menos", "Menos", "Less")) }
    Slider(
        live.intValue.toFloat(), { live.intValue = Math.round(it) }, Modifier.weight(1f), valueRange = range.first.toFloat()..range.last.toFloat(), onValueChangeFinished = { onChange(live.intValue) },
        colors = SliderDefaults.colors(inactiveTrackColor = MaterialTheme.colorScheme.surfaceContainerHighest),
    )
    IconButton({ onChange(live.intValue + 1) }, enabled = live.intValue < range.last) { Icon(Icons.Rounded.Add, tr("Mais", "Más", "More")) }
}

// ---- magias

@Composable
fun SpellCheats(hero: Hero, onChange: ((Hero) -> Hero) -> Unit) {
    val all = hero.spells.size == Magic.entries.size
    SectionTitle(tr("Magias aprendidas: ${hero.spells.size} de ${Magic.entries.size}", "Hechizos aprendidos: ${hero.spells.size} de ${Magic.entries.size}", "Spells learned: ${hero.spells.size} of ${Magic.entries.size}"))
    Muted(
        tr(
            "As seis primeiras todo herói sabe; estas se somam a elas. O herói tem ${hero.mana} de mana sem os itens: mais Inteligência, mais mana.",
            "Las seis primeras las sabe todo héroe; estas se suman a ellas. El héroe tiene ${hero.mana} de maná sin los objetos: más Inteligencia, más maná.",
            "Every hero knows the first six; these add to them. The hero has ${hero.mana} mana without items: more Intelligence, more mana.",
        ),
    )
    OutlineButton(if (all) tr("Esquecer todas", "Olvidar todos", "Forget all") else tr("Aprender todas", "Aprender todos", "Learn all"), { onChange { it.copy(spells = if (all) emptySet() else Magic.entries.toSet()) } }, icon = Icons.Rounded.AutoFixHigh)
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 6.dp)) {
            Magic.entries.forEach { m ->
                val short = if (m.mana > hero.mana) tr(" · falta mana ao herói", " · al héroe le falta maná", " · the hero lacks the mana") else ""
                SwitchRow(tr("${m.label} · ${m.mana} de mana", "${m.label} · ${m.mana} de maná", "${m.label} · ${m.mana} mana"), m.hint + short, m in hero.spells) { on -> onChange { it.copy(spells = if (on) it.spells + m else it.spells - m) } }
            }
        }
    }
    Spacer(Modifier.padding(4.dp))
}

// ---- itens

private const val ALL = -1
private const val MINE = -2
private const val SETS = -3

@Composable
private fun ItemCheats(host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState) {
    var filter by rememberSaveable { mutableIntStateOf(ALL) }
    var search by rememberSaveable { mutableStateOf("") }
    var looking by remember { mutableStateOf<Item?>(null) }
    val full = s.pack.size >= Campaign.PACK
    val found = remember(c, filter, search, if (filter == MINE) s.pack + s.worn else null) {
        c.data.items.values.filter { i -> (filter < 0 || ItemSlot.of(i).ordinal == filter) && (filter != MINE || c.owns(s, i.id)) && (search.isBlank() || i.name.contains(search.trim(), ignoreCase = true)) }.sortedBy { it.name }
    }
    ChipLine(listOf(ALL to tr("Todos", "Todos", "All"), MINE to tr("Meus", "Míos", "Mine"), SETS to tr("Conjuntos", "Conjuntos", "Sets")) + ItemSlot.entries.map { it.ordinal to it.label() }, filter) { filter = it }
    LazyVerticalGrid(
        GridCells.Adaptive(92.dp), Modifier.fillMaxSize().padding(horizontal = 16.dp),
        horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        item(span = { GridItemSpan(maxLineSpan) }) {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                if (filter != SETS) OutlinedTextField(
                    search, { search = it }, Modifier.widthIn(max = 460.dp).fillMaxWidth(), singleLine = true, shape = CutCornerShape(6.dp),
                    label = { Text(tr("Procurar pelo nome", "Buscar por el nombre", "Search by name")) }, leadingIcon = { Icon(Icons.Rounded.Search, null) },
                    trailingIcon = if (search.isEmpty()) null else ({ IconButton({ search = "" }) { Icon(Icons.Rounded.Close, tr("Limpar", "Limpiar", "Clear")) } }),
                )
                Muted(
                    tr("Mochila: ${s.pack.size} de ${Campaign.PACK}", "Mochila: ${s.pack.size} de ${Campaign.PACK}", "Pack: ${s.pack.size} of ${Campaign.PACK}") + " · " +
                        if (full) tr("cheia: tire algum item antes de pôr outro", "llena: quita algún objeto antes de poner otro", "full: take an item out before adding another")
                        else tr("toque num item para ver o que ele faz e ficar com ele", "toca un objeto para ver qué hace y quedártelo", "tap an item to see what it does and keep it"),
                )
            }
        }
        if (filter == SETS) c.data.sets.filter { it.items.isNotEmpty() }.forEach { set ->
            val parts = set.items.mapNotNull { c.data.items[it] }
            val missing = parts.filter { !c.owns(s, it.id) }
            item(span = { GridItemSpan(maxLineSpan) }) {
                Row(Modifier.padding(top = 8.dp), verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        Text(set.name, style = MaterialTheme.typography.titleMedium)
                        Muted(powersText(set.powers).ifEmpty { tr("Sem efeito no Etheria", "Sin efecto en Etheria", "No effect in Etheria") })
                    }
                    Spacer(Modifier.width(10.dp))
                    if (missing.isEmpty()) Muted(tr("completo", "completo", "complete"))
                    else OutlineButton(tr("Pegar", "Tomar", "Take"), { host.update { r, now -> missing.fold(now) { a, i -> r.give(a, i.id) } } }, enabled = s.pack.size + missing.size <= Campaign.PACK, icon = Icons.Rounded.Add)
                }
            }
            items(parts) { i -> ItemCell(catalog, i, c.owns(s, i.id)) { looking = i } }
        } else items(found, key = { it.id }) { i -> ItemCell(catalog, i, c.owns(s, i.id)) { looking = i } }
        item(span = { GridItemSpan(maxLineSpan) }) { Spacer(Modifier.padding(4.dp)) }
    }
    looking?.let { i ->
        val close = { looking = null }
        FullDialog(close, 460.dp) {
            Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                ItemHeader(catalog, i)
                if (i.description.isNotEmpty()) Text(i.description, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
                if (c.owns(s, i.id)) {
                    if (i.id in s.pack) GoldButton(tr("Usar", "Usar", "Wear"), { host.update { r, now -> r.wear(now, i.id) }; close() }, Modifier.fillMaxWidth())
                    OutlineButton(tr("Tirar do herói", "Quitárselo al héroe", "Take from the hero"), { host.update { r, now -> r.take(now, i.id) }; close() }, Modifier.fillMaxWidth())
                } else {
                    GoldButton(tr("Pôr na mochila", "Poner en la mochila", "Put in the pack"), { host.update { r, now -> r.give(now, i.id) }; close() }, Modifier.fillMaxWidth(), enabled = !full)
                    OutlineButton(tr("Usar já", "Usar ya", "Wear now"), { host.update { r, now -> r.wear(r.give(now, i.id), i.id) }; close() }, Modifier.fillMaxWidth(), enabled = !full)
                    if (full) Muted(tr("A mochila está cheia.", "La mochila está llena.", "The pack is full."))
                }
                OutlineButton(tr("Fechar", "Cerrar", "Close"), close, Modifier.fillMaxWidth())
            }
        }
    }
}

@Composable
private fun ItemCell(catalog: Catalog, i: Item, mine: Boolean, onClick: () -> Unit) = Column(Modifier.clickable(onClick = onClick), horizontalAlignment = Alignment.CenterHorizontally) {
    ItemArt(catalog, i, 110.dp, if (mine) Modifier.border(3.dp, Brand.gold, CutCornerShape(5.dp)) else Modifier, bright = mine)
    Text(
        i.name, Modifier.fillMaxWidth().padding(top = 3.dp), style = MaterialTheme.typography.labelSmall, textAlign = TextAlign.Center, minLines = 2, maxLines = 2, overflow = TextOverflow.Ellipsis,
        color = if (mine) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurfaceVariant,
    )
}

// ---- povos

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun PeopleCheats(host: CampaignHost, catalog: Catalog, s: CampaignState) = Page(760.dp) {
    val everyone = s.relations.indices.toList()
    SectionTitle(tr("Amizade com os povos", "Amistad con los pueblos", "Friendship with the peoples"))
    Muted(
        tr(
            "Amigos (5 ou mais) e aliados (15 ou mais) abrem lojas, tavernas e missões. Inimigos (−5 ou menos) armam emboscadas, e algumas batalhas só existem contra eles.",
            "Los amigos (5 o más) y los aliados (15 o más) abren tiendas, tabernas y misiones. Los enemigos (−5 o menos) tienden emboscadas, y algunas batallas solo existen contra ellos.",
            "Friends (5 or more) and allies (15 or more) open shops, taverns and quests. Enemies (−5 or less) set ambushes, and some battles only exist against them.",
        ),
    )
    FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        OutlineButton(tr("Todos aliados", "Todos aliados", "All allies"), { host.update { c, now -> c.regard(now, everyone, Campaign.REGARD) } })
        OutlineButton(tr("Todos amigos", "Todos amigos", "All friends"), { host.update { c, now -> c.regard(now, everyone, 5) } })
        OutlineButton(tr("Todos neutros", "Todos neutrales", "All neutral"), { host.update { c, now -> c.regard(now, everyone, 0) } })
        OutlineButton(tr("Como no começo", "Como al principio", "As at the start"), { host.update { c, now -> everyone.fold(now) { a, i -> c.regard(a, listOf(i), Relations.START[now.race][i]) } } })
    }
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 8.dp)) {
            everyone.forEach { i ->
                val v = s.relation(i)
                val live = remember(v) { mutableIntStateOf(v) }
                val mood = attitude(live.intValue)
                Row(Modifier.padding(horizontal = 14.dp, vertical = 5.dp), verticalAlignment = Alignment.CenterVertically) {
                    RaceImage(catalog, raceLetter(i), 52.dp, border = mood.color())
                    Spacer(Modifier.width(10.dp))
                    Column(Modifier.weight(1f)) {
                        Row {
                            Text(raceName(catalog, i), Modifier.weight(1f), style = MaterialTheme.typography.titleSmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
                            Text("${mood.label()} ${if (live.intValue > 0) "+" else ""}${live.intValue}", style = MaterialTheme.typography.titleSmall, color = mood.color())
                        }
                        DialSlider(live, -Campaign.REGARD..Campaign.REGARD) { n -> host.update { c, now -> c.regard(now, listOf(i), n) } }
                    }
                }
            }
        }
    }
    Spacer(Modifier.padding(4.dp))
}
