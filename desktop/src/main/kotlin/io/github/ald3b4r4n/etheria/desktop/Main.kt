package io.github.ald3b4r4n.etheria.desktop

import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.DpSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Window
import androidx.compose.ui.window.WindowPosition
import androidx.compose.ui.window.application
import androidx.compose.ui.window.rememberWindowState
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.EtheriaApp
import java.awt.Dimension
import java.awt.Frame
import java.awt.event.WindowStateListener

/** `Etheria.exe [--game PASTA]`: com a pasta do jogo já escolhida (RecompLauncher, atalhos). */
fun main(args: Array<String>) {
    val game = args.indexOf("--game").takeIf { it >= 0 }?.let { args.getOrNull(it + 1) }
    application {
        var frame: Frame? = null
        var app: AppState? = null
        val platform = remember { DesktopPlatform(game) { frame } }
        Window(
            onCloseRequest = {
                if (app?.online?.leave() == true) Thread.sleep(200) // o recado de que a sala acabou ainda está saindo
                exitApplication()
            },
            state = rememberWindowState(size = DpSize(1240.dp, 800.dp), position = WindowPosition.PlatformDefault),
            title = "Etheria",
            icon = painterResource("emblem.png"),
        ) {
            frame = window
            window.minimumSize = Dimension(420, 560)
            DisposableEffect(window) {
                val watch = WindowStateListener { e -> platform.hidden = e.newState and Frame.ICONIFIED != 0 }
                window.addWindowStateListener(watch)
                onDispose { window.removeWindowStateListener(watch) }
            }
            val scope = rememberCoroutineScope()
            val state = remember { AppState(platform, scope).also { app = it } }
            EtheriaApp(state)
        }
    }
}
