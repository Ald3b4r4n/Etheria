package io.github.ald3b4r4n.etheria.game

import androidx.annotation.Keep

/** Ponte com o motor fora da partida (engine/src/android.cpp). */
@Keep
object Engine {
    init {
        System.loadLibrary("SDL2")
        System.loadLibrary("main")
    }

    /** Escreve em [out] os mapas, as raças e as imagens que o aplicativo mostra. Devolve "" ou o erro. */
    @JvmStatic
    external fun exportCatalog(data: String, user: String, out: String): String
}
