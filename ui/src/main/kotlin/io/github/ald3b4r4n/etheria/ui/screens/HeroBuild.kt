package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.MenuBook
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.Check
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
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Calling
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.HeroBook
import io.github.ald3b4r4n.etheria.core.SkillSlot
import io.github.ald3b4r4n.etheria.core.raceTitle
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.components.ChoiceChips
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.FullDialog
import io.github.ald3b4r4n.etheria.ui.components.GoldButton
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle

// A raça, a classe, os atributos e as habilidades do herói: as mesmas peças na partida rápida e na campanha.

fun attributeNames() = listOf(tr("Força", "Fuerza", "Strength"), tr("Destreza", "Destreza", "Dexterity"), tr("Inteligência", "Inteligencia", "Intelligence"), tr("Carisma", "Carisma", "Charisma"))

private fun attributeHints() = listOf(
    tr("vida, dano e combate", "vida, daño y combate", "life, damage and combat"),
    tr("armadura, rapidez e conversão", "armadura, rapidez y conversión", "armour, speed and conversion"),
    tr("mana e chance das magias", "maná y acierto de los hechizos", "mana and spell chance"),
    tr("moral, raio de comando e preços", "moral, radio de mando y precios", "morale, command radius and prices"),
)

/** "Curandeiro · Altos Elfos". */
fun callingText(catalog: Catalog?, hero: Hero): String =
    listOfNotNull(hero.cls.takeIf { it.isNotEmpty() }?.let { catalog?.className(it) ?: it }, hero.race.takeIf { it.isNotEmpty() }?.let { raceTitle(it, catalog?.race(it)?.name.orEmpty()) }).joinToString(" · ")

/** Os pontos por gastar: atributos em cima, habilidades embaixo. */
@Composable
fun HeroGrowth(catalog: Catalog?, hero: Hero, onChange: ((Hero) -> Hero) -> Unit) {
    fun left(title: String, n: Int) = if (n > 0) tr("$title: $n para distribuir", "$title: $n por repartir", "$title: $n to spend") else title
    SectionTitle(left(tr("Atributos", "Atributos", "Attributes"), hero.points))
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 10.dp)) {
            attributeNames().forEachIndexed { i, name -> GrowthRow(name, attributeHints()[i], "${hero.attributes[i]}", hero.points > 0) { onChange { it.spend(i) } } }
        }
    }
    if (hero.cls.isEmpty()) return
    SectionTitle(left(tr("Habilidades", "Habilidades", "Skills"), hero.skillPoints))
    var school by remember { mutableIntStateOf(0) }
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 10.dp)) {
            for (s in hero.slots) {
                val shut = s.opens > hero.level
                GrowthRow(
                    catalog?.skillName(s.skill) ?: "#${s.skill}",
                    if (shut) tr("abre no nível ${s.opens}", "se abre en el nivel ${s.opens}", "opens at level ${s.opens}") else HeroBook.text(s.skill, s.points), "${s.points}", hero.canLearn(s), dim = shut,
                    onBook = if (s.skill in HeroBook.SCHOOLS && catalog != null) ({ school = s.skill }) else null,
                ) { onChange { it.learn(s.skill) } }
            }
        }
    }
    if (school > 0 && catalog != null) SchoolDialog(catalog, hero, school) { school = 0 }
}

@Composable
private fun GrowthRow(name: String, what: String, value: String, can: Boolean, dim: Boolean = false, onBook: (() -> Unit)? = null, onAdd: () -> Unit) {
    Row(Modifier.fillMaxWidth().padding(horizontal = 18.dp, vertical = 6.dp), verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f)) {
            Text(name, style = MaterialTheme.typography.titleMedium, color = if (dim) MaterialTheme.colorScheme.onSurfaceVariant else MaterialTheme.colorScheme.onSurface)
            Muted(what)
        }
        if (onBook != null) IconButton(onBook) { Icon(Icons.AutoMirrored.Rounded.MenuBook, tr("As magias desta escola", "Los hechizos de esta escuela", "This school's spells"), tint = MaterialTheme.colorScheme.primary) }
        Text(value, style = MaterialTheme.typography.headlineSmall, color = if (dim) MaterialTheme.colorScheme.onSurfaceVariant else MaterialTheme.colorScheme.primary)
        Spacer(Modifier.width(14.dp))
        FilledIconButton(onAdd, enabled = can, shape = CutCornerShape(6.dp)) { Icon(Icons.Rounded.Add, name) }
    }
}

/** As dez magias de uma escola e com quantos pontos cada uma se aprende. */
@Composable
private fun SchoolDialog(catalog: Catalog, hero: Hero, school: Int, onDismiss: () -> Unit) {
    val points = hero.skills[school] ?: 0
    FullDialog(onDismiss, 620.dp) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Text(catalog.skillName(school), style = MaterialTheme.typography.headlineSmall)
            Column(Modifier.weight(1f, fill = false).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(9.dp)) {
                for (i in 0 until HeroBook.SPELLS) {
                    val (name, what) = catalog.spell((school - HeroBook.SCHOOLS.first) * HeroBook.SPELLS + i)
                    val known = hero.omni || points > i
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Column(Modifier.weight(1f)) {
                            Text(name, style = MaterialTheme.typography.titleSmall, color = if (known) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurfaceVariant)
                            Muted(what)
                        }
                        Spacer(Modifier.width(12.dp))
                        Column(horizontalAlignment = Alignment.End) {
                            Text(tr("${HeroBook.mana(school, i)} de mana", "${HeroBook.mana(school, i)} de maná", "${HeroBook.mana(school, i)} mana"), style = MaterialTheme.typography.labelLarge)
                            Muted(if (known) tr("já sabe", "ya lo sabe", "known") else points(i + 1))
                        }
                    }
                }
            }
            OutlineButton(tr("Fechar", "Cerrar", "Close"), onDismiss, Modifier.fillMaxWidth())
        }
    }
}

/** As 28 classes, nos quatro grupos do jogo original, e o que a escolhida traz com a raça. */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun ClassPicker(catalog: Catalog?, race: String, selected: String, onPick: (String) -> Unit) {
    val group = HeroBook.calling(selected)
    val inGroup = { c: Calling -> HeroBook.classes.filter { HeroBook.calling(it) == c } }
    val name = { id: String -> catalog?.className(id) ?: id }
    SectionTitle(tr("Classe: ${name(selected)}", "Clase: ${name(selected)}", "Class: ${name(selected)}"))
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 10.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
            ChoiceChips(null, Calling.entries.map { it to it.label }, group) { if (it != group) onPick(inGroup(it).first()) }
            ChoiceChips(null, inGroup(group).map { it to name(it) }, selected, onSelect = onPick)
            Column(Modifier.padding(horizontal = 18.dp, vertical = 6.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                FlowRow(horizontalArrangement = Arrangement.spacedBy(18.dp)) {
                    val shifts = HeroBook.shifts(selected)
                    HeroBook.attributes(race, selected).forEachIndexed { i, v ->
                        Text(attributeNames()[i] + " $v" + if (shifts[i] != 0) " (${if (shifts[i] > 0) "+" else "−"}${kotlin.math.abs(shifts[i])})" else "", style = MaterialTheme.typography.titleSmall)
                    }
                }
                HeroBook.skillsOf(race, selected).groupBy { it.opens }.forEach { (opens, all) -> SkillLine(catalog, opens, all) }
            }
        }
    }
}

@Composable
private fun SkillLine(catalog: Catalog?, opens: Int, all: List<SkillSlot>) = Row {
    Muted(tr("Nível $opens", "Nivel $opens", "Level $opens"), Modifier.width(76.dp))
    Text(all.joinToString(" · ") { (catalog?.skillName(it.skill) ?: "#${it.skill}") + if (it.points > 0) " ${it.points}" else "" }, Modifier.weight(1f), style = MaterialTheme.typography.bodyMedium)
}

/** Raça e classe para um herói que já existe: ele fica no nível em que está, e o que tinha gasto volta em pontos. */
@Composable
fun CallingDialog(catalog: Catalog?, hero: Hero, race: String, freeRace: Boolean, wide: Boolean, onDismiss: () -> Unit, onPick: (String, String) -> Unit) {
    var blood by remember { mutableStateOf(race) }
    var cls by remember { mutableStateOf(hero.cls.ifEmpty { HeroBook.FIRST }) }
    val then = hero.recast(blood, cls)
    FullDialog(onDismiss) {
        Column(Modifier.padding(16.dp)) {
            Column(Modifier.weight(1f, fill = false).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Row(horizontalArrangement = Arrangement.spacedBy(14.dp), verticalAlignment = Alignment.CenterVertically) {
                    HeroFace(catalog, blood, hero.portrait, 96.dp)
                    Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                        Text(if (freeRace) tr("Raça e classe", "Raza y clase", "Race and class") else tr("A classe do herói", "La clase del héroe", "The hero's class"), style = MaterialTheme.typography.headlineSmall)
                        Text("${hero.name} · " + tr("nível ${hero.level}", "nivel ${hero.level}", "level ${hero.level}"), style = MaterialTheme.typography.titleSmall)
                        Muted(
                            tr(
                                "Ele fica no mesmo nível e recomeça com ${then.points} pontos de atributo e ${then.skillPoints} de habilidade para distribuir.",
                                "Conserva su nivel y vuelve a empezar con ${then.points} puntos de atributo y ${then.skillPoints} de habilidad por repartir.",
                                "The hero keeps the level and starts over with ${then.points} attribute points and ${then.skillPoints} skill points to spend.",
                            ),
                        )
                    }
                }
                if (freeRace) RaceGrid(catalog, blood, wide, heroRaces(catalog)) { blood = it }
                ClassPicker(catalog, blood, cls) { cls = it }
            }
            Row(Modifier.fillMaxWidth().padding(top = 12.dp), horizontalArrangement = Arrangement.spacedBy(10.dp), verticalAlignment = Alignment.CenterVertically) {
                OutlineButton(tr("Voltar", "Volver", "Back"), onDismiss)
                GoldButton(tr("Escolher", "Elegir", "Choose"), { onPick(blood, cls) }, Modifier.weight(1f), icon = Icons.Rounded.Check)
            }
        }
    }
}
