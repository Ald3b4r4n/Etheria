package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.DeleteOutline
import androidx.compose.material.icons.rounded.FolderOpen
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Save
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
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
import io.github.ald3b4r4n.etheria.core.SavedGame
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
import io.github.ald3b4r4n.etheria.ui.components.ConfirmDialog
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Framed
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
    var deleting by remember { mutableStateOf<SavedGame?>(null) }

    Page {
        SectionTitle(tr("Partidas salvas", "Partidas guardadas", "Saved games"))
        if (saves.isEmpty()) {
            EtheriaCard(Modifier.fillMaxWidth()) {
                Column(Modifier.padding(18.dp)) {
                    CardHeader(Icons.Rounded.Save, tr("Nenhuma partida salva", "Ninguna partida guardada", "No saved games"),
                        tr("Salve pelo menu do jogo. Ao sair do aplicativo no meio da batalha, ele salva sozinho.", "Guarda desde el menú del juego. Si sales en medio de la batalla, se guarda sola.", "Save from the in-game menu. If you leave mid-battle, it saves by itself."))
                }
            }
        }
        saves.forEach { s ->
            EtheriaCard(Modifier.fillMaxWidth().clickable { state.load(s) }) {
                Row(Modifier.padding(12.dp), verticalAlignment = Alignment.CenterVertically) {
                    Framed(catalog?.raceImage(s.race), 60.dp)
                    Spacer(Modifier.width(14.dp))
                    Column(Modifier.weight(1f)) {
                        Text(s.map, style = MaterialTheme.typography.titleMedium)
                        Text("${s.title} · ${s.raceName} · ${s.time}", style = MaterialTheme.typography.bodyMedium)
                        Muted(DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT).format(Date(s.stamp)))
                    }
                    IconButton({ deleting = s }) { Icon(Icons.Rounded.DeleteOutline, tr("Apagar", "Borrar", "Delete")) }
                    Icon(Icons.Rounded.PlayArrow, tr("Carregar", "Cargar", "Load"), tint = MaterialTheme.colorScheme.primary)
                }
            }
        }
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
}
