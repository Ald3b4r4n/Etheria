package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.animation.animateContentSize
import androidx.compose.foundation.Image
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.ExpandLess
import androidx.compose.material.icons.rounded.ExpandMore
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Lore
import io.github.ald3b4r4n.etheria.core.Tale
import io.github.ald3b4r4n.etheria.core.raceTitle
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.components.CardShape
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.LocalRemade
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.RaceImage
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import io.github.ald3b4r4n.etheria.ui.components.rememberImage
import io.github.ald3b4r4n.etheria.ui.components.rememberPainting
import io.github.ald3b4r4n.etheria.ui.theme.Brand

/** A história de Etheria: um texto para cada povo e, com os arquivos do jogo, os vídeos e a linha do tempo originais. */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun LoreScreen(state: AppState, wide: Boolean) {
    val data by state.platform.dataState.collectAsState()
    val rules by state.campaign.rules.collectAsState()
    val catalog = (data as? DataState.Ready)?.catalog
    var race by remember { mutableStateOf(Lore.tales.first().race) }
    val tale = Lore.of(race) ?: Lore.tales.first()
    Page(1000.dp) {
        MovieShelf(state)
        SectionTitle(tr("Os povos de Etheria", "Los pueblos de Etheria", "The peoples of Etheria"))
        FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Lore.tales.forEach { t ->
                RaceImage(catalog, t.race, if (wide) 64.dp else 54.dp, Modifier.clickable { race = t.race }, if (t.race == race) Brand.GoldLight else Brand.GoldDark)
            }
        }
        EtheriaCard(Modifier.fillMaxWidth()) {
            val name = raceTitle(tale.race, catalog?.race(tale.race)?.name ?: "Demon Hunters")
            val painting = if (LocalRemade.current) rememberPainting("heroes/${tale.race}.jpg") else rememberImage(catalog?.raceImage(tale.race))
            val art: @Composable (Modifier) -> Unit = { m ->
                if (painting != null) {
                    Image(
                        painting, name,
                        m.aspectRatio(painting.width.toFloat() / painting.height).clip(CardShape).border(1.dp, Brand.gold, CardShape),
                        contentScale = ContentScale.Crop,
                    )
                }
            }
            if (wide) {
                Row(Modifier.padding(18.dp)) {
                    art(Modifier.width(280.dp))
                    if (painting != null) Spacer(Modifier.width(20.dp))
                    TaleText(tale, name, Modifier.weight(1f))
                }
            } else {
                Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
                    art(Modifier.align(Alignment.CenterHorizontally).heightIn(max = 380.dp))
                    TaleText(tale, name)
                }
            }
        }
        val history = remember(rules) { rules?.data?.history().orEmpty().distinctBy { it.first } }
        if (history.isNotEmpty()) {
            SectionTitle(tr("Linha do tempo", "Línea del tiempo", "Timeline"))
            Muted(tr("Os textos do jogo original, lidos da sua cópia.", "Los textos del juego original, leídos de tu copia.", "The original game's texts, read from your copy."))
            history.forEach { (title, lines) -> Entry(title, lines) }
        }
    }
}

@Composable
private fun TaleText(tale: Tale, name: String, modifier: Modifier = Modifier) {
    Column(modifier, verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Text(name, style = MaterialTheme.typography.headlineSmall, color = MaterialTheme.colorScheme.primary)
        Text(tale.motto, style = MaterialTheme.typography.titleMedium, fontStyle = FontStyle.Italic)
        tale.paragraphs.forEach { Text(it, style = MaterialTheme.typography.bodyLarge) }
    }
}

@Composable
private fun Entry(title: String, lines: List<String>) {
    var open by remember(title) { mutableStateOf(false) }
    EtheriaCard(Modifier.fillMaxWidth().animateContentSize()) {
        Row(Modifier.fillMaxWidth().clickable { open = !open }.padding(horizontal = 18.dp, vertical = 13.dp), verticalAlignment = Alignment.CenterVertically) {
            Text(title, Modifier.weight(1f), style = MaterialTheme.typography.titleSmall)
            Icon(if (open) Icons.Rounded.ExpandLess else Icons.Rounded.ExpandMore, null, tint = MaterialTheme.colorScheme.primary)
        }
        if (open) {
            Column(Modifier.padding(start = 18.dp, end = 18.dp, bottom = 16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                lines.forEach { Text(it, style = MaterialTheme.typography.bodyMedium) }
            }
        }
    }
}
