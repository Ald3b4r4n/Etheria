package io.github.ald3b4r4n.etheria.ui

import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.text.font.FontFamily
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.ReleaseAsset
import io.github.ald3b4r4n.etheria.core.ReleaseInfo
import io.github.ald3b4r4n.etheria.core.Settings
import io.github.ald3b4r4n.etheria.core.Workspace
import io.github.ald3b4r4n.etheria.core.video.SoundOut
import java.io.File
import kotlinx.coroutines.flow.StateFlow

/** Situação dos dados do jogo, que vêm da cópia instalada do próprio jogador. */
sealed interface DataState {
    data object Missing : DataState
    data class Working(val title: String, val detail: String, val progress: Float?) : DataState
    /** [game] é a pasta de onde o motor lê; a campanha também sai dela. */
    data class Ready(val catalog: Catalog, val sizeBytes: Long, val location: String, val game: File) : DataState
    data class Failed(val message: String) : DataState
}

/** Uma forma de trazer o jogo: a pasta instalada ou um .zip dela. */
data class ImportSource(val id: String, val title: String)

/** Recursos que dependem do sistema (arquivos, o motor, atualização). */
interface Platform {
    val appVersion: String
    val isDesktop: Boolean
    val settings: Settings
    val workspace: Workspace
    val titleFont: FontFamily
    val bodyFont: FontFamily

    val dataState: StateFlow<DataState>
    val importSources: List<ImportSource>
    fun startImport(sourceId: String)
    fun cancelImport()
    fun removeGameData()

    /** Refaz a lista de mapas e raças (os mods mudaram). */
    fun rebuildCatalog()

    /** Escolhe um .zip e instala em mods/; avisa com null se deu certo ou com o motivo do erro. */
    fun installMod(done: (String?) -> Unit)

    /** Escolhe um mapa (.scn) e o guarda entre os do jogador; avisa com null se deu certo ou com o motivo do erro. */
    fun importMap(done: (String?) -> Unit)

    /** Grava uma cópia de [file] onde o jogador escolher, com o nome [name]; avisa como [importMap]. */
    fun exportFile(file: File, name: String, done: (String?) -> Unit)

    /** Há uma sala aberta ou uma busca por salas: o sistema não pode adormecer o aplicativo nem a rede. [room] é o título, para o aviso. */
    fun networking(room: String?) {}

    /** Ouvir as respostas da rede local (no Android, o Wi-Fi as joga fora se ninguém pedir). */
    fun listening(on: Boolean) {}

    /** Inicia o motor com a partida gravada em match.ini. */
    fun play()

    /** Chamado quando o jogador volta da partida. */
    var onReturn: () -> Unit

    fun imageResource(name: String): ImageBitmap?
    fun image(file: File): ImageBitmap?
    fun copyText(text: String)

    /** Toca uma narração (.wav da cópia do jogador); nulo para a que estiver tocando. */
    fun playVoice(file: File?)

    /** Toca um efeito curto (.wav) uma vez, neste volume (0 a 1); outro que ainda estiver tocando para. */
    fun playSound(file: File, volume: Float)

    /** A música da abertura, em laço enquanto o aplicativo está à vista, neste volume (0 a 1). Zero para parar. */
    fun playTheme(volume: Float)

    /** Abre uma saída de som para um vídeo; nula se o aparelho não deixar (o vídeo segue mudo). */
    fun openSound(rate: Int, channels: Int): SoundOut?

    /** Um quadro de vídeo (0xAARRGGBB, linha a linha) como imagem. */
    fun picture(pixels: IntArray, width: Int, height: Int): ImageBitmap

    /** O aplicativo está à vista; um vídeo espera enquanto não estiver. */
    val visible: StateFlow<Boolean>

    /** Um vídeo toma a tela: no celular, deitada e sem as barras do sistema. */
    fun cinema(on: Boolean) {}
    val canOpenFolders: Boolean get() = false
    fun openFolder(dir: File) {}

    // ---- Atualização automática pelo GitHub Releases
    /** Falso quando outro programa cuida das atualizações (RecompLauncher). */
    val updatesEnabled: Boolean get() = true
    val updateDir: File
    fun pickUpdateAsset(release: ReleaseInfo): ReleaseAsset?
    fun verifyUpdate(file: File) {}
    fun canInstallUpdates(): Boolean = true
    fun requestInstallPermission() {}
    fun installUpdate(file: File)
}
