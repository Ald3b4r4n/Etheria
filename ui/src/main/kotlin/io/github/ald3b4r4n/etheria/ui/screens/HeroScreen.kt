package io.github.ald3b4r4n.etheria.ui.screens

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
import androidx.compose.material3.FilledIconButton
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.components.ConfirmDialog
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Framed
import io.github.ald3b4r4n.etheria.ui.components.GoldProgressBar
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle

@Composable
fun HeroScreen(state: AppState, wide: Boolean) {
    val hero by state.hero.collectAsState()
    val data by state.platform.dataState.collectAsState()
    val battle by state.battle.collectAsState()
    val catalog = (data as? DataState.Ready)?.catalog
    var confirm by remember { mutableStateOf(false) }

    Page {
        SectionTitle(tr("Seu herói", "Tu héroe", "Your hero"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            Row(Modifier.padding(18.dp), verticalAlignment = Alignment.CenterVertically) {
                // O retrato acompanha a raça escolhida na batalha.
                Framed(catalog?.raceImage(battle.seats.first().race.ifEmpty { "H" }), if (wide) 148.dp else 108.dp)
                Spacer(Modifier.width(18.dp))
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    OutlinedTextField(
                        hero.name, { v -> state.updateHero { it.copy(name = v.filter { c -> c >= ' ' && c != '=' }.take(24)) } }, Modifier.fillMaxWidth(),
                        singleLine = true, shape = CutCornerShape(6.dp), label = { Text(tr("Nome", "Nombre", "Name")) },
                    )
                    Row {
                        Text(tr("Nível ${hero.level}", "Nivel ${hero.level}", "Level ${hero.level}"), Modifier.weight(1f), style = MaterialTheme.typography.titleMedium)
                        Muted("${hero.xp} / ${hero.nextXp} xp")
                    }
                    GoldProgressBar(hero.progress)
                    Muted(tr("${hero.wins} vitórias · ${hero.losses} derrotas", "${hero.wins} victorias · ${hero.losses} derrotas", "${hero.wins} wins · ${hero.losses} losses"))
                }
            }
        }
        SectionTitle(if (hero.points > 0) tr("Atributos: ${hero.points} pontos para gastar", "Atributos: ${hero.points} puntos para gastar", "Attributes: ${hero.points} points to spend") else tr("Atributos", "Atributos", "Attributes"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            val names = listOf(
                tr("Força", "Fuerza", "Strength") to tr("vida e dano", "vida y daño", "life and damage"),
                tr("Destreza", "Destreza", "Dexterity") to tr("combate e velocidade", "combate y velocidad", "combat and speed"),
                tr("Inteligência", "Inteligencia", "Intelligence") to tr("mana e poder das magias", "maná y poder de los hechizos", "mana and spell power"),
                tr("Carisma", "Carisma", "Charisma") to tr("exército, raio de comando e conversão", "ejército, radio de mando y conversión", "army, command radius and conversion"),
            )
            Column(Modifier.padding(vertical = 10.dp)) {
                names.forEachIndexed { i, (name, what) ->
                    Row(Modifier.fillMaxWidth().padding(horizontal = 18.dp, vertical = 7.dp), verticalAlignment = Alignment.CenterVertically) {
                        Column(Modifier.weight(1f)) {
                            Text(name, style = MaterialTheme.typography.titleMedium)
                            Muted(what)
                        }
                        Text("${hero.attributes[i]}", style = MaterialTheme.typography.headlineSmall, color = MaterialTheme.colorScheme.primary)
                        Spacer(Modifier.width(16.dp))
                        FilledIconButton({ state.updateHero { it.spend(i) } }, enabled = hero.points > 0, shape = CutCornerShape(6.dp)) { Icon(Icons.Rounded.Add, name) }
                    }
                }
            }
        }
        Text(
            tr("O herói ganha experiência nas batalhas e guarda o nível para as próximas, com qualquer raça. Se ele cair, a base o revive.", "El héroe gana experiencia en las batallas y conserva el nivel para las siguientes, con cualquier raza. Si cae, la base lo revive.", "The hero gains experience in battle and keeps the level for the next ones, with any race. If the hero falls, your base brings them back."),
            style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        TextButton({ confirm = true }) { Text(tr("Começar um herói novo", "Empezar un héroe nuevo", "Start a new hero")) }
        Spacer(Modifier.height(8.dp))
    }
    if (confirm) {
        ConfirmDialog(
            tr("Começar um herói novo?", "¿Empezar un héroe nuevo?", "Start a new hero?"),
            tr("${hero.name} volta ao nível 1 e perde a experiência e os atributos.", "${hero.name} vuelve al nivel 1 y pierde la experiencia y los atributos.", "${hero.name} goes back to level 1 and loses experience and attributes."),
            tr("Começar de novo", "Empezar de nuevo", "Start over"), { confirm = false },
        ) { state.updateHero { Hero(name = it.name) } }
    }
}
