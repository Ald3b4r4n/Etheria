package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.focusable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Movie
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.Shadow
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.KeyEventType
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.input.key.type
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.core.video.BinkFile
import io.github.ald3b4r4n.etheria.core.video.BinkImage
import io.github.ald3b4r4n.etheria.core.video.Movie
import io.github.ald3b4r4n.etheria.core.video.MoviePlayer
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.Platform
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
import io.github.ald3b4r4n.etheria.ui.components.CardShape
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import io.github.ald3b4r4n.etheria.ui.theme.Brand
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext

/** Um vídeo do jogo original em tela cheia, com as falas no idioma escolhido. Um toque pausa; Esc ou o botão pulam. */
@Composable
fun MovieScreen(state: AppState, movie: Movie) {
    val platform = state.platform
    val visible by platform.visible.collectAsState()
    var held by remember(movie) { mutableStateOf(false) }
    var frame by remember(movie) { mutableStateOf<ImageBitmap?>(null) }
    var line by remember(movie) { mutableStateOf<String?>(null) }
    val player = remember(movie) {
        fun volume(key: String, default: Float) = (state.config.value[key]?.toFloatOrNull() ?: default).coerceIn(0f, 1f)
        MoviePlayer(movie, volume("audio.effects", 0.8f), volume("audio.voices", 0.9f), platform::openSound)
    }
    val focus = remember { FocusRequester() }
    LaunchedEffect(held, visible) { player.paused = held || !visible }
    LaunchedEffect(movie) {
        focus.requestFocus()
        try {
            player.play { pixels, w, h ->
                frame = platform.picture(pixels, w, h)
                line = player.caption()
            }
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            state.toast(e.message ?: movie.file.name)
        }
        state.movieOver()
    }
    DisposableEffect(Unit) {
        platform.cinema(true)
        onDispose { platform.cinema(false) }
    }
    BoxWithConstraints(
        Modifier.fillMaxSize().background(Color.Black).focusRequester(focus)
            .onPreviewKeyEvent { e ->
                when {
                    e.type != KeyEventType.KeyDown -> false
                    e.key == Key.Escape || e.key == Key.Enter || e.key == Key.NumPadEnter -> { state.movieOver(); true }
                    e.key == Key.Spacebar -> { held = !held; true }
                    else -> false
                }
            }
            .focusable().clickable(remember { MutableInteractionSource() }, null) { held = !held },
        contentAlignment = Alignment.Center,
    ) {
        val words = MaterialTheme.typography.bodyLarge.copy(fontSize = 21.sp, lineHeight = 27.sp, textAlign = TextAlign.Center, color = Brand.GoldLight, shadow = Shadow(Color.Black, Offset(0f, 2f), 6f))
        val upright = maxHeight > maxWidth
        frame?.let { Image(it, movie.title, Modifier.fillMaxSize(), contentScale = ContentScale.Fit, filterQuality = FilterQuality.High) }
        Box(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeDrawing)) {
            line?.let {
                Text(
                    it, style = words,
                    modifier = Modifier.align(Alignment.BottomCenter).padding(start = 24.dp, end = 24.dp, bottom = if (upright) 110.dp else 26.dp).widthIn(max = 760.dp)
                        .background(Color.Black.copy(alpha = 0.45f), CardShape).padding(horizontal = 16.dp, vertical = 8.dp),
                )
            }
            if (held) Icon(Icons.Rounded.PlayArrow, tr("Continuar", "Continuar", "Resume"), Modifier.align(Alignment.Center).size(96.dp).background(Color.Black.copy(alpha = 0.5f), CardShape), tint = Brand.GoldLight)
            OutlineButton(tr("Pular", "Saltar", "Skip"), { state.movieOver() }, Modifier.align(if (upright) Alignment.BottomCenter else Alignment.TopEnd).padding(24.dp), onDark = true)
        }
    }
}

/** Os vídeos da cópia do jogador, para rever quando quiser. */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun MovieShelf(state: AppState) {
    val data by state.platform.dataState.collectAsState()
    val game = (data as? DataState.Ready)?.game ?: return
    val movies = remember(game, data) { Movie.all(game) }
    SectionTitle(tr("Vídeos", "Videos", "Videos"))
    if (movies.isEmpty()) {
        EtheriaCard(Modifier.fillMaxWidth()) {
            Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                CardHeader(Icons.Rounded.Movie, tr("Sua cópia está sem os vídeos", "Tu copia no tiene los videos", "Your copy has no videos"),
                    if (state.platform.isDesktop) tr("Falta a pasta Video dentro da pasta do jogo.", "Falta la carpeta Video dentro de la carpeta del juego.", "The Video folder is missing from the game folder.")
                    else tr("As versões antigas do Etheria não copiavam a pasta Video. Escolha a pasta do jogo de novo: só entra o que falta (84 MB).", "Las versiones antiguas de Etheria no copiaban la carpeta Video. Elige otra vez la carpeta del juego: solo se copia lo que falta (84 MB).", "Older versions of Etheria did not copy the Video folder. Pick the game folder again: only what is missing gets copied (84 MB)."))
                Sources(state)
            }
        }
        return
    }
    Muted(tr("Os vídeos do jogo original, lidos da sua cópia, com a narração e as falas no seu idioma. Os episódios contam a campanha até o fim.", "Los videos del juego original, leídos de tu copia, con la narración y los textos en tu idioma. Los episodios cuentan la campaña hasta el final.", "The original game's videos, read from your copy, with the narration and captions. The episodes tell the campaign to its end."))
    BoxWithConstraints(Modifier.fillMaxWidth()) {
        val columns = if (maxWidth < 420.dp) 2 else if (maxWidth < 760.dp) 3 else 5
        val width = (maxWidth - 10.dp * (columns - 1)) / columns - 1.dp
        FlowRow(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalArrangement = Arrangement.spacedBy(10.dp), maxItemsInEachRow = columns) {
            movies.forEach { m ->
                Column(Modifier.width(width).clip(CardShape).clickable { state.watch(listOf(m)) }) {
                    val still = rememberStill(state.platform, m)
                    Box(Modifier.fillMaxWidth().aspectRatio(16f / 9).clip(CardShape).background(Color.Black).border(1.dp, Brand.gold, CardShape), contentAlignment = Alignment.Center) {
                        if (still != null) Image(still, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
                        Icon(Icons.Rounded.PlayArrow, null, Modifier.size(38.dp).background(Color.Black.copy(alpha = 0.45f), CardShape), tint = Brand.GoldLight)
                    }
                    Spacer(Modifier.height(4.dp))
                    Text(m.title, Modifier.fillMaxWidth().padding(bottom = 6.dp), style = MaterialTheme.typography.titleSmall, textAlign = TextAlign.Center)
                }
            }
        }
    }
}

/** Uma imagem de dentro do vídeo. Só o primeiro quadro é inteiro: para chegar a outro, passa por todos antes. */
@Composable
private fun rememberStill(platform: Platform, movie: Movie): ImageBitmap? {
    val image by produceState(Stills.done[movie.file.path], movie.file.path) {
        if (value == null) value = withContext(Dispatchers.Default) {
            // Um de cada vez, para a tela aparecer logo e continuar leve.
            Stills.turn.withLock {
                Stills.done[movie.file.path] ?: runCatching {
                    BinkFile(movie.file).use { file ->
                        val picture = BinkImage(file.width, file.height)
                        for (i in 0..minOf((movie.still * file.rate).toInt(), file.frames - 1)) picture.decode(file.image(i))
                        val pixels = IntArray(file.width * file.height).also(picture::colors)
                        platform.picture(pixels, file.width, file.height)
                    }
                }.getOrNull()?.also { Stills.done[movie.file.path] = it }
            }
        }
    }
    return image
}

private object Stills {
    val done = java.util.concurrent.ConcurrentHashMap<String, ImageBitmap>()
    val turn = Mutex()
}
