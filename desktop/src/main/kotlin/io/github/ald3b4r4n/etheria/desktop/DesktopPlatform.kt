package io.github.ald3b4r4n.etheria.desktop

import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asComposeImageBitmap
import androidx.compose.ui.graphics.toComposeImageBitmap
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.platform.Font
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.GameFolder
import io.github.ald3b4r4n.etheria.core.IniFile
import io.github.ald3b4r4n.etheria.core.ReleaseAsset
import io.github.ald3b4r4n.etheria.core.ReleaseInfo
import io.github.ald3b4r4n.etheria.core.Settings
import io.github.ald3b4r4n.etheria.core.Workspace
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.core.video.SoundOut
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.ImportSource
import io.github.ald3b4r4n.etheria.ui.Platform
import java.awt.Desktop
import java.awt.FileDialog
import java.awt.Frame
import java.awt.Toolkit
import java.awt.datatransfer.StringSelection
import java.io.File
import java.io.IOException
import java.nio.ByteBuffer
import java.nio.ByteOrder
import javax.imageio.ImageIO
import javax.sound.sampled.AudioFormat
import javax.sound.sampled.AudioSystem
import javax.sound.sampled.Clip
import javax.sound.sampled.FloatControl
import javax.swing.JFileChooser
import javax.swing.SwingUtilities
import javax.swing.UIManager
import kotlin.math.log10
import kotlin.system.exitProcess
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.launch
import org.jetbrains.skia.Bitmap
import org.jetbrains.skia.ColorAlphaType
import org.jetbrains.skia.ColorType
import org.jetbrains.skia.ImageInfo

/**
 * O aplicativo no Windows. O motor lê o jogo direto da pasta instalada; herói,
 * saves, mods e opções ficam em %APPDATA%\Etheria (ou em RECOMPLAUNCHER_DATA,
 * quando é o RecompLauncher que abre).
 *
 * Nunca em %LOCALAPPDATA%\Etheria: é a pasta padrão do instalador, que a apaga inteira ao
 * atualizar ou desinstalar.
 */
class DesktopPlatform(gameArgument: String?, private val window: () -> Frame?) : Platform {
    private val managed = System.getenv("RECOMPLAUNCHER") == "1"
    private val home = System.getenv("RECOMPLAUNCHER_DATA")?.takeIf { it.isNotBlank() }?.let(::File)
        ?: File(System.getenv("APPDATA") ?: System.getProperty("user.home"), "Etheria").also(::bringOldData)
    private val catalogDir = File(home, "cache/catalog")
    private val catalogStamp = File(catalogDir, "versao.txt")

    /** Recursos empacotados; em desenvolvimento, os da build do Gradle. */
    private val resources: File = System.getProperty("compose.application.resources.dir")?.let(::File)
        ?: listOf("desktop/build/runtimeResources/windows", "build/runtimeResources/windows").map(::File).firstOrNull { it.isDirectory } ?: File(".")
    private val engine = File(resources, "etheria-engine.exe")

    override val appVersion = BuildInfo.VERSION
    override val isDesktop = true
    override val settings = Settings(File(home, "launcher.properties"))
    override val workspace = Workspace(File(home, "user").apply { mkdirs() })
    override val titleFont = FontFamily(Font("Cinzel.ttf", FontWeight.Bold))
    override val bodyFont = FontFamily(Font("AlegreyaSans-Medium.ttf", FontWeight.Medium), Font("AlegreyaSans-Bold.ttf", FontWeight.Bold))

    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private var job: Job? = null
    private var game: Process? = null
    private val state = MutableStateFlow<DataState>(DataState.Missing)
    override val dataState: StateFlow<DataState> = state
    override val importSources get() = listOf(ImportSource("folder", tr("Escolher a pasta do jogo", "Elegir la carpeta del juego", "Choose the game folder")))
    override var onReturn: () -> Unit = {}

    private var folder: String
        get() = settings.string("game", "")
        set(v) = settings.set("game", v)

    init {
        gameArgument?.let(::File)?.let(GameFolder::find)?.let { folder = it.absolutePath }
        if (folder.isEmpty()) installed()?.let { folder = it.absolutePath }
        rebuildCatalog()
    }

    /** A versão 0.9.0 guardava tudo em %LOCALAPPDATA%\Etheria: copia para o lugar novo, uma vez só. */
    private fun bringOldData(to: File) {
        val old = File(System.getenv("LOCALAPPDATA") ?: return, "Etheria")
        if (to.exists() || !File(old, "launcher.properties").isFile) return
        runCatching {
            to.mkdirs()
            File(old, "launcher.properties").copyTo(File(to, "launcher.properties"))
            File(old, "user").takeIf { it.isDirectory }?.copyRecursively(File(to, "user"))
        }
    }

    /** Lugares comuns da instalação (GOG e Steam), só para poupar um passo. */
    private fun installed(): File? {
        val roots = listOfNotNull(System.getenv("ProgramFiles(x86)"), System.getenv("ProgramFiles"), "C:\\GOG Games")
        val names = listOf("Warlords Battlecry III", "Warlords Battlecry 3", "GOG Galaxy\\Games\\Warlords Battlecry 3", "GOG Galaxy\\Games\\Warlords Battlecry III", "GOG.com\\Warlords Battlecry 3", "Steam\\steamapps\\common\\Warlords Battlecry III")
        return roots.flatMap { r -> names.map { File(r, it) } }.firstOrNull { it.isDirectory && GameFolder.isGame(it) }
    }

    override fun rebuildCatalog() {
        job?.cancel()
        job = scope.launch { state.value = runCatching { open() }.getOrElse { DataState.Failed(it.message ?: it.toString()) } }
    }

    private fun open(): DataState {
        if (folder.isEmpty()) return DataState.Missing
        val game = File(folder)
        if (!GameFolder.isGame(game)) return DataState.Failed(tr("A pasta do jogo não está mais lá: $folder", "La carpeta del juego ya no está: $folder", "The game folder is no longer there: $folder"))
        val stamp = "$appVersion $folder ${workspace.mods.stamp()}"
        var catalog = if (catalogStamp.isFile && catalogStamp.readText() == stamp) Catalog.load(catalogDir, workspace.maps) else null
        if (catalog == null) {
            state.value = DataState.Working(tr("Lendo mapas e raças", "Leyendo mapas y razas", "Reading maps and races"), folder, null)
            if (!engine.isFile) throw IOException(tr("Motor não encontrado: $engine", "Motor no encontrado: $engine", "Engine not found: $engine"))
            catalogDir.deleteRecursively()
            catalogDir.mkdirs()
            val code = engine("--data", folder, "--user", workspace.user.absolutePath, "--export-catalog", catalogDir.absolutePath).start().waitFor()
            catalog = Catalog.load(catalogDir, workspace.maps)
            if (code != 0 || catalog == null) {
                val why = IniFile(File(catalogDir, "error.ini")).string("error", "$code")
                return DataState.Failed(tr("Os arquivos do jogo não foram reconhecidos: $why", "No se reconocieron los archivos del juego: $why", "The game files were not recognised: $why"))
            }
            catalogStamp.writeText(stamp)
        }
        return DataState.Ready(catalog, GameFolder.size(game), folder, game)
    }

    private fun engine(vararg args: String) = ProcessBuilder(engine.absolutePath, *args).directory(engine.absoluteFile.parentFile).redirectErrorStream(true).redirectOutput(ProcessBuilder.Redirect.DISCARD)

    override fun startImport(sourceId: String) = SwingUtilities.invokeLater {
        runCatching { UIManager.setLookAndFeel(UIManager.getSystemLookAndFeelClassName()) }
        val chooser = JFileChooser(folder.ifEmpty { null }).apply {
            dialogTitle = tr("Pasta do Warlords Battlecry III", "Carpeta de Warlords Battlecry III", "Warlords Battlecry III folder")
            fileSelectionMode = JFileChooser.DIRECTORIES_ONLY
        }
        if (chooser.showOpenDialog(window()) != JFileChooser.APPROVE_OPTION) return@invokeLater
        val found = GameFolder.find(chooser.selectedFile)
        if (found == null) state.value = DataState.Failed(GameFolder.notTheGame())
        else {
            folder = found.absolutePath
            rebuildCatalog()
        }
    }

    override fun cancelImport() {
        job?.cancel()
        state.value = DataState.Missing
    }

    override fun removeGameData() {
        folder = ""
        catalogDir.deleteRecursively()
        state.value = DataState.Missing
    }

    /** A janela do sistema para abrir ou gravar um arquivo; [use] recebe o escolhido, e [done], o motivo se ele falhar. */
    private fun ask(title: String, mode: Int, name: String, done: (String?) -> Unit, use: (File) -> Unit) = SwingUtilities.invokeLater {
        val dialog = FileDialog(window(), title, mode).apply {
            file = name
            isVisible = true
        }
        val chosen = dialog.file?.let { File(dialog.directory, it) } ?: return@invokeLater
        done(runCatching { use(chosen) }.exceptionOrNull()?.let { it.message ?: it.toString() })
    }

    override fun installMod(done: (String?) -> Unit) = ask("Mod (.zip)", FileDialog.LOAD, "*.zip", done) { f -> f.inputStream().use { workspace.mods.install(f.name, it) } }

    override fun importMap(done: (String?) -> Unit) = ask(tr("Mapa (.scn)", "Mapa (.scn)", "Map (.scn)"), FileDialog.LOAD, "*.scn", done) { f -> f.inputStream().use { workspace.maps.import(f.name, it) } }

    override fun exportFile(file: File, name: String, done: (String?) -> Unit) = ask(tr("Levar o mapa", "Llevar el mapa", "Export the map"), FileDialog.SAVE, name, done) { file.copyTo(it, overwrite = true) }

    override fun play() {
        if (game?.isAlive == true) throw IOException(tr("A partida já está aberta", "La partida ya está abierta", "The game is already open"))
        val p = engine("--data", folder, "--user", workspace.user.absolutePath).start()
        game = p
        tune()
        val frame = window()
        frame?.state = Frame.ICONIFIED
        scope.launch {
            val code = p.waitFor()
            if (code != 0 && !workspace.result.isFile) IniFile(workspace.result).apply { set("error", tr("o motor fechou com o código $code", "el motor se cerró con el código $code", "the engine closed with code $code")) }.save()
            SwingUtilities.invokeLater {
                frame?.state = Frame.NORMAL
                frame?.toFront()
                onReturn()
                tune()
            }
        }
    }

    override fun imageResource(name: String): ImageBitmap? = runCatching {
        javaClass.classLoader.getResourceAsStream(name)?.use { ImageIO.read(it).toComposeImageBitmap() }
    }.getOrNull()

    override fun image(file: File): ImageBitmap? = runCatching { ImageIO.read(file)?.toComposeImageBitmap() }.getOrNull()

    override fun copyText(text: String) = Toolkit.getDefaultToolkit().systemClipboard.setContents(StringSelection(text), null)

    private var voice: Clip? = null

    override fun playVoice(file: File?) {
        voice?.close()
        voice = null
        if (file == null) return
        // Sem placa de som ou com um formato estranho, a cena segue só com o texto.
        voice = runCatching { AudioSystem.getAudioInputStream(file).use { sound -> AudioSystem.getClip().apply { open(sound); start() } } }.getOrNull()
    }

    private var effect: Clip? = null

    override fun playSound(file: File, volume: Float) {
        effect?.close()
        effect = if (volume <= 0f) null else runCatching {
            AudioSystem.getAudioInputStream(file).use { sound ->
                AudioSystem.getClip().apply {
                    open(sound)
                    (getControl(FloatControl.Type.MASTER_GAIN) as? FloatControl)?.let { it.value = (20 * log10(volume)).coerceIn(it.minimum, it.maximum) }
                    start()
                }
            }
        }.getOrNull()
    }

    private var theme: Process? = null
    private var themeVolume = 0f

    override val visible = MutableStateFlow(true)

    /** Janela minimizada: a música e os vídeos esperam. */
    var hidden = false
        set(v) {
            field = v
            visible.value = !v
            tune()
        }

    override fun openSound(rate: Int, channels: Int): SoundOut? = runCatching {
        val line = AudioSystem.getSourceDataLine(AudioFormat(rate.toFloat(), 16, channels, true, false))
        line.open(line.format, rate / 5 * channels * 2)
        line.start()
        object : SoundOut {
            private val bytes = ByteArray(rate * channels * 2)
            override val played get() = line.longFramePosition

            override fun write(data: ShortArray, from: Int, count: Int) {
                ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN).asShortBuffer().put(data, from, count)
                if (line.write(bytes, 0, count * 2) < count * 2) throw IOException("som interrompido")
            }

            override fun pause() = line.stop()
            override fun resume() = line.start()
            override fun close() = line.close()
        }
    }.getOrNull()

    override fun picture(pixels: IntArray, width: Int, height: Int): ImageBitmap {
        val bytes = ByteArray(width * height * 4)
        ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN).asIntBuffer().put(pixels, 0, width * height)
        return Bitmap().apply {
            allocPixels(ImageInfo(width, height, ColorType.BGRA_8888, ColorAlphaType.OPAQUE))
            installPixels(bytes)
            setImmutable()
        }.asComposeImageBitmap()
    }

    override fun playTheme(volume: Float) {
        themeVolume = volume
        tune()
    }

    /**
     * O Java não lê MP3: quem toca é o motor, num processo à parte, só com a música. Cada linha que ele
     * recebe é o volume; quando a entrada fecha (ou o aplicativo termina), a música some e ele sai.
     */
    @Synchronized
    private fun tune() {
        val volume = if (hidden || game?.isAlive == true || folder.isEmpty()) 0f else themeVolume
        if (volume <= 0f) {
            runCatching { theme?.outputStream?.close() }
            theme = null
            return
        }
        val player = theme?.takeIf { it.isAlive }
            ?: runCatching { engine("--data", folder, "--user", workspace.user.absolutePath, "--theme", "$volume").start() }.getOrNull()?.also { theme = it }
            ?: return
        runCatching { player.outputStream.apply { write("$volume\n".toByteArray()); flush() } }
    }

    override val canOpenFolders = true

    override fun openFolder(dir: File) {
        runCatching { Desktop.getDesktop().open(dir) }
    }

    override val updatesEnabled = !managed
    override val updateDir: File get() = File(home, "updates").apply { mkdirs() }
    override fun pickUpdateAsset(release: ReleaseInfo): ReleaseAsset? = release.asset { it.endsWith("-windows-setup.exe") }

    override fun installUpdate(file: File) {
        // Atualiza na mesma pasta em que o programa está. O instalador não aceita espaços aqui; nesse
        // caso ele pergunta a pasta, como na primeira vez.
        val here = System.getProperty("jpackage.app-path")?.let { File(it).parent }?.takeIf { ' ' !in it }
        ProcessBuilder(listOfNotNull(file.absolutePath, here?.let { "INSTALLDIR=$it" })).start()
        exitProcess(0)
    }
}
