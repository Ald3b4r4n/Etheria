package io.github.ald3b4r4n.etheria.game

import android.os.Build
import android.os.Bundle
import android.view.KeyEvent
import android.view.WindowManager
import android.window.OnBackInvokedDispatcher
import io.github.ald3b4r4n.etheria.android.Store
import kotlin.system.exitProcess
import org.libsdl.app.SDLActivity

/** A partida: a atividade do SDL rodando o motor (libmain.so), num processo só dela. */
class GameActivity : SDLActivity() {
    private val store by lazy { Store(this) }

    override fun getLibraries(): Array<String> = arrayOf("SDL2", "main")

    override fun getArguments(): Array<String> = arrayOf(
        "--data", store.gameDir.absolutePath, "--user", store.userDir.absolutePath, "--set", "ui.inset=${cutout()}",
    )

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        fastestMode()
        if (Build.VERSION.SDK_INT >= 33) {
            onBackInvokedDispatcher.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT) {
                onNativeKeyDown(KeyEvent.KEYCODE_BACK)
                onNativeKeyUp(KeyEvent.KEYCODE_BACK)
            }
        }
    }

    override fun onDestroy() {
        super.onDestroy()
        // O processo termina com a partida: a próxima começa limpa.
        exitProcess(0)
    }

    /** Largura do furo da câmera, em pixels: a interface do jogo se afasta das laterais. */
    private fun cutout(): Int {
        val insets = if (Build.VERSION.SDK_INT >= 30) {
            windowManager.currentWindowMetrics.windowInsets.displayCutout
        } else {
            @Suppress("DEPRECATION") windowManager.defaultDisplay.cutout
        } ?: return 0
        return maxOf(insets.safeInsetLeft, insets.safeInsetRight, insets.safeInsetTop, insets.safeInsetBottom).coerceIn(0, 200)
    }

    /** A maior taxa de atualização da tela na resolução atual (120 Hz, quando existe). */
    private fun fastestMode() {
        val display = if (Build.VERSION.SDK_INT >= 30) display else @Suppress("DEPRECATION") windowManager.defaultDisplay
        val now = display?.mode ?: return
        val best = display.supportedModes.filter { it.physicalWidth == now.physicalWidth && it.physicalHeight == now.physicalHeight }.maxByOrNull { it.refreshRate } ?: return
        window.attributes = window.attributes.apply { preferredDisplayModeId = best.modeId }
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
    }
}
