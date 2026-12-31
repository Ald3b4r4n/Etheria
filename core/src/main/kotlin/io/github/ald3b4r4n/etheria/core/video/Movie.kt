package io.github.ald3b4r4n.etheria.core.video

import io.github.ald3b4r4n.etheria.core.campaign.CampaignData
import io.github.ald3b4r4n.etheria.core.campaign.Episode
import io.github.ald3b4r4n.etheria.core.tr
import java.io.File

/** Um vídeo da cópia do jogador, com a narração e as legendas da cena de mesmo nome. */
class Movie(val name: String, val file: File, val scene: Episode?) {
    val title: String get() = title(name)

    /** O segundo que melhor resume o vídeo, para a miniatura. */
    val still: Int get() = when (name) { "Logo" -> 15; "Episode5", "Episode6", "Episode7" -> 14; "Episode8" -> 8; else -> 5 }

    companion object {
        /** Os vídeos do jogo, na ordem da história. */
        val NAMES = listOf("Logo", "Intro") + (1..8).map { "Episode$it" }

        /** Os que abrem o programa. */
        val OPENING = NAMES.take(2)

        fun title(name: String): String = when (name) {
            "Logo" -> tr("Logotipo", "Logotipo", "Logo")
            "Intro" -> tr("Abertura", "Apertura", "Opening")
            else -> name.removePrefix("Episode").let { tr("Episódio $it", "Episodio $it", "Episode $it") }
        }

        /** O vídeo [name] desta cópia do jogo; nulo se a pasta Video não veio nela. */
        fun of(game: File, name: String): Movie? =
            CampaignData.find(game, "Video/$name.bik")?.takeIf { it.isFile }?.let { Movie(name, it, CampaignData.episode(game, name)) }

        fun all(game: File): List<Movie> = NAMES.mapNotNull { of(game, it) }
    }
}
