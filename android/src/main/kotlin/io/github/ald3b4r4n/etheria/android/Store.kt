package io.github.ald3b4r4n.etheria.android

import android.content.Context
import java.io.File

/** Onde cada coisa fica no celular. */
class Store(context: Context) {
    /** A cópia dos arquivos do jogo, só do aplicativo. */
    val gameDir = File(context.filesDir, "game")
    val catalogDir = File(context.filesDir, "catalog")

    /** Herói, saves, mods e opções: a pasta que aparece ao ligar o celular no PC. */
    val userDir: File = (context.getExternalFilesDir(null) ?: File(context.filesDir, "user")).apply { mkdirs() }
    val settings = File(context.filesDir, "launcher.properties")

    /** Só existe quando a cópia terminou inteira. */
    val marker = File(gameDir, ".completo")
    val catalogStamp = File(catalogDir, "versao.txt")
}
