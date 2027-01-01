package io.github.ald3b4r4n.etheria.ui.components

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.DeleteOutline
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.FilterChip
import androidx.compose.material3.FilterChipDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.rotate
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.GameMap
import io.github.ald3b4r4n.etheria.core.MapFile
import io.github.ald3b4r4n.etheria.core.MapShelf
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.Platform
import io.github.ald3b4r4n.etheria.ui.theme.Brand
import io.github.ald3b4r4n.etheria.ui.theme.LocalEtheriaColors
import java.io.File
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

val LocalPlatform = staticCompositionLocalOf<Platform?> { null }

/** Heróis recriados (os do aplicativo) ou os originais (os da cópia do jogador). */
val LocalRemade = staticCompositionLocalOf { true }

/** O mesmo para os retratos dos personagens da história. */
val LocalFaces = staticCompositionLocalOf { true }

/** Cantos cortados, como as molduras do jogo. */
val CutShape = CutCornerShape(8.dp)
val CardShape = CutCornerShape(12.dp)

@Composable
fun EtheriaCard(modifier: Modifier = Modifier, highlight: Boolean = false, content: @Composable ColumnScope.() -> Unit) {
    val c = LocalEtheriaColors.current
    Column(
        modifier.clip(CardShape)
            .background(if (highlight) MaterialTheme.colorScheme.primaryContainer else c.card)
            .border(1.dp, if (highlight) MaterialTheme.colorScheme.primary.copy(alpha = 0.6f) else c.cardBorder, CardShape),
        content = content,
    )
}

/** Uma tela de rolagem com a largura limitada, para não esticar no PC. */
@Composable
fun Page(maxWidth: Dp = 900.dp, content: @Composable ColumnScope.() -> Unit) {
    Box(Modifier.fillMaxSize(), contentAlignment = Alignment.TopCenter) {
        Column(
            Modifier.widthIn(max = maxWidth).fillMaxSize().verticalScroll(rememberScrollState()).padding(16.dp),
            verticalArrangement = Arrangement.spacedBy(14.dp),
            content = content,
        )
    }
}

@Composable
fun SectionTitle(text: String, modifier: Modifier = Modifier) {
    Row(modifier.padding(top = 6.dp), verticalAlignment = Alignment.CenterVertically) {
        Box(Modifier.size(9.dp).rotate(45f).background(Brand.gold))
        Spacer(Modifier.width(12.dp))
        Text(text, style = MaterialTheme.typography.titleLarge)
    }
}

@Composable
fun IconBadge(icon: ImageVector, tint: Color = MaterialTheme.colorScheme.primary, size: Dp = 42.dp) {
    Box(Modifier.size(size).clip(CutShape).background(tint.copy(alpha = 0.16f)), contentAlignment = Alignment.Center) {
        Icon(icon, null, tint = tint, modifier = Modifier.size(size * 0.55f))
    }
}

/** Ícone, título e explicação: o começo da maioria dos cartões. */
@Composable
fun CardHeader(icon: ImageVector, title: String, subtitle: String?, tint: Color = MaterialTheme.colorScheme.primary, trailing: @Composable RowScope.() -> Unit = {}) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        IconBadge(icon, tint)
        Spacer(Modifier.width(14.dp))
        Column(Modifier.weight(1f)) {
            Text(title, style = MaterialTheme.typography.titleMedium)
            if (!subtitle.isNullOrEmpty()) Muted(subtitle)
        }
        trailing()
    }
}

@Composable
fun Muted(text: String, modifier: Modifier = Modifier) =
    Text(text, modifier, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)

@Composable
fun SwitchRow(title: String, subtitle: String?, checked: Boolean, onChange: (Boolean) -> Unit) {
    Row(
        Modifier.fillMaxWidth().clickable { onChange(!checked) }.padding(horizontal = 18.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            Text(title, style = MaterialTheme.typography.titleSmall)
            if (subtitle != null) Muted(subtitle)
        }
        Spacer(Modifier.width(12.dp))
        Switch(checked, onChange)
    }
}

/** Lista que abre por cima da tela, com o contorno que a separa do cartão de baixo. */
@Composable
fun Menu(open: Boolean, onClose: () -> Unit, content: @Composable ColumnScope.() -> Unit) =
    DropdownMenu(open, onClose, shape = CutCornerShape(6.dp), containerColor = MaterialTheme.colorScheme.surfaceContainerHigh, border = BorderStroke(1.dp, MaterialTheme.colorScheme.outline), content = content)

/** Botão pequeno que abre uma lista. */
@Composable
fun <T> Picker(text: String, options: List<Pair<T, String>>, onPick: (T) -> Unit) {
    var open by remember { mutableStateOf(false) }
    Box {
        Text(
            text,
            Modifier.clip(CutCornerShape(5.dp)).background(MaterialTheme.colorScheme.surfaceContainerHighest).border(1.dp, MaterialTheme.colorScheme.outline, CutCornerShape(5.dp))
                .clickable { open = true }.padding(horizontal = 10.dp, vertical = 10.dp),
            style = MaterialTheme.typography.labelMedium, maxLines = 1,
        )
        Menu(open, { open = false }) {
            options.forEach { (v, label) ->
                DropdownMenuItem({ Text(label) }, {
                    open = false
                    onPick(v)
                })
            }
        }
    }
}

/** Uma opção com a lista de valores à direita. */
@Composable
fun <T> PickRow(title: String, subtitle: String?, options: List<Pair<T, String>>, selected: T, onPick: (T) -> Unit) {
    Row(Modifier.fillMaxWidth().padding(horizontal = 18.dp, vertical = 7.dp), verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f)) {
            Text(title, style = MaterialTheme.typography.titleSmall)
            if (subtitle != null) Muted(subtitle)
        }
        Spacer(Modifier.width(12.dp))
        Picker(options.firstOrNull { it.first == selected }?.second.orEmpty(), options, onPick)
    }
}

/** Controle deslizante que só grava quando o dedo solta. */
@Composable
fun SliderRow(title: String, value: Float, range: ClosedFloatingPointRange<Float>, text: (Float) -> String, onChange: (Float) -> Unit) {
    var live by remember(value) { mutableStateOf(value) }
    Column(Modifier.fillMaxWidth().padding(horizontal = 18.dp, vertical = 6.dp)) {
        Row {
            Text(title, Modifier.weight(1f), style = MaterialTheme.typography.titleSmall)
            Text(text(live), style = MaterialTheme.typography.titleSmall, color = MaterialTheme.colorScheme.primary)
        }
        Slider(
            live, { live = it }, valueRange = range, onValueChangeFinished = { onChange(live) },
            colors = SliderDefaults.colors(inactiveTrackColor = MaterialTheme.colorScheme.surfaceContainerHighest),
        )
    }
}

/** Escolha única entre opções, como fichas que quebram linha (bom no celular e no PC). */
@Composable
fun <T> ChoiceChips(label: String?, options: List<Pair<T, String>>, selected: T, modifier: Modifier = Modifier, onSelect: (T) -> Unit) =
    ToggleChips(label, options, setOf(selected), modifier, onSelect)

/** As mesmas fichas, com quantas ligadas se quiser. */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun <T> ToggleChips(label: String?, options: List<Pair<T, String>>, selected: Set<T>, modifier: Modifier = Modifier, onSelect: (T) -> Unit) {
    Column(modifier.fillMaxWidth().padding(horizontal = 18.dp, vertical = 8.dp)) {
        if (label != null) {
            Text(label, style = MaterialTheme.typography.titleSmall)
            Spacer(Modifier.height(4.dp))
        }
        FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            options.forEach { (value, text) ->
                FilterChip(
                    selected = value in selected,
                    onClick = { onSelect(value) },
                    label = { Text(text) },
                    shape = CutCornerShape(6.dp),
                    colors = FilterChipDefaults.filterChipColors(
                        selectedContainerColor = MaterialTheme.colorScheme.primary,
                        selectedLabelColor = MaterialTheme.colorScheme.onPrimary,
                    ),
                )
            }
        }
    }
}

@Composable
fun GoldProgressBar(progress: Float, modifier: Modifier = Modifier, indeterminate: Boolean = false) {
    Box(modifier.fillMaxWidth().height(10.dp).clip(RoundedCornerShape(5.dp)).background(LocalEtheriaColors.current.track)) {
        if (indeterminate) {
            val shift by rememberInfiniteTransition().animateFloat(0f, 1f, infiniteRepeatable(tween(1300, easing = LinearEasing), RepeatMode.Restart))
            Box(Modifier.fillMaxSize().background(Brush.horizontalGradient(listOf(Color.Transparent, Brand.Gold, Color.Transparent), shift * 1200f - 300f, shift * 1200f + 100f)))
        } else {
            Box(Modifier.fillMaxHeight().fillMaxWidth(progress.coerceIn(0f, 1f)).background(Brand.gold))
        }
    }
}

/** O emblema: espadas cruzadas atrás do cristal, igual ao ícone do aplicativo. */
@Composable
fun Emblem(size: Dp, modifier: Modifier = Modifier) {
    val art = rememberArt("emblem.png")
    if (art != null) Image(art, null, modifier.size(size)) else Spacer(modifier.size(size))
}

/** Botão principal: placa de ouro com moldura. */
@Composable
fun GoldButton(text: String, onClick: () -> Unit, modifier: Modifier = Modifier, enabled: Boolean = true, icon: ImageVector? = null, subtitle: String? = null) {
    val alpha = if (enabled) 1f else 0.45f
    Row(
        modifier.heightIn(min = 56.dp).clip(CardShape)
            .background(Brand.gold, alpha = alpha)
            .border(2.dp, Brush.verticalGradient(listOf(Color(0xFFFFF5D8), Color(0xFF5F3D0C))), CardShape)
            .clickable(enabled = enabled, onClick = onClick)
            .padding(horizontal = 24.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.Center,
    ) {
        if (icon != null) {
            Icon(icon, null, tint = Brand.Ink.copy(alpha = alpha), modifier = Modifier.size(26.dp))
            Spacer(Modifier.width(10.dp))
        }
        Column {
            Text(text, style = MaterialTheme.typography.titleLarge, color = Brand.Ink.copy(alpha = alpha))
            if (subtitle != null) Text(subtitle, style = MaterialTheme.typography.bodySmall, color = Brand.Ink.copy(alpha = 0.8f * alpha))
        }
    }
}

/** Botão secundário: contorno de ouro sobre fundo escuro ou claro. */
@Composable
fun OutlineButton(text: String, onClick: () -> Unit, modifier: Modifier = Modifier, enabled: Boolean = true, icon: ImageVector? = null, onDark: Boolean = false) {
    val alpha = if (enabled) 1f else 0.45f
    val tint = (if (onDark) Brand.GoldLight else MaterialTheme.colorScheme.primary).copy(alpha = alpha)
    Row(
        modifier.heightIn(min = 46.dp).clip(CutShape)
            .background(if (onDark) Color.Black.copy(alpha = 0.45f) else Color.Transparent)
            .border(1.5.dp, tint, CutShape)
            .clickable(enabled = enabled, onClick = onClick)
            .padding(horizontal = 18.dp, vertical = 9.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.Center,
    ) {
        if (icon != null) {
            Icon(icon, null, tint = tint, modifier = Modifier.size(20.dp))
            Spacer(Modifier.width(8.dp))
        }
        Text(text, style = MaterialTheme.typography.titleSmall, color = tint)
    }
}

/** Para o que não tem volta: apagar campanha, herói, partida. */
@Composable
fun DangerButton(text: String, onClick: () -> Unit, modifier: Modifier = Modifier) {
    val tint = MaterialTheme.colorScheme.error
    Row(
        modifier.heightIn(min = 46.dp).clip(CutShape).border(1.5.dp, tint, CutShape).clickable(onClick = onClick).padding(horizontal = 18.dp, vertical = 9.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.Center,
    ) {
        Icon(Icons.Rounded.DeleteOutline, null, tint = tint, modifier = Modifier.size(20.dp))
        Spacer(Modifier.width(8.dp))
        Text(text, style = MaterialTheme.typography.titleSmall, color = tint)
    }
}

@Composable
fun ConfirmDialog(title: String, text: String, action: String, onDismiss: () -> Unit, onConfirm: () -> Unit) {
    AlertDialog(
        onDismissRequest = onDismiss,
        shape = CardShape,
        title = { Text(title) },
        text = { Text(text) },
        confirmButton = { TextButton({ onDismiss(); onConfirm() }) { Text(action, color = MaterialTheme.colorScheme.error) } },
        dismissButton = { TextButton(onDismiss) { Text(tr("Cancelar", "Cancelar", "Cancel")) } },
    )
}

/** Uma imagem do aplicativo (assets no Android, recursos no Windows). */
@Composable
fun rememberArt(name: String): ImageBitmap? {
    val platform = LocalPlatform.current
    return remember(name) { platform?.imageResource(name) }
}

/** Uma imagem do catálogo (extraída da cópia do jogador), lida fora da linha da interface. */
@Composable
fun rememberImage(file: File?): ImageBitmap? {
    val platform = LocalPlatform.current
    val image by produceState<ImageBitmap?>(null, file, file?.lastModified()) {
        value = if (file == null) null else withContext(Dispatchers.IO) { ImageCache.get(file) { platform?.image(it) } }
    }
    return image
}

/** Uma imagem do próprio aplicativo, também fora da linha da interface. */
@Composable
fun rememberPainting(name: String?): ImageBitmap? {
    val platform = LocalPlatform.current
    val image by produceState<ImageBitmap?>(null, name) {
        value = if (name == null) null else withContext(Dispatchers.IO) { ImageCache.get("*$name") { platform?.imageResource(name) } }
    }
    return image
}

private object ImageCache {
    private val map = object : LinkedHashMap<String, ImageBitmap>(64, 0.75f, true) {
        override fun removeEldestEntry(eldest: MutableMap.MutableEntry<String, ImageBitmap>) = size > 160
    }

    fun get(file: File, load: (File) -> ImageBitmap?) = get("${file.path}:${file.lastModified()}") { load(file) }

    fun get(key: String, load: () -> ImageBitmap?): ImageBitmap? {
        synchronized(map) { map[key] }?.let { return it }
        return load()?.also { synchronized(map) { map[key] = it } }
    }
}

/** Um pedaço de uma folha de imagens, com a moldura fina das outras. As medidas são as da folha. */
@Composable
fun SheetImage(file: File?, x: Int, y: Int, w: Int, h: Int, height: Dp, modifier: Modifier = Modifier, border: Color = Brand.GoldDark) {
    val image = rememberImage(file)
    Canvas(
        modifier.size(height * w / h, height).clip(CutCornerShape(5.dp)).background(Color.Black).border(1.dp, border, CutCornerShape(5.dp)),
    ) {
        if (image != null && x >= 0 && y >= 0 && x + w <= image.width && y + h <= image.height) {
            drawImage(image, IntOffset(x, y), IntSize(w, h), dstSize = IntSize(size.width.toInt(), size.height.toInt()), filterQuality = FilterQuality.Medium)
        }
    }
}

/** Janela que ocupa quase a tela toda no celular e fica no meio no PC. */
@Composable
fun FullDialog(onDismiss: () -> Unit, maxWidth: Dp = 860.dp, content: @Composable () -> Unit) {
    Dialog(onDismiss, DialogProperties(usePlatformDefaultWidth = false)) {
        Surface(
            Modifier.padding(12.dp).widthIn(max = maxWidth).fillMaxWidth().heightIn(max = 760.dp),
            shape = CardShape, color = MaterialTheme.colorScheme.surfaceContainer, border = BorderStroke(1.dp, Brand.gold), content = content,
        )
    }
}

/** Imagem do catálogo dentro de uma moldura fina. */
@Composable
fun Framed(file: File?, size: Dp, modifier: Modifier = Modifier, border: Color = Brand.GoldDark, contentScale: ContentScale = ContentScale.Fit) =
    Framed(rememberImage(file), size, modifier, border, contentScale)

/** O minimapa de [map]: o da cópia do jogo já vem pronto no catálogo; o de um mapa do jogador sai do arquivo dele. */
@Composable
fun MapImage(catalog: Catalog, map: GameMap, size: Dp, modifier: Modifier = Modifier) {
    if (!map.mine) return Framed(catalog.mapImage(map), size, modifier, contentScale = ContentScale.FillBounds)
    val platform = LocalPlatform.current
    val file = map.own ?: catalog.shelf?.let { File(it.dir, map.file.drop(1) + MapShelf.DRAFT) }
    val image by produceState<ImageBitmap?>(null, file, map.mark) {
        value = withContext(Dispatchers.IO) {
            ImageCache.get("*map:${map.mark}") { runCatching { MapFile.read(file!!.readBytes())?.picture()?.let { platform?.picture(it, MapFile.MINI, MapFile.MINI) } }.getOrNull() }
        }
    }
    Framed(image, size, modifier, Brand.GoldDark, ContentScale.FillBounds)
}

/** O retrato do herói da raça: o recriado ou o da cópia do jogador, conforme a opção em Ajustes. */
@Composable
fun RaceImage(catalog: Catalog?, race: String, size: Dp, modifier: Modifier = Modifier, border: Color = Brand.GoldDark) {
    val art = if (LocalRemade.current && race.isNotEmpty()) rememberPainting("heroes/${race}_face.jpg") else null
    if (art != null) Framed(art, size, modifier, border, ContentScale.Crop) else Framed(catalog?.raceImage(race), size, modifier, border)
}

/** O retrato [n] da história: o recriado, se houver e a opção pedir, ou o da cópia do jogador. */
@Composable
fun StoryFace(catalog: Catalog, n: Int, size: Dp, modifier: Modifier = Modifier, border: Color = Brand.GoldDark) {
    val art = if (LocalFaces.current) rememberPainting("story/Portrait${"$n".padStart(2, '0')}.jpg") else null
    Framed(art ?: rememberImage(catalog.portrait(n)), size, modifier, border, ContentScale.Crop)
}

@Composable
private fun Framed(image: ImageBitmap?, size: Dp, modifier: Modifier, border: Color, contentScale: ContentScale) {
    Box(
        modifier.size(size).clip(CutCornerShape(5.dp))
            .background(Brush.verticalGradient(listOf(Color(0xFF3A2C20), Color(0xFF14100C))))
            .border(1.dp, border, CutCornerShape(5.dp)),
        contentAlignment = Alignment.Center,
    ) { if (image != null) Image(image, null, Modifier.fillMaxSize(), contentScale = contentScale) }
}
