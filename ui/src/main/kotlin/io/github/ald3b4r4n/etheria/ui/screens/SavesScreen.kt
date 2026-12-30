package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.FolderOpen
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Save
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
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.SavedGame
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.components.RaceImage
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
import io.github.ald3b4r4n.etheria.ui.components.ConfirmDialog
import io.github.ald3b4r4n.etheria.ui.components.DangerButton
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import java.io.File
import java.text.DateFormat
import java.util.Date

@Composable
fun SavesScreen(state: AppState) {
    val saves by state.saves.collectAsState()
    val data by state.platform.dataState.collectAsState()
    val catalog = (data as? DataState.Ready)?.catalog
    val campaign by state.campaignSaves.collectAsState()
    var deleting by remember { mutableStateOf<SavedGame?>(null) }
    var clearing by remember { mutableStateOf(false) }

    Page {
        SectionTitle(tr("Partidas salvas", "Partidas guardadas", "Saved games"))
        if (saves.isEmpty() && campaign.isEmpty()) {
            EtheriaCard(Modifier.fillMaxWidth()) {
                Column(Modifier.padding(18.dp)) {
                    CardHeader(Icons.Rounded.Save, tr("Nenhuma partida salva", "Ninguna partida guardada", "No saved games"),
                        tr("Salve pelo menu do jogo. Ao sair do aplicativo no meio da batalha, ele salva sozinho.", "Guarda desde el menú del juego. Si sales en medio de la batalla, se guarda sola.", "Save from the in-game menu. If you leave mid-battle, it saves by itself."))
                }
            }
        }
        saves.forEach { s -> SaveCard(catalog, s, s.title, { state.load(s) }) { deleting = s } }
        if (campaign.isNotEmpty()) {
            SectionTitle(tr("Batalhas da campanha", "Batallas de la campaña", "Campaign battles"))
            Muted(tr("Apagar uma delas não apaga a campanha: a batalha recomeça do início.", "Borrar una no borra la campaña: la batalla empieza de nuevo.", "Deleting one does not delete the campaign: the battle starts over."))
            campaign.forEach { (slot, s) ->
                SaveCard(catalog, s, tr("Campanha $slot", "Campaña $slot", "Campaign $slot"), { state.campaign.resume(s) }) { deleting = s }
            }
        }
        if (saves.size > 1) DangerButton(tr("Apagar todas as partidas salvas", "Borrar todas las partidas guardadas", "Delete every saved game"), { clearing = true })
        if (state.platform.canOpenFolders) {
            OutlineButton(tr("Abrir a pasta dos saves", "Abrir la carpeta de partidas", "Open the saves folder"), {
                state.platform.openFolder(File(state.platform.workspace.user, "saves").apply { mkdirs() })
            }, icon = Icons.Rounded.FolderOpen)
        }
    }
    deleting?.let { s ->
        ConfirmDialog(
            tr("Apagar esta partida?", "¿Borrar esta partida?", "Delete this game?"), "${s.map} · ${s.raceName} · ${s.time}",
            tr("Apagar", "Borrar", "Delete"), { deleting = null },
        ) { state.deleteSave(s) }
    }
    if (clearing) {
        ConfirmDialog(
            tr("Apagar todas?", "¿Borrar todas?", "Delete them all?"),
            tr("${saves.size} partidas somem para sempre. As da campanha ficam.", "${saves.size} partidas desaparecen para siempre. Las de la campaña quedan.", "${saves.size} games will be gone for good. Campaign battles stay."),
            tr("Apagar todas", "Borrar todas", "Delete all"), { clearing = false },
        ) { state.deleteSaves(saves) }
    }
}

@Composable
private fun SaveCard(catalog: Catalog?, s: SavedGame, title: String, onLoad: () -> Unit, onDelete: () -> Unit) {
    EtheriaCard(Modifier.fillMaxWidth().clickable(onClick = onLoad)) {
        Row(Modifier.padding(12.dp), verticalAlignment = Alignment.CenterVertically) {
            RaceImage(catalog, s.race, 60.dp)
            Spacer(Modifier.width(14.dp))
            Column(Modifier.weight(1f)) {
                Text(s.map, style = MaterialTheme.typography.titleMedium)
                Text("$title · ${s.raceName} · ${s.time}", style = MaterialTheme.typography.bodyMedium)
                Muted(DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT).format(Date(s.stamp)))
            }
            Icon(Icons.Rounded.PlayArrow, tr("Carregar", "Cargar", "Load"), tint = MaterialTheme.colorScheme.primary)
            Spacer(Modifier.width(12.dp))
            DangerButton(tr("Apagar", "Borrar", "Delete"), onDelete)
        }
    }
}
