package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.MenuBook
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.PersonRemove
import androidx.compose.material3.FilledIconButton
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.Pack
import io.github.ald3b4r4n.etheria.core.campaign.Band
import io.github.ald3b4r4n.etheria.core.campaign.Campaign
import io.github.ald3b4r4n.etheria.core.campaign.CampaignState
import io.github.ald3b4r4n.etheria.core.campaign.Entry
import io.github.ald3b4r4n.etheria.core.campaign.Gear
import io.github.ald3b4r4n.etheria.core.campaign.Item
import io.github.ald3b4r4n.etheria.core.campaign.ItemSlot
import io.github.ald3b4r4n.etheria.core.campaign.Soldier
import io.github.ald3b4r4n.etheria.core.campaign.attitude
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.CampaignHost
import io.github.ald3b4r4n.etheria.ui.components.RaceImage
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
import io.github.ald3b4r4n.etheria.ui.components.ConfirmDialog
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Framed
import io.github.ald3b4r4n.etheria.ui.components.FullDialog
import io.github.ald3b4r4n.etheria.ui.components.GoldProgressBar
import io.github.ald3b4r4n.etheria.ui.components.IconBadge
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import io.github.ald3b4r4n.etheria.ui.components.SheetImage
import io.github.ald3b4r4n.etheria.ui.theme.Brand

@Composable
fun ItemArt(catalog: Catalog, i: Item, height: Dp, modifier: Modifier = Modifier, bright: Boolean = false) =
    SheetImage(catalog.campaignArt("items"), (i.column + 1) * 70, i.row * 110, 70, 110, height, modifier, if (bright) Brand.GoldLight else Brand.GoldDark)

@Composable
fun BandArt(catalog: Catalog, card: Int, height: Dp) = SheetImage(catalog.campaignArt("campaignmercenaries"), card * 90, 0, 90, 110, height)

// ---- herói

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun HeroTab(host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState, wide: Boolean) {
    var looking by remember { mutableStateOf<Item?>(null) }
    val h = s.hero
    Page {
        EtheriaCard(Modifier.fillMaxWidth()) {
            Row(Modifier.padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
                HeroFace(catalog, raceLetter(s.race), h.portrait, if (wide) 128.dp else 92.dp)
                Spacer(Modifier.width(16.dp))
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(7.dp)) {
                    Text(h.name, style = MaterialTheme.typography.titleLarge)
                    Row {
                        Text(tr("Nível ${h.level}", "Nivel ${h.level}", "Level ${h.level}"), Modifier.weight(1f), style = MaterialTheme.typography.titleMedium)
                        Muted("${h.xp} / ${h.nextXp} xp")
                    }
                    GoldProgressBar(h.progress)
                    Muted(tr("${h.wins} vitórias · ${h.losses} derrotas", "${h.wins} victorias · ${h.losses} derrotas", "${h.wins} wins · ${h.losses} losses"))
                }
            }
        }
        PortraitButton(catalog, raceLetter(s.race), h.portrait) { n -> host.update { _, now -> now.copy(hero = now.hero.copy(portrait = n)) } }
        SectionTitle(if (h.points > 0) tr("Atributos: ${h.points} pontos para gastar", "Atributos: ${h.points} puntos para gastar", "Attributes: ${h.points} points to spend") else tr("Atributos", "Atributos", "Attributes"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            Column(Modifier.padding(vertical = 8.dp)) {
                attributeNames().forEachIndexed { i, name ->
                    Row(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 4.dp), verticalAlignment = Alignment.CenterVertically) {
                        Text(name, Modifier.weight(1f), style = MaterialTheme.typography.titleMedium)
                        Text("${h.attributes[i]}", style = MaterialTheme.typography.titleLarge, color = MaterialTheme.colorScheme.primary)
                        Spacer(Modifier.width(14.dp))
                        FilledIconButton({ host.update { _, now -> now.copy(hero = now.hero.spend(i)) } }, enabled = h.points > 0, shape = CutCornerShape(6.dp)) { Icon(Icons.Rounded.Add, name) }
                    }
                }
            }
        }
        SectionTitle(tr("Em uso", "En uso", "Worn"))
        val worn = s.worn.mapNotNull { c.data.items[it] }
        if (worn.isEmpty()) Muted(tr("Nada ainda: toque num item da mochila para usar.", "Nada todavía: toca un objeto de la mochila para usarlo.", "Nothing yet: tap an item in the pack to wear it."))
        else ItemRow(catalog, worn) { looking = it }
        val total = bonusList(Gear.total(c.data, s))
        if (total.isNotEmpty()) Text(total.joinToString(" · "), style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.primary)
        Muted(potionsText(h.pack))
        c.data.sets.filter { set -> set.items.isNotEmpty() && set.items.any { c.owns(s, it) } }.forEach { set ->
            val have = set.items.count { c.owns(s, it) }
            Muted("${set.name}: $have/${set.items.size}" + if (set.items.all { it in s.worn }) " · ${powersText(set.powers)}" else "")
        }
        SectionTitle(tr("Mochila: ${s.pack.size} de ${Campaign.PACK}", "Mochila: ${s.pack.size} de ${Campaign.PACK}", "Pack: ${s.pack.size} of ${Campaign.PACK}"))
        val pack = s.pack.mapNotNull { c.data.items[it] }
        if (pack.isEmpty()) Muted(tr("Vazia. Itens vêm de recompensas, mercadores e do que se acha nas batalhas.", "Vacía. Los objetos vienen de recompensas, mercaderes y de lo que se halla en las batallas.", "Empty. Items come from rewards, merchants and what you find in battle."))
        else ItemRow(catalog, pack) { looking = it }
        if (s.blessings.isNotEmpty()) {
            SectionTitle(tr("Conquistas", "Logros", "Boons"))
            s.blessings.mapNotNull { c.data.blessings[it] }.forEach { b -> CardHeader(Icons.Rounded.AutoAwesome, b.name, powersText(listOf(b.power)).ifEmpty { b.description }) }
        }
        Spacer(Modifier.padding(4.dp))
    }
    looking?.let { i ->
        val on = i.id in s.worn
        ItemDialog(catalog, i, { looking = null }) {
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                if (!on) OutlineButton(tr("Largar", "Tirar", "Drop"), { host.update { r, now -> r.drop(now, i.id) }; looking = null })
                OutlineButton(if (on) tr("Tirar", "Quitar", "Take off") else tr("Usar", "Usar", "Wear"), { host.update { r, now -> if (on) r.unwear(now, i.id) else r.wear(now, i.id) }; looking = null }, Modifier.weight(1f))
            }
        }
    }
}

@Composable
fun ItemHeader(catalog: Catalog, i: Item) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        ItemArt(catalog, i, 104.dp)
        Spacer(Modifier.width(14.dp))
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(3.dp)) {
            Text(i.name, style = MaterialTheme.typography.titleLarge)
            Muted(ItemSlot.of(i).label())
            Text(powersText(i.powers).ifEmpty { tr("Sem efeito no Etheria", "Sin efecto en Etheria", "No effect in Etheria") }, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.primary)
        }
    }
}

/** O item por inteiro, com o que se pode fazer com ele embaixo. */
@Composable
fun ItemDialog(catalog: Catalog, i: Item, onDismiss: () -> Unit, actions: @Composable () -> Unit = {}) {
    FullDialog(onDismiss, 460.dp) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            ItemHeader(catalog, i)
            if (i.description.isNotEmpty()) Text(i.description, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
            actions()
        }
    }
}

fun potionsText(p: Pack): String = p.ready.let { (life, mana) -> tr("Poções para a próxima batalha: $life de vida e $mana de mana", "Pociones para la próxima batalla: $life de vida y $mana de maná", "Potions for the next battle: $life healing and $mana mana") }

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun ItemRow(catalog: Catalog, items: List<Item>, onClick: (Item) -> Unit) {
    FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) { items.forEach { i -> ItemArt(catalog, i, 92.dp, Modifier.clickable { onClick(i) }) } }
}

// ---- séquito

@Composable
fun ArmyTab(host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState) {
    var leaving by remember { mutableIntStateOf(-1) }
    Page {
        SectionTitle(tr("Séquito: ${s.retinue.size} de ${Campaign.RETINUE}", "Séquito: ${s.retinue.size} de ${Campaign.RETINUE}", "Retinue: ${s.retinue.size} of ${Campaign.RETINUE}"))
        Muted(tr("Vai com você às batalhas, ganha experiência e guarda o nível. Quem cai não volta.", "Te acompaña en las batallas, gana experiencia y conserva el nivel. Quien cae no vuelve.", "They go to battle with you, gain experience and keep their level. Those who fall do not come back."))
        s.retinue.forEachIndexed { i, u ->
            EtheriaCard(Modifier.fillMaxWidth()) {
                SoldierRow(c, catalog, u) { IconButton({ leaving = i }) { Icon(Icons.Rounded.PersonRemove, tr("Dispensar", "Despedir", "Dismiss"), tint = MaterialTheme.colorScheme.onSurfaceVariant) } }
            }
        }
        if (s.veterans.isNotEmpty()) {
            SectionTitle(tr("Veteranos da última vitória", "Veteranos de la última victoria", "Veterans of the last victory"))
            Muted(tr("Escolha quem entra no séquito antes de seguir viagem.", "Elige quién entra en el séquito antes de seguir viaje.", "Choose who joins your retinue before you travel on."))
            s.veterans.forEachIndexed { i, u ->
                EtheriaCard(Modifier.fillMaxWidth()) {
                    SoldierRow(c, catalog, u) { OutlineButton(tr("Chamar", "Llamar", "Recruit"), { host.update { r, now -> r.promote(now, i) } }, enabled = s.retinue.size < Campaign.RETINUE) }
                }
            }
        }
        SectionTitle(tr("Mercenários: ${s.bands.size} de ${Campaign.BANDS}", "Mercenarios: ${s.bands.size} de ${Campaign.BANDS}", "Mercenaries: ${s.bands.size} of ${Campaign.BANDS}"))
        Muted(tr("Contratados nas tavernas, lutam só na próxima batalha.", "Contratados en las tabernas, luchan solo en la próxima batalla.", "Hired in taverns, they fight in the next battle only."))
        s.bands.mapNotNull { c.data.bands[it] }.forEach { b -> EtheriaCard(Modifier.fillMaxWidth()) { BandRow(catalog, b) } }
        Spacer(Modifier.padding(4.dp))
    }
    s.retinue.getOrNull(leaving)?.let { u ->
        ConfirmDialog(
            tr("Dispensar?", "¿Despedir?", "Dismiss?"), tr("${soldierName(catalog, u)} deixa o séquito para sempre.", "${soldierName(catalog, u)} deja el séquito para siempre.", "${soldierName(catalog, u)} leaves your retinue for good."),
            tr("Dispensar", "Despedir", "Dismiss"), { leaving = -1 },
        ) { host.update { r, now -> r.dismiss(now, s.retinue.indexOf(u)) } }
    }
}

fun soldierName(catalog: Catalog, u: Soldier) = u.name.ifEmpty { unitName(catalog, u.code) }

@Composable
fun SoldierRow(c: Campaign, catalog: Catalog, u: Soldier, trailing: @Composable () -> Unit) {
    Row(Modifier.padding(10.dp), verticalAlignment = Alignment.CenterVertically) {
        Framed(catalog.unitImage(u.code), 58.dp)
        Spacer(Modifier.width(12.dp))
        Column(Modifier.weight(1f)) {
            Text(soldierName(catalog, u), style = MaterialTheme.typography.titleMedium)
            Muted((if (u.name.isNotEmpty()) unitName(catalog, u.code) + " · " else "") + tr("nível ${u.level}", "nivel ${u.level}", "level ${u.level}") + " · " + points(c.points(u.code)))
        }
        trailing()
    }
}

fun points(n: Int): String = tr(if (n == 1) "1 ponto" else "$n pontos", if (n == 1) "1 punto" else "$n puntos", if (n == 1) "1 point" else "$n points")

@Composable
fun BandRow(catalog: Catalog, b: Band, trailing: @Composable () -> Unit = {}) {
    Row(Modifier.padding(10.dp), verticalAlignment = Alignment.CenterVertically) {
        BandArt(catalog, b.race, 88.dp)
        Spacer(Modifier.width(12.dp))
        Column(Modifier.weight(1f)) {
            Text(b.name, style = MaterialTheme.typography.titleMedium)
            // Uma tropa citada nos arquivos do jogo não existe nas regras dele: fica de fora também aqui.
            b.units.filter { catalog.unit(it.code) != null }.forEach { u ->
                Muted((if (u.name.isNotEmpty()) "${u.name}, " else if (u.number > 1) "${u.number} × " else "") + unitName(catalog, u.code) + " · " + tr("nível ${u.level}", "nivel ${u.level}", "level ${u.level}"))
            }
        }
        trailing()
    }
}

// ---- diário e povos

@Composable
fun JournalTab(c: Campaign, s: CampaignState) {
    Page(760.dp) {
        SectionTitle(tr("Diário", "Diario", "Journal"))
        s.journal.asReversed().forEach { e -> JournalEntry(c, e) }
        Spacer(Modifier.padding(4.dp))
    }
}

@Composable
private fun JournalEntry(c: Campaign, e: Entry) {
    val d = c.data.deed(e.code)
    val note = d?.notes?.firstOrNull { it.kind == e.kind }
    val lines = if (e.kind == "prologue") c.data.prologue.second else note?.paragraphs.orEmpty()
    if (lines.isEmpty()) return
    EtheriaCard(Modifier.fillMaxWidth(), highlight = note?.important == true || e.kind == "prologue") {
        Column(Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(7.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                IconBadge(d?.kind?.icon() ?: Icons.AutoMirrored.Rounded.MenuBook, if (e.kind == "defeat") Brand.Red else Brand.Gold, 34.dp)
                Spacer(Modifier.width(10.dp))
                Column {
                    Text(d?.name ?: c.data.prologue.first, style = MaterialTheme.typography.titleSmall)
                    Muted(date(e.time))
                }
            }
            lines.forEach { Text(it, style = MaterialTheme.typography.bodyMedium) }
        }
    }
}

@Composable
fun PeoplesTab(catalog: Catalog, s: CampaignState) {
    Page(760.dp) {
        SectionTitle(tr("Como os povos veem o herói", "Cómo ven los pueblos al héroe", "How the peoples see the hero"))
        Muted(tr("Amigos abrem lojas, tavernas e missões; inimigos armam emboscadas nas estradas deles.", "Los amigos abren tiendas, tabernas y misiones; los enemigos tienden emboscadas en sus caminos.", "Friends open shops, taverns and quests; enemies set ambushes on their roads."))
        s.relations.indices.sortedByDescending { s.relation(it) }.forEach { i ->
            val v = s.relation(i)
            val mood = attitude(v)
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                RaceImage(catalog, raceLetter(i), 44.dp, border = mood.color())
                Spacer(Modifier.width(12.dp))
                Text(raceName(catalog, i), Modifier.weight(1f), style = MaterialTheme.typography.titleSmall)
                Text(mood.label(), style = MaterialTheme.typography.titleSmall, color = mood.color())
                Text(if (v > 0) "+$v" else "$v", Modifier.width(56.dp), style = MaterialTheme.typography.titleSmall, color = MaterialTheme.colorScheme.onSurfaceVariant, textAlign = androidx.compose.ui.text.style.TextAlign.End)
            }
        }
        Spacer(Modifier.size(4.dp))
    }
}
