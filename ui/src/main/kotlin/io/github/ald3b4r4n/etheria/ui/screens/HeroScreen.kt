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
import io.github.ald3b4r4n.etheria.core.HeroBook
import io.github.ald3b4r4n.etheria.core.campaign.Item
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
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
    val army = battle.seats.first().race.ifEmpty { "H" }
    val race = hero.race.ifEmpty { army } // um herói de antes das classes mostrava a raça da batalha
    val config by state.config.collectAsState()
    var confirm by remember { mutableStateOf(false) }
    var recasting by remember { mutableStateOf(false) }
    if (!hero.exists) {
        NewHero(state, catalog, army, wide)
        return
    }

    // O campo pode ficar vazio enquanto se digita; o herói mantém o último nome.
    var name by remember { mutableStateOf(hero.name) }
    Page {
        if (hero.cls.isEmpty()) EtheriaCard(Modifier.fillMaxWidth(), highlight = true) {
            Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                CardHeader(
                    Icons.Rounded.AutoFixHigh, tr("${hero.name} precisa de uma classe", "${hero.name} necesita una clase", "${hero.name} needs a class"),
                    tr(
                        "Agora os heróis têm raça, classe e habilidades, como no jogo original. Ele guarda o nível, os itens e as vitórias; os pontos voltam para você distribuir.",
                        "Ahora los héroes tienen raza, clase y habilidades, como en el juego original. Conserva el nivel, los objetos y las victorias; los puntos vuelven para que los repartas.",
                        "Heroes now have a race, a class and skills, as in the original game. The level, items and wins stay; the points come back for you to spend.",
                    ),
                )
                GoldButton(tr("Escolher raça e classe", "Elegir raza y clase", "Choose race and class"), { recasting = true }, icon = Icons.Rounded.AutoFixHigh)
            }
        }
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
                    if (hero.cls.isNotEmpty()) Text(callingText(catalog, hero), style = MaterialTheme.typography.titleSmall, color = MaterialTheme.colorScheme.primary)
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
        if (hero.cls.isNotEmpty()) {
            HeroGrowth(catalog, hero, state::updateHero)
            OutlineButton(tr("Mudar a raça ou a classe", "Cambiar la raza o la clase", "Change race or class"), { recasting = true }, icon = Icons.Rounded.AutoFixHigh)
        }
        HeroPack(state, catalog, hero)
        if (config["ui.cheats"] != "0" && hero.cls.isNotEmpty()) HeroCheats(catalog, hero, state::updateHero)
        HeroLook(state, catalog, race)
        Text(
            tr("O herói ganha experiência nas batalhas e guarda o nível para as próximas, no comando de qualquer raça. Se ele cair, a base o revive.", "El héroe gana experiencia en las batallas y conserva el nivel para las siguientes, al mando de cualquier raza. Si cae, la base lo revive.", "The hero gains experience in battle and keeps the level for the next ones, leading any race. If the hero falls, your base brings them back."),
            style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        DangerButton(tr("Excluir este herói e criar outro", "Eliminar este héroe y crear otro", "Delete this hero and create another"), { confirm = true })
        Spacer(Modifier.height(8.dp))
    }
    if (recasting) CallingDialog(catalog, hero, race, freeRace = true, wide, { recasting = false }) { r, c ->
        state.updateHero { it.recast(r, c) }
        state.chooseRace(r)
        recasting = false
    }
    if (confirm) {
        ConfirmDialog(
            tr("Excluir ${hero.name}?", "¿Eliminar a ${hero.name}?", "Delete ${hero.name}?"),
            tr("Nível, habilidades, itens e vitórias somem para sempre. Os heróis das campanhas não mudam.", "El nivel, las habilidades, los objetos y las victorias desaparecen para siempre. Los héroes de las campañas no cambian.", "Level, skills, items and wins will be gone for good. Campaign heroes do not change."),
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
private fun HeroCheats(catalog: Catalog?, hero: Hero, onChange: ((Hero) -> Hero) -> Unit) {
    var open by rememberSaveable { mutableStateOf(false) }
    OutlineButton(
        if (open) tr("Fechar as trapaças", "Cerrar los trucos", "Close the cheats") else tr("Trapaças: nível, atributos e habilidades", "Trucos: nivel, atributos y habilidades", "Cheats: level, attributes and skills"),
        { open = !open }, icon = Icons.Rounded.AutoFixHigh,
    )
    if (!open) return
    HeroDials(hero, onChange)
    SkillCheats(catalog, hero, onChange)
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

/** Criação do zero: nada é gravado até confirmar. */
@Composable
private fun NewHero(state: AppState, catalog: Catalog?, race: String, wide: Boolean) {
    var draft by remember { mutableStateOf(Hero.create("", race, HeroBook.FIRST)) }
    Page {
        SectionTitle(tr("Criar um herói", "Crear un héroe", "Create a hero"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            Row(Modifier.padding(18.dp), verticalAlignment = Alignment.CenterVertically) {
                HeroFace(catalog, draft.race, draft.portrait, if (wide) 148.dp else 108.dp)
                Spacer(Modifier.width(18.dp))
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    OutlinedTextField(
                        draft.name, { draft = draft.copy(name = heroName(it)) }, Modifier.fillMaxWidth(),
                        singleLine = true, shape = CutCornerShape(6.dp), label = { Text(tr("Nome", "Nombre", "Name")) },
                    )
                    Text(callingText(catalog, draft), style = MaterialTheme.typography.titleSmall, color = MaterialTheme.colorScheme.primary)
                    Muted(tr("Ele luta nas partidas rápidas e pode comandar o exército de qualquer raça.", "Lucha en las partidas rápidas y puede mandar el ejército de cualquier raza.", "This hero fights in quick battles and can lead the army of any race."))
                    PortraitButton(catalog, draft.race, draft.portrait) { draft = draft.copy(portrait = it) }
                }
            }
        }
        SectionTitle(tr("Raça", "Raza", "Race"))
        EtheriaCard(Modifier.fillMaxWidth()) { Column(Modifier.padding(14.dp)) { RaceGrid(catalog, draft.race, wide, heroRaces(catalog)) { draft = draft.recast(it, draft.cls) } } }
        ClassPicker(catalog, draft.race, draft.cls) { draft = draft.recast(draft.race, it) }
        HeroGrowth(catalog, draft) { change -> draft = change(draft) }
        Row(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalAlignment = Alignment.CenterVertically) {
            GoldButton(tr("Criar herói", "Crear héroe", "Create hero"), {
                state.updateHero { draft.copy(name = draft.name.trim().ifEmpty { tr("Herói", "Héroe", "Hero") }) }
                state.chooseRace(draft.race)
            }, icon = Icons.Rounded.Add)
            val fresh = draft.recast(draft.race, draft.cls)
            if (draft != fresh) OutlineButton(tr("Refazer os pontos", "Rehacer los puntos", "Reset points"), { draft = fresh })
        }
        Spacer(Modifier.height(8.dp))
    }
}
