package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Face
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.Alignment
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.campaign.Relations
import io.github.ald3b4r4n.etheria.core.raceTitle
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.components.Framed
import io.github.ald3b4r4n.etheria.ui.components.FullDialog
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.RaceImage
import io.github.ald3b4r4n.etheria.ui.theme.Brand

private val CampaignRaces = Relations.LETTERS.map { it.toString() to "" }

/** As raças de herói da batalha avulsa: as do catálogo (com as dos mods) ou, sem os arquivos do jogo, as do aplicativo. */
fun heroRaces(catalog: Catalog?): List<Pair<String, String>> = catalog?.races?.map { it.id to it.name } ?: (CampaignRaces + ("X" to "Demon Hunters"))

/** O rosto do herói do jogador: o retrato que ele escolheu ou, sem escolha, o da raça. */
@Composable
fun HeroFace(catalog: Catalog?, race: String, portrait: Int, size: Dp, modifier: Modifier = Modifier, border: Color = Brand.GoldDark) {
    val file = if (portrait >= 0) catalog?.portrait(portrait)?.takeIf { portrait in catalog.portraits } else null
    if (file != null) Framed(file, size, modifier, border, ContentScale.Crop) else RaceImage(catalog, race, size, modifier, border)
}

private fun Modifier.picked(on: Boolean) = if (on) border(3.dp, Brand.gold, CutCornerShape(5.dp)) else this

/** Todos os heróis à vista, um por raça. */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun RaceGrid(catalog: Catalog?, selected: String, wide: Boolean, races: List<Pair<String, String>> = CampaignRaces, onPick: (String) -> Unit) {
    FlowRow(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp, Alignment.CenterHorizontally), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        for ((id, name) in races) {
            val on = id == selected
            Column(Modifier.width(if (wide) 92.dp else 74.dp).clickable { onPick(id) }, horizontalAlignment = Alignment.CenterHorizontally) {
                RaceImage(catalog, id, if (wide) 80.dp else 66.dp, Modifier.picked(on), if (on) Brand.GoldLight else Brand.GoldDark)
                Text(raceTitle(id, name), style = MaterialTheme.typography.labelSmall, textAlign = TextAlign.Center, maxLines = 2,
                    color = if (on) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }
    }
}

/** Botão que abre os retratos do jogo original; some se a cópia do jogador não os tiver. */
@Composable
fun PortraitButton(catalog: Catalog?, race: String, selected: Int, onPick: (Int) -> Unit) {
    var open by remember { mutableStateOf(false) }
    if (catalog == null || catalog.portraits.isEmpty()) return
    OutlineButton(tr("Trocar retrato", "Cambiar retrato", "Change portrait"), { open = true }, icon = Icons.Rounded.Face)
    if (open) FullDialog({ open = false }) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            Text(tr("Retrato do herói", "Retrato del héroe", "Hero portrait"), style = MaterialTheme.typography.headlineSmall)
            LazyVerticalGrid(GridCells.Adaptive(76.dp), Modifier.weight(1f, fill = false), horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                // O primeiro é o da raça; os outros são os do jogo.
                items(listOf(-1) + catalog.portraits, key = { it }) { n ->
                    HeroFace(catalog, race, n, 76.dp, Modifier.picked(n == selected).clickable { onPick(n); open = false }, if (n == selected) Brand.GoldLight else Brand.GoldDark)
                }
            }
            OutlineButton(tr("Fechar", "Cerrar", "Close"), { open = false }, Modifier.fillMaxWidth())
        }
    }
}
