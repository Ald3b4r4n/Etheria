package io.github.ald3b4r4n.etheria.android

import android.Manifest
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.content.pm.ActivityInfo
import android.content.pm.PackageInfo
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Color
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import android.media.MediaPlayer
import android.net.Uri
import android.net.wifi.WifiManager
import android.os.Build
import android.os.Bundle
import android.provider.OpenableColumns
import android.provider.Settings as AndroidSettings
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.ActivityResultLauncher
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.text.ExperimentalTextApi
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontVariation
import androidx.compose.ui.text.font.FontWeight
import androidx.core.content.FileProvider
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import androidx.lifecycle.lifecycleScope
import io.github.ald3b4r4n.etheria.BuildConfig
import io.github.ald3b4r4n.etheria.core.GameFolder
import io.github.ald3b4r4n.etheria.core.ReleaseAsset
import io.github.ald3b4r4n.etheria.core.ReleaseInfo
import io.github.ald3b4r4n.etheria.core.Settings
import io.github.ald3b4r4n.etheria.core.Workspace
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.core.video.SoundOut
import io.github.ald3b4r4n.etheria.game.GameActivity
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.EtheriaApp
import io.github.ald3b4r4n.etheria.ui.ImportSource
import io.github.ald3b4r4n.etheria.ui.Platform
import io.github.ald3b4r4n.etheria.ui.Screen
import java.io.File
import java.io.IOException
import java.security.MessageDigest
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

class MainActivity : ComponentActivity() {
    private val store by lazy { Store(this) }
    private val data get() = (application as EtheriaApplication).data

    private val askNotifications = registerForActivityResult(ActivityResultContracts.RequestPermission()) {}
    private val pickFolder = registerForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri -> uri?.let { import(it, true) } }
    private val pickZip = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> uri?.let { import(it, false) } }
    private val pickMod: ActivityResultLauncher<Array<String>> = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> uri?.let { u -> onFile { contentResolver.openInputStream(u)?.use { platform.workspace.mods.install(nameOf(u) ?: "mod.zip", it) } ?: throw IOException(u.toString()) } } }

    private var fileDone: (String?) -> Unit = {}
    private var leaving: File? = null
    private val pickMap: ActivityResultLauncher<Array<String>> = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> uri?.let { u -> onFile { contentResolver.openInputStream(u)?.use { platform.workspace.maps.import(nameOf(u) ?: "", it) } ?: throw IOException(u.toString()) } } }
    private val saveFile: ActivityResultLauncher<String> = registerForActivityResult(ActivityResultContracts.CreateDocument("application/octet-stream")) { uri ->
        val file = leaving
        if (uri != null && file != null) onFile { contentResolver.openOutputStream(uri)?.use { out -> file.inputStream().use { it.copyTo(out) } } ?: throw IOException(uri.toString()) }
    }

    private fun nameOf(uri: Uri): String? = contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null }

    /** Lê ou grava o arquivo escolhido e avisa quem pediu. */
    private fun onFile(work: () -> Unit) {
        val done = fileDone
        lifecycleScope.launch { done(withContext(Dispatchers.IO) { runCatching(work) }.exceptionOrNull()?.let { it.message ?: it.toString() }) }
    }

    private fun import(uri: Uri, folder: Boolean) {
        // A permissão dura até a cópia acabar, mesmo com esta tela fechada.
        if (folder) runCatching { contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION) }
        if (Build.VERSION.SDK_INT >= 33) askNotifications.launch(Manifest.permission.POST_NOTIFICATIONS)
        ImportService.start(this, uri, folder)
    }

    private val shown = MutableStateFlow(false)

    private val platform = object : Platform {
        override val appVersion: String = BuildConfig.VERSION_NAME
        override val isDesktop = false
        override val settings by lazy { Settings(store.settings) }
        override val workspace by lazy { Workspace(store.userDir) }

        @OptIn(ExperimentalTextApi::class)
        override val titleFont by lazy { FontFamily(Font("Cinzel.ttf", assets, FontWeight.Bold, variationSettings = FontVariation.Settings(FontVariation.weight(700)))) }
        override val bodyFont by lazy { FontFamily(Font("AlegreyaSans-Medium.ttf", assets, FontWeight.Medium), Font("AlegreyaSans-Bold.ttf", assets, FontWeight.Bold)) }

        override val dataState: StateFlow<DataState> get() = data.state
        override val importSources get() = listOf(
            ImportSource("folder", tr("Escolher a pasta", "Elegir la carpeta", "Choose the folder")),
            ImportSource("zip", tr("Escolher um .zip", "Elegir un .zip", "Choose a .zip")),
        )

        override fun startImport(sourceId: String) = if (sourceId == "zip") pickZip.launch(arrayOf("application/zip", "application/x-zip-compressed", "application/octet-stream")) else pickFolder.launch(null)
        override fun cancelImport() = data.cancel()
        override fun removeGameData() = data.remove()
        override fun rebuildCatalog() = data.refresh()

        override fun installMod(done: (String?) -> Unit) {
            fileDone = done
            pickMod.launch(arrayOf("application/zip", "application/x-zip-compressed", "application/octet-stream"))
        }

        override fun importMap(done: (String?) -> Unit) {
            fileDone = done
            pickMap.launch(arrayOf("*/*")) // o Android não conhece .scn
        }

        override fun exportFile(file: File, name: String, done: (String?) -> Unit) {
            fileDone = done
            leaving = file
            saveFile.launch(name)
        }

        override fun networking(room: String?) {
            if (room == null) RoomService.stop(this@MainActivity) else {
                if (Build.VERSION.SDK_INT >= 33) askNotifications.launch(Manifest.permission.POST_NOTIFICATIONS)
                // Sem o serviço a sala ainda funciona enquanto o aplicativo estiver à vista.
                runCatching { RoomService.start(this@MainActivity, room) }
            }
        }

        private var ears: WifiManager.MulticastLock? = null

        override fun listening(on: Boolean) {
            ears?.release()
            ears = if (on) RoomService.ears(this@MainActivity) else null
        }

        override fun play() = startActivity(Intent(this@MainActivity, GameActivity::class.java))
        override var onReturn: () -> Unit = {}

        override fun imageResource(name: String): ImageBitmap? = runCatching { assets.open(name).use { BitmapFactory.decodeStream(it).asImageBitmap() } }.getOrNull()
        override fun image(file: File): ImageBitmap? = runCatching { BitmapFactory.decodeFile(file.path)?.asImageBitmap() }.getOrNull()
        override fun copyText(text: String) = getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText("Etheria", text))

        private var voice: MediaPlayer? = null

        override fun playVoice(file: File?) {
            voice?.release()
            voice = null
            if (file == null) return
            // Com um formato que o aparelho não toca, a cena segue só com o texto.
            voice = runCatching { MediaPlayer().apply { setDataSource(file.path); prepare(); start() } }.getOrNull()
        }

        private var effect: MediaPlayer? = null

        override fun playSound(file: File, volume: Float) {
            effect?.release()
            effect = if (volume <= 0f || !shown.value) null else runCatching { MediaPlayer().apply { setDataSource(file.path); setVolume(volume, volume); prepare(); start() } }.getOrNull()
        }

        private var theme: MediaPlayer? = null
        private var themeVolume = 0f

        override fun playTheme(volume: Float) {
            themeVolume = volume
            tune()
        }

        /** Toca só com esta tela à vista: na partida quem cuida da música é o motor. */
        fun tune(leaving: Boolean = false) {
            val game = (dataState.value as? DataState.Ready)?.game
            if (leaving || game == null) theme?.release().also { theme = null }
            else if (!shown.value || themeVolume <= 0f) runCatching { theme?.pause() }
            else {
                val player = theme ?: runCatching {
                    GameFolder.theme(game)?.let { MediaPlayer().apply { setDataSource(it.path); isLooping = true; prepare() } }
                }.getOrNull()?.also { theme = it } ?: return
                val v = (themeVolume * 1.8f).coerceAtMost(1f) // o mesmo reforço do motor (kMusicBoost, em audio.cpp)
                // Se o sistema derrubou o tocador, o próximo pedido abre outro.
                runCatching { player.setVolume(v, v); player.start() }.onFailure { player.release(); theme = null }
            }
        }

        override val visible: StateFlow<Boolean> get() = shown

        override fun openSound(rate: Int, channels: Int): SoundOut? = runCatching {
            val layout = if (channels == 2) AudioFormat.CHANNEL_OUT_STEREO else AudioFormat.CHANNEL_OUT_MONO
            val track = AudioTrack.Builder()
                .setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_MOVIE).build())
                .setAudioFormat(AudioFormat.Builder().setSampleRate(rate).setChannelMask(layout).setEncoding(AudioFormat.ENCODING_PCM_16BIT).build())
                .setBufferSizeInBytes(maxOf(AudioTrack.getMinBufferSize(rate, layout, AudioFormat.ENCODING_PCM_16BIT), rate / 5 * channels * 2))
                .build()
            track.play()
            object : SoundOut {
                override val played get() = track.playbackHeadPosition.toLong() and 0xffffffffL

                override fun write(data: ShortArray, from: Int, count: Int) {
                    if (track.write(data, from, count) < count) throw IOException("som interrompido")
                }

                override fun pause() = track.pause()
                override fun resume() = track.play()
                override fun close() = track.release()
            }
        }.getOrNull()

        override fun picture(pixels: IntArray, width: Int, height: Int): ImageBitmap =
            Bitmap.createBitmap(pixels, width, height, Bitmap.Config.ARGB_8888).asImageBitmap()

        /** Os vídeos são largos: a tela deita e as barras do sistema somem até o fim deles. */
        override fun cinema(on: Boolean) {
            requestedOrientation = if (on) ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE else ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED
            val bars = WindowCompat.getInsetsController(window, window.decorView)
            bars.systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            if (on) bars.hide(WindowInsetsCompat.Type.systemBars()) else bars.show(WindowInsetsCompat.Type.systemBars())
            if (on) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        }

        override val updateDir: File get() = File(cacheDir, "updates").apply { mkdirs() }
        override fun pickUpdateAsset(release: ReleaseInfo): ReleaseAsset? = release.asset { it.endsWith(".apk") }
        override fun verifyUpdate(file: File) = verifyApk(file)
        override fun canInstallUpdates(): Boolean = packageManager.canRequestPackageInstalls()

        override fun requestInstallPermission() {
            runCatching { startActivity(Intent(AndroidSettings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:$packageName"))) }
        }

        override fun installUpdate(file: File) {
            val uri = FileProvider.getUriForFile(this@MainActivity, "$packageName.files", file)
            startActivity(
                Intent(Intent.ACTION_VIEW).setDataAndType(uri, "application/vnd.android.package-archive")
                    .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_ACTIVITY_NEW_TASK),
            )
        }
    }

    /** O sistema pode fechar esta tela enquanto se escolhe onde gravar. */
    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        leaving?.let { outState.putString("leaving", it.path) }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        platform.settings // carrega o idioma escolhido antes de qualquer texto
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)
        leaving = savedInstanceState?.getString("leaving")?.let(::File)
        setContent {
            val scope = rememberCoroutineScope()
            val state = remember { AppState(platform, scope) }
            // As barras do sistema seguem o tema do Etheria, não o do celular.
            val dark by state.dark.collectAsState()
            LaunchedEffect(dark) {
                val bars = if (dark) SystemBarStyle.dark(Color.TRANSPARENT) else SystemBarStyle.light(Color.TRANSPARENT, Color.TRANSPARENT)
                enableEdgeToEdge(bars, bars)
            }
            val screen by state.screen.collectAsState()
            val movie by state.movie.collectAsState()
            BackHandler(screen != Screen.HOME || movie != null) { if (movie != null) state.movieOver() else state.go(Screen.HOME) }
            EtheriaApp(state)
        }
    }

    override fun onPause() {
        super.onPause()
        shown.value = false
        platform.playVoice(null)
        platform.tune()
    }

    override fun onResume() {
        super.onResume()
        shown.value = true
        platform.onReturn()
        platform.tune()
    }

    override fun onDestroy() {
        platform.tune(leaving = true)
        super.onDestroy()
    }

    /** O APK baixado precisa ser deste aplicativo e ter a mesma assinatura do instalado. */
    private fun verifyApk(apk: File) {
        fun refuse(why: String): Nothing {
            apk.delete()
            throw IOException(why)
        }
        val flags = PackageManager.GET_SIGNING_CERTIFICATES
        val archive = packageManager.getPackageArchiveInfo(apk.path, flags)
            ?: refuse(tr("O arquivo baixado não é um APK válido", "El archivo descargado no es un APK válido", "The downloaded file is not a valid APK"))
        if (archive.packageName != packageName) refuse(tr("O APK é de outro aplicativo", "El APK es de otra aplicación", "The APK belongs to another app"))
        val new = signatures(archive)
        if (new.isEmpty() || new != signatures(packageManager.getPackageInfo(packageName, flags))) {
            refuse(tr("Assinatura diferente da instalada: atualização recusada", "Firma distinta de la instalada: actualización rechazada", "Signature differs from the installed one: update refused"))
        }
    }

    private fun signatures(info: PackageInfo): Set<String> {
        val signing = info.signingInfo ?: return emptySet()
        val all = if (signing.hasMultipleSigners()) signing.apkContentsSigners else signing.signingCertificateHistory
        return all.orEmpty().map { s -> MessageDigest.getInstance("SHA-256").digest(s.toByteArray()).joinToString("") { "%02x".format(it) } }.toSet()
    }
}
