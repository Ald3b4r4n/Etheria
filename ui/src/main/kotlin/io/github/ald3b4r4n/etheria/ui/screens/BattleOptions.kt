package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Ban
import io.github.ald3b4r4n.etheria.core.Battle
import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.RandomMap
import io.github.ald3b4r4n.etheria.core.Rules
import io.github.ald3b4r4n.etheria.core.Victory
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.components.ChoiceChips
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.PickRow
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import io.github.ald3b4r4n.etheria.ui.components.SliderRow
import io.github.ald3b4r4n.etheria.ui.components.SwitchRow
import io.github.ald3b4r4n.etheria.ui.components.ToggleChips
import kotlin.math.roundToInt

/** Os montantes de recursos com que uma batalha começa. */
fun startingResources() = listOf(250 to tr("Poucos", "Pocos", "Low"), 500 to tr("Normais", "Normales", "Normal"), 1000 to tr("Muitos", "Muchos", "High"), 3000 to tr("De sobra", "De sobra", "Plenty"))

/** Do que o mapa sorteado é feito; as torres do começo são da partida, não do mapa. */
@Composable
fun RandomMapCard(battle: Battle, towers: Boolean = true, change: ((Battle) -> Battle) -> Unit) {
    val r = battle.random
    fun set(f: (RandomMap) -> RandomMap) = change { it.copy(random = f(it.random)) }
    val any = RandomMap.ANY to tr("À sorte", "Al azar", "Any")
    val few = listOf(tr("Nenhum", "Ninguno", "None"), tr("Poucos", "Pocos", "Few"), tr("Alguns", "Algunos", "Some"), tr("Muitos", "Muchos", "Many")) // lugares
    val fewer = listOf(tr("Nenhuma", "Ninguna", "None"), tr("Poucas", "Pocas", "Few"), tr("Algumas", "Algunas", "Some"), tr("Muitas", "Muchas", "Many")) // minas e feras
    fun amounts(names: List<String>) = listOf(any) + names.mapIndexed { i, n -> i to n }
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 8.dp)) {
            PickRow(tr("Tamanho", "Tamaño", "Size"), null, amounts(listOf(tr("Pequeno", "Pequeño", "Small"), tr("Médio", "Mediano", "Medium"), tr("Grande", "Grande", "Large"), tr("Enorme", "Enorme", "Huge"))), r.size) { v -> set { it.copy(size = v) } }
            PickRow(tr("Terreno", "Terreno", "Terrain"), null, amounts(terrains()), r.terrain) { v -> set { it.copy(terrain = v) } }
            PickRow(tr("Minas espalhadas", "Minas repartidas", "Scattered mines"), null, amounts(fewer.drop(1)), r.resources) { v -> set { it.copy(resources = v) } }
            PickRow(tr("Templos", "Templos", "Temples"), tr("Convertidos, treinam aliados poderosos", "Convertidos, entrenan aliados poderosos", "Once converted, they train powerful allies"), amounts(List(5) { "$it" }), r.temples) { v -> set { it.copy(temples = v) } }
            PickRow(tr("Feras", "Fieras", "Wild animals"), null, amounts(fewer), r.animals) { v -> set { it.copy(animals = v) } }
            PickRow(tr("Lugares", "Lugares", "Places"), tr("Santuários, mausoléus, lojas e covis", "Santuarios, mausoleos, tiendas y guaridas", "Shrines, mausoleums, shops and lairs"), amounts(few), r.places) { v -> set { it.copy(places = v) } }
            if (!towers) return@Column
            SwitchRow(tr("Torres no começo", "Torres al inicio", "Starting towers"), tr("Cada castelo já nasce com torres em volta", "Cada castillo empieza con torres alrededor", "Each keep starts with towers around it"), r.towers) { v -> set { it.copy(towers = v) } }
            if (r.towers) SwitchRow(tr("Torres do começo reforçadas", "Torres iniciales reforzadas", "Tough starting towers"), null, r.toughStart) { v -> set { it.copy(toughStart = v) } }
        }
    }
}

/** Os dez terrenos, na ordem do motor. */
private fun terrains() = listOf(
    tr("Pradarias", "Praderas", "Grasslands"), tr("Planícies", "Llanuras", "Plains"), tr("Terras altas", "Tierras altas", "Highlands"), tr("Deserto", "Desierto", "Desert"), tr("Lava", "Lava", "Lava"),
    tr("Terras ermas", "Tierras yermas", "Outlands"), tr("Cavernas", "Cavernas", "Caverns"), tr("Neve", "Nieve", "Snow"), tr("Pântanos", "Pantanos", "Wetlands"), tr("Selva", "Selva", "Jungle"),
)

/** Tudo que se escolhe antes da batalha, além do mapa e de quem luta. O desafio esconde o que ele mesmo decide; [online] deixa de fora o que é de um jogador só. */
@Composable
fun BattleOptions(battle: Battle, hero: Hero, online: Boolean = false, change: ((Battle) -> Battle) -> Unit) {
    val r = if (online) battle.rules.copy(greatest = false) else battle.rules
    fun set(f: (Rules) -> Rules) = change { it.copy(rules = f(it.rules)) }
    val pitched = r.victory == Victory.PITCHED

    SectionTitle(tr("Objetivo", "Objetivo", "Goal"))
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 8.dp)) {
            PickRow(tr("Como vencer", "Cómo ganar", "How to win"), r.victory.hint, Victory.entries.map { it to it.label }, r.victory) { v -> set { it.copy(victory = v) } }
            if (r.victory == Victory.HORDE && online) Muted(tr("A horda é quem estiver no primeiro lugar da mesa.", "La horda es quien ocupe el primer lugar de la mesa.", "The horde is whoever sits in the first seat."), Modifier.padding(horizontal = 18.dp))
            else if (r.victory == Victory.HORDE) ChoiceChips(null, listOf(true to tr("Eu sou a horda", "Yo soy la horda", "I am the horde"), false to tr("Luto contra ela", "Lucho contra ella", "I fight against it")), r.horde) { v -> set { it.copy(horde = v) } }
            if (r.victory == Victory.MERCHANTS) ChoiceChips(tr("Meta de cada recurso", "Meta de cada recurso", "Target of each resource"), Rules.TARGETS.map { it to "$it" }, r.target) { v -> set { it.copy(target = v) } }
            if (!online) SwitchRow(
                tr("Eu sou o maior!", "¡Soy el mejor!", "I am the greatest!"),
                tr("Adversários imperadores com heróis no nível ${Hero.MAX_LEVEL}, sem missões, muros nem mapa revelado. Vencer dá ${Rules.PRIZE} de experiência a mais.", "Rivales emperadores con héroes de nivel ${Hero.MAX_LEVEL}, sin misiones, muros ni mapa revelado. Ganar da ${Rules.PRIZE} de experiencia extra.", "Emperor opponents with level ${Hero.MAX_LEVEL} heroes, no quests, walls or explored map. Winning gives ${Rules.PRIZE} extra experience."),
                r.greatest,
            ) { v -> set { it.copy(greatest = v) } }
        }
    }

    SectionTitle(tr("Começo", "Inicio", "Start"))
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 8.dp)) {
            ChoiceChips(tr("Recursos no começo", "Recursos al inicio", "Starting resources"), startingResources(), battle.resources) { v -> change { it.copy(resources = v) } }
            val least = if (r.maxKeep == 0 && !r.victory.needsKeep) Rules.FEW.toFloat() else 0f
            if (!r.greatest && !pitched) SliderRow(
                tr("Tropas no começo", "Tropas al inicio", "Starting troops"), r.points.toFloat().coerceAtLeast(least), least..50f,
                { v -> v.roundToInt().let { if (it == 0) tr("nenhuma", "ninguna", "none") else tr("$it pontos", "$it puntos", "$it points") } },
            ) { v -> set { it.copy(points = v.roundToInt()) } }
            if (r.victory != Victory.ASSASSINS) SwitchRow(tr("Heróis", "Héroes", "Heroes"), tr("Cada lado começa com o seu herói", "Cada bando empieza con su héroe", "Each side starts with its hero"), battle.heroes) { v -> change { it.copy(heroes = v) } }
            if (battle.heroes || r.victory == Victory.ASSASSINS) {
                SwitchRow(
                    tr("Herói emprestado", "Héroe prestado", "Borrowed hero"),
                    if (online) tr("Todos com heróis do mesmo nível, só para esta batalha", "Todos con héroes del mismo nivel, solo para esta batalla", "Everyone gets a hero of the same level, for this battle only")
                    else tr("Só para esta batalha, no nível que quiser; o seu, do nível ${hero.level}, não muda", "Solo para esta batalla, al nivel que quieras; el tuyo, de nivel ${hero.level}, no cambia", "For this battle only, at any level you like; your own, level ${hero.level}, does not change"),
                    r.guest > 0,
                ) { v -> set { it.copy(guest = if (v) 10 else 0) } }
                if (r.guest > 0) SliderRow(tr("Nível do herói emprestado", "Nivel del héroe prestado", "Borrowed hero's level"), r.guest.toFloat(), Rules.GUESTS.first.toFloat()..Rules.GUESTS.last.toFloat(), { "${it.roundToInt()}" }) { v -> set { it.copy(guest = v.roundToInt()) } }
            }
        }
    }

    SectionTitle(tr("Regras", "Reglas", "Rules"))
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 8.dp)) {
            if (!r.greatest) {
                SwitchRow(tr("Mapa revelado", "Mapa revelado", "Explored map"), tr("O terreno já aparece; o inimigo continua escondido", "El terreno ya se ve; el enemigo sigue oculto", "The terrain is visible; the enemy stays hidden"), battle.explored) { v -> change { it.copy(explored = v) } }
                SwitchRow(tr("Névoa de guerra", "Niebla de guerra", "Fog of war"), tr("Desligada, você vê todo mundo o tempo todo", "Apagada, ves a todos todo el tiempo", "When off, you see everyone all the time"), r.fog) { v -> set { it.copy(fog = v) } }
                SwitchRow(tr("Missões", "Misiones", "Quests"), tr("Santuários e mausoléus oferecem tarefas com recompensa", "Los santuarios y mausoleos ofrecen tareas con recompensa", "Shrines and mausoleums offer tasks with a reward"), r.quests) { v -> set { it.copy(quests = v) } }
            }
            SwitchRow(tr("Baús", "Cofres", "Chests"), tr("Espalhados pelo mapa, com poções e itens para o herói", "Repartidos por el mapa, con pociones y objetos para el héroe", "Scattered around the map, with potions and items for the hero"), r.chests) { v -> set { it.copy(chests = v) } }
            SwitchRow(tr("Tempo que muda", "Clima cambiante", "Changing weather"), tr("Dia e noite, chuva e sol se alternam durante a batalha", "Día y noche, lluvia y sol se alternan durante la batalla", "Day and night, rain and sun take turns during the battle"), r.weather) { v -> set { it.copy(weather = v) } }
            SwitchRow(tr("O computador se rende", "El ordenador se rinde", "The computer surrenders"), tr("Ele desiste quando não tem mais como vencer", "Abandona cuando ya no puede ganar", "It gives up when it can no longer win"), r.aiQuits) { v -> set { it.copy(aiQuits = v) } }
            if (!pitched) {
                val lowest = if (r.victory == Victory.KING) 2 else if (r.victory.needsKeep) 1 else 0
                if (!r.greatest) ChoiceChips(tr("Nível mais alto do castelo", "Nivel más alto del castillo", "Highest keep level"), (lowest..5).map { it to if (it == 0) tr("Sem castelo", "Sin castillo", "No keep") else "$it" }, maxOf(lowest, r.maxKeep)) { v -> set { it.copy(maxKeep = v) } }
                SwitchRow(tr("Torres reforçadas", "Torres reforzadas", "Tough towers"), tr("Todas as torres aguentam e batem mais", "Todas las torres aguantan y pegan más", "Every tower lasts longer and hits harder"), r.toughTowers) { v -> set { it.copy(toughTowers = v) } }
            }
            ToggleChips(tr("Proibir", "Prohibir", "Forbid"), Ban.entries.filter { !r.greatest || it != Ban.WALLS }.map { it to it.label }, r.bans) { b -> set { it.copy(bans = if (b in it.bans) it.bans - b else it.bans + b) } }
        }
    }
    Spacer(Modifier.height(4.dp))
}

/** As regras de uma batalha em poucas linhas, para quem não as escolhe: o objetivo e o que foge do costume. */
fun rulesText(battle: Battle): List<String> {
    val r = battle.rules.copy(greatest = false).effective()
    return buildList {
        add("${r.victory.label}: ${r.victory.hint}")
        if (r.victory == Victory.MERCHANTS) add(tr("Meta: ${r.target} de cada recurso", "Meta: ${r.target} de cada recurso", "Target: ${r.target} of each resource"))
        startingResources().firstOrNull { it.first == battle.resources }?.let { add(tr("Recursos no começo: ${it.second.lowercase()}", "Recursos al inicio: ${it.second.lowercase()}", "Starting resources: ${it.second.lowercase()}")) }
        if (r.points > 0) add(tr("${r.points} pontos de tropas para cada lado no começo", "${r.points} puntos de tropas por bando al inicio", "${r.points} points of troops for each side at the start"))
        if (!battle.heroes && r.victory != Victory.ASSASSINS) add(tr("Sem heróis", "Sin héroes", "No heroes"))
        else if (r.guest > 0) add(tr("Heróis emprestados, todos do nível ${r.guest}", "Héroes prestados, todos de nivel ${r.guest}", "Borrowed heroes, all at level ${r.guest}"))
        if (battle.explored) add(tr("Mapa revelado", "Mapa revelado", "Explored map"))
        if (!r.fog) add(tr("Sem névoa de guerra", "Sin niebla de guerra", "No fog of war"))
        if (!r.quests) add(tr("Sem missões", "Sin misiones", "No quests"))
        if (!r.chests) add(tr("Sem baús", "Sin cofres", "No chests"))
        if (r.weather) add(tr("Tempo que muda", "Clima cambiante", "Changing weather"))
        if (r.victory != Victory.PITCHED && r.maxKeep < 5) add(if (r.maxKeep == 0) tr("Sem castelo", "Sin castillo", "No keep") else tr("Castelo até o nível ${r.maxKeep}", "Castillo hasta el nivel ${r.maxKeep}", "Keeps up to level ${r.maxKeep}"))
        if (r.toughTowers) add(tr("Torres reforçadas", "Torres reforzadas", "Tough towers"))
        if (r.bans.isNotEmpty()) add(tr("Proibidos: ", "Prohibidos: ", "Forbidden: ") + r.bans.joinToString(", ") { it.label.lowercase() })
    }
}
