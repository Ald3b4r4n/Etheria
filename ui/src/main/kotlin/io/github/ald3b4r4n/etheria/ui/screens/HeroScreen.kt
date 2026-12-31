package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.AutoFixHigh
import androidx.compose.material3.FilledIconButton
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.campaign.Item
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.components.RaceImage
import io.github.ald3b4r4n.etheria.ui.components.ConfirmDialog
import io.github.ald3b4r4n.etheria.ui.components.DangerButton
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.GoldButton
import io.github.ald3b4r4n.etheria.ui.components.LocalRemade
import io.github.ald3b4r4n.etheria.ui.theme.Brand
import io.github.ald3b4r4n.etheria.ui.components.GoldProgressBar
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle

@Composable
fun HeroScreen(state: AppState, wide: Boolean) {
    val hero by state.hero.collectAsState()
    val data by state.platform.dataState.collectAsState()
    val battle by state.battle.collectAsState()
    val catalog = (data as? DataState.Ready)?.catalog
    val race = battle.seats.first().race.ifEmpty { "H" } // o retrato acompanha a raça escolhida na batalha
    val config by state.config.collectAsState()
    var confirm by remember { mutableStateOf(false) }
    if (!hero.exists) {
        NewHero(state, catalog, race, wide)
        return
    }

    // O campo pode ficar vazio enquanto se digita; o herói mantém o último nome.
    var name by remember { mutableStateOf(hero.name) }
    Page {
        SectionTitle(tr("Seu herói", "Tu héroe", "Your hero"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            Row(Modifier.padding(18.dp), verticalAlignment = Alignment.CenterVertically) {
                HeroFace(catalog, race, hero.portrait, if (wide) 148.dp else 108.dp)
                Spacer(Modifier.width(18.dp))
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    OutlinedTextField(
                        name, { v ->
                            name = heroName(v)
                            if (name.isNotBlank()) state.updateHero { it.copy(name = name) }
                        }, Modifier.fillMaxWidth(),
                        singleLine = true, shape = CutCornerShape(6.dp), label = { Text(tr("Nome", "Nombre", "Name")) },
                    )
                    Row {
                        Text(tr("Nível ${hero.level}", "Nivel ${hero.level}", "Level ${hero.level}"), Modifier.weight(1f), style = MaterialTheme.typography.titleMedium)
                        Muted("${hero.xp} / ${hero.nextXp} xp")
                    }
                    GoldProgressBar(hero.progress)
                    Muted(tr("${hero.wins} vitórias · ${hero.losses} derrotas", "${hero.wins} victorias · ${hero.losses} derrotas", "${hero.wins} wins · ${hero.losses} losses"))
                    PortraitButton(catalog, race, hero.portrait) { n -> state.updateHero { it.copy(portrait = n) } }
                }
            }
        }
        HeroChoice(state, catalog, race, wide)
        SectionTitle(if (hero.points > 0) tr("Atributos: ${hero.points} pontos para gastar", "Atributos: ${hero.points} puntos para gastar", "Attributes: ${hero.points} points to spend") else tr("Atributos", "Atributos", "Attributes"))
        AttributesCard(hero) { i -> state.updateHero { it.spend(i) } }
        HeroPack(state, catalog, hero)
        if (config["ui.cheats"] != "0") HeroCheats(hero, state::updateHero)
        HeroLook(state, catalog, race)
        Text(
            tr("O herói ganha experiência nas batalhas e guarda o nível para as próximas, com qualquer raça. Se ele cair, a base o revive.", "El héroe gana experiencia en las batallas y conserva el nivel para las siguientes, con cualquier raza. Si cae, la base lo revive.", "The hero gains experience in battle and keeps the level for the next ones, with any race. If the hero falls, your base brings them back."),
            style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        DangerButton(tr("Excluir este herói e criar outro", "Eliminar este héroe y crear otro", "Delete this hero and create another"), { confirm = true })
        Spacer(Modifier.height(8.dp))
    }
    if (confirm) {
        ConfirmDialog(
            tr("Excluir ${hero.name}?", "¿Eliminar a ${hero.name}?", "Delete ${hero.name}?"),
            tr("Nível, experiência, atributos e vitórias somem para sempre. Os heróis das campanhas não mudam.", "El nivel, la experiencia, los atributos y las victorias desaparecen para siempre. Los héroes de las campañas no cambian.", "Level, experience, attributes and wins will be gone for good. Campaign heroes do not change."),
            tr("Excluir", "Eliminar", "Delete"), { confirm = false },
        ) { state.deleteHero() }
    }
}

/** O que ele trouxe das partidas rápidas. Vestir e largar é lá dentro, no painel do herói. */
@Composable
private fun HeroPack(state: AppState, catalog: Catalog?, hero: Hero) {
    val rules by state.campaign.rules.collectAsState()
    val known = rules?.data?.items ?: return
    var looking by remember { mutableStateOf<Item?>(null) }
    val worn = hero.pack.worn.mapNotNull { known[it] }
    val bag = hero.pack.bag.mapNotNull { known[it] }
    SectionTitle(tr("Itens", "Objetos", "Items"))
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            if (catalog != null) for ((title, items) in listOf(tr("Em uso", "En uso", "Worn") to worn, tr("Mochila", "Mochila", "Pack") to bag)) if (items.isNotEmpty()) {
                Text(title, style = MaterialTheme.typography.titleSmall)
                ItemRow(catalog, items) { looking = it }
            }
            Muted(potionsText(hero.pack))
            Muted(
                if (worn.isEmpty() && bag.isEmpty()) tr("Baús, missões e lojas das batalhas dão itens, que ficam com ele de uma partida para a outra.", "Los cofres, las misiones y las tiendas de las batallas dan objetos, que conserva de una partida a otra.", "Chests, quests and shops in battle give items, which the hero keeps from one game to the next.")
                else tr("Para trocar o que ele usa, abra a mochila durante a batalha.", "Para cambiar lo que usa, abre la mochila durante la batalla.", "To change what the hero wears, open the bag during a battle."),
            )
        }
    }
    if (catalog != null) looking?.let { ItemDialog(catalog, it, { looking = null }) }
}

/** As trapaças do herói das partidas rápidas, fechadas até o jogador pedir. */
@Composable
private fun HeroCheats(hero: Hero, onChange: ((Hero) -> Hero) -> Unit) {
    var open by rememberSaveable { mutableStateOf(false) }
    OutlineButton(
        if (open) tr("Fechar as trapaças", "Cerrar los trucos", "Close the cheats") else tr("Trapaças: nível, atributos e magias", "Trucos: nivel, atributos y hechizos", "Cheats: level, attributes and spells"),
        { open = !open }, icon = Icons.Rounded.AutoFixHigh,
    )
    if (!open) return
    HeroDials(hero, onChange)
    SpellCheats(hero, onChange)
}

/** Quem luta na próxima partida rápida: um herói por raça. */
@Composable
private fun HeroChoice(state: AppState, catalog: Catalog?, race: String, wide: Boolean) {
    SectionTitle(tr("Escolha o herói", "Elige el héroe", "Choose the hero"))
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(14.dp), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(12.dp)) {
            RaceGrid(catalog, race, wide, heroRaces(catalog)) { state.chooseRace(it) }
            Muted(tr("A raça vale para a próxima batalha rápida.", "La raza vale para la próxima batalla rápida.", "The race applies to your next quick battle."))
        }
    }
}

/** Os mesmos heróis, com a arte do aplicativo ou a da cópia do jogador. */
@Composable
private fun HeroLook(state: AppState, catalog: Catalog?, race: String) {
    SectionTitle(tr("Aparência dos heróis", "Aspecto de los héroes", "Look of the heroes"))
    EtheriaCard(Modifier.fillMaxWidth()) {
        Row(Modifier.padding(18.dp), horizontalArrangement = Arrangement.spacedBy(18.dp), verticalAlignment = Alignment.CenterVertically) {
            for ((value, label) in listOf("remade" to tr("Recriados", "Recreados", "Remade"), "original" to tr("Originais", "Originales", "Original"))) {
                val on = LocalRemade.current == (value == "remade")
                Column(Modifier.clickable { state.setConfig("video.heroes", value) }, horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    CompositionLocalProvider(LocalRemade provides (value == "remade")) { RaceImage(catalog, race, 96.dp, border = if (on) Brand.GoldLight else Brand.GoldDark) }
                    Text(label, style = MaterialTheme.typography.labelLarge, color = if (on) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurfaceVariant)
                }
            }
            Muted(tr("Vale para os retratos e para os bonecos na batalha.", "Vale para los retratos y para los personajes en la batalla.", "Applies to the portraits and to the figures in battle."), Modifier.weight(1f))
        }
    }
}

fun heroName(v: String) = v.filter { it >= ' ' && it != '=' }.take(24)

@Composable
private fun AttributesCard(hero: Hero, onSpend: (Int) -> Unit) {
    val names = listOf(
        tr("Força", "Fuerza", "Strength") to tr("vida e dano", "vida y daño", "life and damage"),
        tr("Destreza", "Destreza", "Dexterity") to tr("combate e velocidade", "combate y velocidad", "combat and speed"),
        tr("Inteligência", "Inteligencia", "Intelligence") to tr("mana e poder das magias", "maná y poder de los hechizos", "mana and spell power"),
        tr("Carisma", "Carisma", "Charisma") to tr("exército, raio de comando e conversão", "ejército, radio de mando y conversión", "army, command radius and conversion"),
    )
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 10.dp)) {
            names.forEachIndexed { i, (name, what) ->
                Row(Modifier.fillMaxWidth().padding(horizontal = 18.dp, vertical = 7.dp), verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        Text(name, style = MaterialTheme.typography.titleMedium)
                        Muted(what)
                    }
                    Text("${hero.attributes[i]}", style = MaterialTheme.typography.headlineSmall, color = MaterialTheme.colorScheme.primary)
                    Spacer(Modifier.width(16.dp))
                    FilledIconButton({ onSpend(i) }, enabled = hero.points > 0, shape = CutCornerShape(6.dp)) { Icon(Icons.Rounded.Add, name) }
                }
            }
        }
    }
}

/** Criação do zero: nada é gravado até confirmar. */
@Composable
private fun NewHero(state: AppState, catalog: Catalog?, race: String, wide: Boolean) {
    var draft by remember { mutableStateOf(Hero(points = Hero.START_POINTS)) }
    Page {
        SectionTitle(tr("Criar um herói", "Crear un héroe", "Create a hero"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            Row(Modifier.padding(18.dp), verticalAlignment = Alignment.CenterVertically) {
                HeroFace(catalog, race, draft.portrait, if (wide) 148.dp else 108.dp)
                Spacer(Modifier.width(18.dp))
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    OutlinedTextField(
                        draft.name, { draft = draft.copy(name = heroName(it)) }, Modifier.fillMaxWidth(),
                        singleLine = true, shape = CutCornerShape(6.dp), label = { Text(tr("Nome", "Nombre", "Name")) },
                    )
                    Muted(tr("Ele luta nas partidas rápidas, com a raça que você escolher em cada uma.", "Lucha en las partidas rápidas, con la raza que elijas en cada una.", "This hero fights in quick battles, with whichever race you pick for each one."))
                    PortraitButton(catalog, race, draft.portrait) { draft = draft.copy(portrait = it) }
                }
            }
        }
        HeroChoice(state, catalog, race, wide)
        SectionTitle(tr("Atributos: ${draft.points} pontos para gastar", "Atributos: ${draft.points} puntos para gastar", "Attributes: ${draft.points} points to spend"))
        AttributesCard(draft) { draft = draft.spend(it) }
        Row(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalAlignment = Alignment.CenterVertically) {
            GoldButton(tr("Criar herói", "Crear héroe", "Create hero"), { state.updateHero { draft.copy(name = draft.name.trim().ifEmpty { tr("Herói", "Héroe", "Hero") }) } }, icon = Icons.Rounded.Add)
            if (draft.points < Hero.START_POINTS) OutlineButton(tr("Refazer os pontos", "Rehacer los puntos", "Reset points"), { draft = Hero(name = draft.name, points = Hero.START_POINTS, portrait = draft.portrait) })
        }
        Spacer(Modifier.height(8.dp))
    }
}
