package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.EmojiEvents
import androidx.compose.material.icons.rounded.HeartBroken
import androidx.compose.material.icons.rounded.Paid
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Remove
import androidx.compose.material.icons.rounded.Star
import androidx.compose.material.icons.rounded.StarBorder
import androidx.compose.material.icons.rounded.Warning
import androidx.compose.material3.Checkbox
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.campaign.BattlePlan
import io.github.ald3b4r4n.etheria.core.campaign.Campaign
import io.github.ald3b4r4n.etheria.core.campaign.CampaignState
import io.github.ald3b4r4n.etheria.core.campaign.Deed
import io.github.ald3b4r4n.etheria.core.campaign.DeedKind
import io.github.ald3b4r4n.etheria.core.campaign.Episode
import io.github.ald3b4r4n.etheria.core.campaign.Outcome
import io.github.ald3b4r4n.etheria.core.campaign.Pending
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.CampaignHost
import io.github.ald3b4r4n.etheria.ui.components.RaceImage
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Framed
import io.github.ald3b4r4n.etheria.ui.components.FullDialog
import io.github.ald3b4r4n.etheria.ui.components.GoldButton
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import io.github.ald3b4r4n.etheria.ui.components.SheetImage
import io.github.ald3b4r4n.etheria.ui.components.rememberImage
import io.github.ald3b4r4n.etheria.ui.theme.Brand
import kotlinx.coroutines.delay

/** Tudo o que aparece por cima do mapa: uma ação aberta, uma emboscada, o relato e os episódios. */
@Composable
fun CampaignDialogs(host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState?) {
    val outcome by host.outcome.collectAsState()
    val ambush by host.ambush.collectAsState()
    val episode by host.episode.collectAsState()
    val story = episode
    val told = outcome
    val trap = ambush
    val deed = DeedChoice.deed
    when {
        story != null -> EpisodeDialog(catalog, story) { host.episodeOver() }
        s == null -> Unit
        told != null -> OutcomeDialog(c, catalog, told) { host.told() }
        trap != null -> BattleDialog(host, c, catalog, s, trap.first, trap.second) { host.turnBack() }
        deed != null && s.pending == null -> {
            val close = { DeedChoice.open(null) }
            when (deed.kind) {
                DeedKind.BATTLE -> BattleDialog(host, c, catalog, s, deed, null, close)
                DeedKind.ITEM -> ShopDialog(host, c, catalog, s, deed, close)
                DeedKind.MERCENARY -> TavernDialog(host, c, catalog, s, deed, close)
                DeedKind.RETINUE -> RecruitDialog(host, c, catalog, s, deed, close)
                DeedKind.XP -> TrainingDialog(host, catalog, s, deed, close)
                DeedKind.MESSAGE, DeedKind.CHOICE -> TalkDialog(host, s, deed, close)
            }
        }
    }
}

/** Título, texto rolável e botões embaixo: o corpo de quase todas as janelas. */
@Composable
private fun Sheet(onDismiss: () -> Unit, width: Int = 560, footer: @Composable ColumnScope.() -> Unit, content: @Composable ColumnScope.() -> Unit) {
    FullDialog(onDismiss, width.dp) {
        Column(Modifier.padding(16.dp)) {
            Column(Modifier.weight(1f, fill = false).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp), content = content)
            Column(Modifier.fillMaxWidth().padding(top = 14.dp), verticalArrangement = Arrangement.spacedBy(8.dp), content = footer)
        }
    }
}

@Composable
private fun Purse(s: CampaignState) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        Icon(Icons.Rounded.Paid, null, Modifier.size(20.dp), tint = Brand.Gold)
        Spacer(Modifier.width(6.dp))
        Text(crowns(s.crowns), style = MaterialTheme.typography.titleSmall, color = MaterialTheme.colorScheme.primary)
    }
}

@Composable
private fun CloseButton(onClick: () -> Unit) = OutlineButton(tr("Fechar", "Cerrar", "Close"), onClick, Modifier.fillMaxWidth())

@Composable
private fun TalkDialog(host: CampaignHost, s: CampaignState, d: Deed, close: () -> Unit) {
    Sheet(close, footer = {
        if (d.kind == DeedKind.CHOICE) d.options.sortedByDescending { it.first }.forEach { (n, text) ->
            OutlineButton(text, { close(); host.act { r, now -> r.choose(now, d, n) } }, Modifier.fillMaxWidth())
        }
        CloseButton(close)
    }) {
        CardHeader(d.kind.icon(), d.name, if (d.kind == DeedKind.CHOICE) tr("Decidir leva um dia", "Decidir lleva un día", "Deciding takes a day") else null, d.kind.color())
        Text(d.text, style = MaterialTheme.typography.bodyLarge)
    }
}

@Composable
private fun ShopDialog(host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState, d: Deed, close: () -> Unit) {
    val goods = c.goods(s, d)
    Sheet(close, footer = { CloseButton(close) }) {
        CardHeader(d.kind.icon(), d.name, d.help) { Purse(s) }
        if (goods.isEmpty()) Muted(tr("Nada à venda hoje. As ofertas mudam com os dias.", "Nada a la venta hoy. Las ofertas cambian con los días.", "Nothing for sale today. Offers change as days go by."))
        goods.forEach { (i, price) ->
            EtheriaCard(Modifier.fillMaxWidth()) {
                Column(Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    ItemHeader(catalog, i)
                    OutlineButton(tr("Comprar por ${crowns(price)}", "Comprar por ${crowns(price)}", "Buy for ${crowns(price)}"), { host.update { r, now -> r.buy(now, d, i.id) } }, Modifier.fillMaxWidth(), enabled = price <= s.crowns && s.pack.size < Campaign.PACK)
                }
            }
        }
        val mine = s.pack.mapNotNull { c.data.items[it] }
        if (d.sellRate > 0 && mine.isNotEmpty()) {
            SectionTitle(tr("Vender da mochila", "Vender de la mochila", "Sell from the pack"))
            mine.forEach { i ->
                Row(verticalAlignment = Alignment.CenterVertically) {
                    ItemArt(catalog, i, 62.dp)
                    Spacer(Modifier.width(12.dp))
                    Column(Modifier.weight(1f)) {
                        Text(i.name, style = MaterialTheme.typography.titleSmall)
                        Muted(powersText(catalog, i.powers))
                    }
                    OutlineButton("+${c.sellPrice(d, i)}", { host.update { r, now -> r.sell(now, d, i.id) } }, icon = Icons.Rounded.Paid)
                }
            }
        }
    }
}

@Composable
private fun TavernDialog(host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState, d: Deed, close: () -> Unit) {
    val bands = c.bands(s, d)
    val full = s.bands.size >= Campaign.BANDS
    Sheet(close, footer = { CloseButton(close) }) {
        CardHeader(d.kind.icon(), d.name, d.help) { Purse(s) }
        Muted(if (full) tr("Você já tem ${Campaign.BANDS} companhias contratadas.", "Ya tienes ${Campaign.BANDS} compañías contratadas.", "You already hired ${Campaign.BANDS} companies.") else tr("Lutam na sua próxima batalha e depois vão embora.", "Luchan en tu próxima batalla y luego se van.", "They fight in your next battle and then leave."))
        if (bands.isEmpty()) Muted(tr("Ninguém procurando trabalho hoje. As ofertas mudam com os dias.", "Nadie busca trabajo hoy. Las ofertas cambian con los días.", "Nobody looking for work today. Offers change as days go by."))
        bands.forEach { b ->
            EtheriaCard(Modifier.fillMaxWidth()) {
                BandRow(catalog, b)
                OutlineButton(tr("Contratar por ${crowns(b.cost)}", "Contratar por ${crowns(b.cost)}", "Hire for ${crowns(b.cost)}"), { host.update { r, now -> r.hire(now, d, b.id) } }, Modifier.fillMaxWidth().padding(10.dp), enabled = !full && b.cost <= s.crowns)
            }
        }
    }
}

@Composable
private fun RecruitDialog(host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState, d: Deed, close: () -> Unit) {
    val who = c.recruit(s, d)
    val full = s.retinue.size >= Campaign.RETINUE
    Sheet(close, footer = {
        GoldButton(
            if (d.cost == 0) tr("Aceitar no séquito", "Aceptar en el séquito", "Welcome to the retinue") else tr("Recrutar por ${crowns(d.cost)}", "Reclutar por ${crowns(d.cost)}", "Recruit for ${crowns(d.cost)}"),
            { host.act(show = false) { r, now -> r.enlist(now, d) }; close() }, Modifier.fillMaxWidth(), enabled = !full && d.cost <= s.crowns && who != null,
        )
        CloseButton(close)
    }) {
        CardHeader(d.kind.icon(), d.heading.ifEmpty { d.name }, d.help) { Purse(s) }
        Text(d.text, style = MaterialTheme.typography.bodyLarge)
        if (who != null) EtheriaCard(Modifier.fillMaxWidth()) { SoldierRow(c, catalog, who) {} }
        if (full) Muted(tr("O séquito está completo: dispense alguém antes.", "El séquito está completo: despide a alguien antes.", "Your retinue is full: dismiss someone first."))
    }
}

@Composable
private fun TrainingDialog(host: CampaignHost, catalog: Catalog, s: CampaignState, d: Deed, close: () -> Unit) {
    val most = if (d.cost > 0) s.crowns / d.cost else 0
    var times by remember(most) { mutableIntStateOf(minOf(1, most)) }
    Sheet(close, footer = {
        GoldButton(tr("Treinar", "Entrenar", "Train"), { host.act(show = false) { r, now -> r.train(now, d, times) } }, Modifier.fillMaxWidth(), enabled = times > 0,
            subtitle = if (times > 0) tr("+${times * 10} de experiência por ${crowns(times * d.cost)}", "+${times * 10} de experiencia por ${crowns(times * d.cost)}", "+${times * 10} experience for ${crowns(times * d.cost)}") else null)
        CloseButton(close)
    }) {
        CardHeader(d.kind.icon(), d.heading.ifEmpty { d.name }, d.help) { Purse(s) }
        Row(horizontalArrangement = Arrangement.spacedBy(14.dp)) {
            SheetImage(catalog.campaignArt("campaignxp"), d.image * 70, 0, 70, 110, 130.dp)
            Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text(d.text, style = MaterialTheme.typography.bodyLarge)
                Muted(tr("Cada lição custa ${crowns(d.cost)}. Nível ${s.hero.level}, ${s.hero.xp} de ${s.hero.nextXp}.", "Cada lección cuesta ${crowns(d.cost)}. Nivel ${s.hero.level}, ${s.hero.xp} de ${s.hero.nextXp}.", "Each lesson costs ${crowns(d.cost)}. Level ${s.hero.level}, ${s.hero.xp} of ${s.hero.nextXp}."))
            }
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.Center, verticalAlignment = Alignment.CenterVertically) { Stepper(times, 0..most) { times = it } }
    }
}

@Composable
private fun Stepper(value: Int, range: IntRange, onChange: (Int) -> Unit) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        IconButton({ onChange(value - 1) }, enabled = value > range.first) { Icon(Icons.Rounded.Remove, tr("Menos", "Menos", "Less")) }
        Text("$value", Modifier.widthIn(min = 26.dp), textAlign = TextAlign.Center, style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.primary)
        IconButton({ onChange(value + 1) }, enabled = value < range.last) { Icon(Icons.Rounded.Add, tr("Mais", "Más", "More")) }
    }
}

// ---- batalha

@Composable
private fun BattleDialog(host: CampaignHost, c: Campaign, catalog: Catalog, s: CampaignState, d: Deed, trap: Pending?, close: () -> Unit) {
    val plan = remember(s, d, trap) { if (trap != null) c.plan(s, d, trap.seed) else c.plan(s, d) }
    if (plan == null) {
        Sheet(close, footer = { CloseButton(close) }) { CardHeader(Icons.Rounded.Warning, d.name, tr("O mapa desta batalha não está nesta cópia do jogo.", "El mapa de esta batalla no está en esta copia del juego.", "This battle's map is missing from this copy of the game."), Brand.Red) }
        return
    }
    var party by remember(plan) { mutableStateOf(c.usual(s, plan).toSet()) }
    val troops = remember(plan) { mutableStateMapOf<String, Int>() }
    val used = party.sumOf { c.points(s.retinue[it].code) } + troops.entries.sumOf { c.points(it.key) * it.value }
    val left = plan.points - used
    Sheet(close, 680, footer = {
        GoldButton(tr("À batalha!", "¡A la batalla!", "To battle!"), { close(); host.fight(plan, party.sorted(), troops.filterValues { it > 0 }, trap) }, Modifier.fillMaxWidth(), enabled = d.entry <= s.crowns, icon = Icons.Rounded.PlayArrow,
            subtitle = if (d.entry > 0) tr("Entrada: ${crowns(d.entry)}", "Entrada: ${crowns(d.entry)}", "Entry fee: ${crowns(d.entry)}") else null)
        OutlineButton(if (trap != null) tr("Voltar atrás", "Volver atrás", "Turn back") else tr("Agora não", "Ahora no", "Not now"), close, Modifier.fillMaxWidth())
    }) {
        CardHeader(if (trap != null) Icons.Rounded.Warning else d.kind.icon(), d.name, if (trap != null) tr("Emboscada no caminho", "Emboscada en el camino", "Ambush on the road") else d.help, Brand.Ember)
        if (d.text.isNotEmpty()) Text(d.text, style = MaterialTheme.typography.bodyLarge)
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(goalText(plan.map), Modifier.weight(1f), style = MaterialTheme.typography.titleSmall, color = MaterialTheme.colorScheme.primary)
            Stars(plan.stars)
        }
        Foes(catalog, plan)
        val gains = d.prizes.filter { it.short.isNotEmpty() || it.amount > 0 }
        if (gains.isNotEmpty()) Muted(tr("Recompensa: ", "Recompensa: ", "Reward: ") + gains.joinToString(" · ") { it.short.ifEmpty { if (it.kind == "xp") "${it.amount} xp" else crowns(it.amount) } })
        ArmyBuilder(c, catalog, s, plan, party, { party = it }, troops, left)
    }
}

@Composable
private fun Stars(n: Int) = Row { repeat(5) { Icon(if (it < n) Icons.Rounded.Star else Icons.Rounded.StarBorder, null, Modifier.size(18.dp), tint = if (it < n) Brand.Gold else Brand.GoldDark) } }

@Composable
private fun Foes(catalog: Catalog, plan: BattlePlan) {
    val (friends, rivals) = plan.foes.partition { it.team == plan.myTeam }
    listOf(rivals to tr("Contra", "Contra", "Against"), friends to tr("Do seu lado", "De tu lado", "On your side")).forEach { (sides, title) ->
        if (sides.isEmpty()) return@forEach
        Text(title, style = MaterialTheme.typography.titleSmall)
        sides.forEach { f ->
            Row(verticalAlignment = Alignment.CenterVertically) {
                RaceImage(catalog, raceLetter(f.race), 46.dp, border = TeamColors[f.seat % TeamColors.size])
                Spacer(Modifier.width(12.dp))
                Column(Modifier.weight(1f)) {
                    Text(raceName(catalog, f.race), style = MaterialTheme.typography.titleSmall)
                    Muted(
                        if (f.noHero) tr("sem herói", "sin héroe", "no hero")
                        else f.heroName.ifEmpty { tr("herói", "héroe", "hero") } + " · " + tr("nível ${f.heroLevel}", "nivel ${f.heroLevel}", "level ${f.heroLevel}"),
                    )
                }
            }
        }
    }
}

@Composable
private fun ArmyBuilder(c: Campaign, catalog: Catalog, s: CampaignState, plan: BattlePlan, party: Set<Int>, onParty: (Set<Int>) -> Unit, troops: MutableMap<String, Int>, left: Int) {
    SectionTitle(tr("Seu exército", "Tu ejército", "Your army"))
    if (!plan.army) {
        Muted(tr("Nesta batalha o herói conta só com o que já está no mapa.", "En esta batalla el héroe solo cuenta con lo que ya está en el mapa.", "In this battle the hero relies only on what is already on the map."))
        if (s.bands.isNotEmpty()) Muted(tr("Os mercenários contratados também vão.", "Los mercenarios contratados también van.", "The hired mercenaries come too."))
        return
    }
    Row(verticalAlignment = Alignment.CenterVertically) {
        Text(tr("Restam ${points(left)} de ${plan.points}", "Quedan ${points(left)} de ${plan.points}", "${points(left)} left of ${plan.points}"), Modifier.weight(1f), style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.primary)
        if (troops.isNotEmpty() || party.isNotEmpty()) OutlineButton(tr("Limpar", "Limpiar", "Clear"), { troops.clear(); onParty(emptySet()) })
    }
    if (left > 0) Muted(tr("O que sobrar vira tropas sorteadas da sua raça.", "Lo que sobre se convierte en tropas al azar de tu raza.", "Whatever is left becomes random troops of your race."))
    s.retinue.forEachIndexed { i, u ->
        val on = i in party
        val can = on || c.points(u.code) <= left
        fun flip() { if (can) onParty(if (on) party - i else party + i) }
        Row(Modifier.fillMaxWidth().clickable { flip() }, verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) { SoldierRow(c, catalog, u) { Checkbox(on, { flip() }, enabled = can) } }
        }
    }
    s.bands.mapNotNull { c.data.bands[it] }.forEach { b -> BandRow(catalog, b) }
    c.menu(s).forEach { u ->
        val n = troops[u.code] ?: 0
        Row(verticalAlignment = Alignment.CenterVertically) {
            Framed(catalog.unitImage(u.code), 46.dp)
            Spacer(Modifier.width(12.dp))
            Column(Modifier.weight(1f)) {
                Text(unitName(catalog, u.code), style = MaterialTheme.typography.titleSmall)
                Muted(points(u.points))
            }
            Stepper(n, 0..n + (if (u.points <= left) 1 else 0)) { if (it == 0) troops.remove(u.code) else troops[u.code] = it }
        }
    }
}

// ---- relato

@Composable
private fun OutcomeDialog(c: Campaign, catalog: Catalog, o: Outcome, close: () -> Unit) {
    Sheet(close, footer = { GoldButton(tr("Seguir", "Seguir", "Go on"), close, Modifier.fillMaxWidth()) }) {
        val won = o.won
        CardHeader(
            when (won) { true -> Icons.Rounded.EmojiEvents; false -> Icons.Rounded.HeartBroken; null -> o.deed?.kind?.icon() ?: Icons.Rounded.EmojiEvents },
            when (won) { true -> tr("Vitória", "Victoria", "Victory"); false -> tr("Derrota", "Derrota", "Defeat"); null -> o.deed?.name.orEmpty() },
            if (won != null) o.deed?.name else null, if (won == false) Brand.Red else Brand.Gold,
        )
        o.note?.paragraphs?.forEach { Text(it, style = MaterialTheme.typography.bodyLarge) }
        o.prizes.forEach { p ->
            val item = if (p.kind == "item") c.data.items[p.amount] else null
            if (item != null) ItemHeader(catalog, item)
            if (p.text.isNotEmpty()) Text(p.text, style = MaterialTheme.typography.bodyLarge, color = MaterialTheme.colorScheme.primary)
            if (p.kind == "bonus") c.data.blessings[p.amount]?.let { Muted(powersText(catalog, listOf(it.power)).ifEmpty { it.description }) }
        }
        if (o.levels > 0) Text(tr("O herói chegou ao nível ${o.state.hero.level}! Gaste os pontos na aba Herói.", "¡El héroe alcanzó el nivel ${o.state.hero.level}! Gasta los puntos en la pestaña Héroe.", "The hero reached level ${o.state.hero.level}! Spend the points on the Hero tab."), style = MaterialTheme.typography.titleSmall)
        o.shifts.forEach { (race, by) ->
            Row(verticalAlignment = Alignment.CenterVertically) {
                RaceImage(catalog, raceLetter(race), 36.dp)
                Spacer(Modifier.width(10.dp))
                Text(raceName(catalog, race), Modifier.weight(1f), style = MaterialTheme.typography.titleSmall)
                Text(if (by > 0) "+$by" else "$by", style = MaterialTheme.typography.titleSmall, color = if (by > 0) Brand.Green else Brand.Red)
            }
        }
        if (o.fallen.isNotEmpty()) Muted(tr("Caíram em combate: ", "Cayeron en combate: ", "Fallen in battle: ") + o.fallen.joinToString { soldierName(catalog, it) })
        if (o.state.veterans.isNotEmpty() && o.state.retinue.size < Campaign.RETINUE) Muted(tr("Há veteranos que podem entrar no séquito: veja a aba Séquito antes de viajar.", "Hay veteranos que pueden entrar en el séquito: mira la pestaña Séquito antes de viajar.", "Some veterans can join your retinue: see the Retinue tab before travelling."))
    }
}

/** Os episódios: o texto da cena no ritmo da narração, sobre a pintura do jogo. */
@Composable
private fun EpisodeDialog(catalog: Catalog, e: Episode, close: () -> Unit) {
    var line by remember(e) { mutableIntStateOf(0) }
    LaunchedEffect(e) {
        delay(e.delay.toLong())
        e.lines.forEachIndexed { i, (_, time) ->
            if (i > line) line = i
            delay(time.toLong())
        }
    }
    Dialog(close, DialogProperties(usePlatformDefaultWidth = false)) {
        Box(Modifier.fillMaxSize().background(Color.Black).clickable { if (line < e.lines.size - 1) line++ else close() }) {
            val art = rememberImage(catalog.campaignArt("worldmap"))
            if (art != null) Image(art, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop, alpha = 0.28f)
            Column(Modifier.align(Alignment.Center).widthIn(max = 720.dp).padding(28.dp), verticalArrangement = Arrangement.spacedBy(18.dp)) {
                e.lines.take(line + 1).takeLast(3).forEachIndexed { i, (text, _) ->
                    val last = i == minOf(line, 2)
                    Text(text, style = MaterialTheme.typography.headlineSmall, textAlign = TextAlign.Center, modifier = Modifier.fillMaxWidth(), color = if (last) Brand.GoldLight else Brand.GoldLight.copy(alpha = 0.4f))
                }
            }
            OutlineButton(if (line < e.lines.size - 1) tr("Pular", "Saltar", "Skip") else tr("Seguir", "Seguir", "Go on"), close, Modifier.align(Alignment.BottomCenter).padding(24.dp), onDark = true)
        }
    }
}
