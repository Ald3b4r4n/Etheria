package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.gestures.detectTransformGestures
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.MyLocation
import androidx.compose.material.icons.rounded.Remove
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.clipToBounds
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.Shadow
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Fill
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.input.pointer.PointerEventType
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.TextMeasurer
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.campaign.Campaign
import io.github.ald3b4r4n.etheria.core.campaign.CampaignState
import io.github.ald3b4r4n.etheria.core.campaign.DeedKind
import io.github.ald3b4r4n.etheria.core.campaign.attitude
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.components.CutShape
import io.github.ald3b4r4n.etheria.ui.components.rememberImage
import io.github.ald3b4r4n.etheria.ui.theme.Brand
import kotlin.math.max
import kotlinx.coroutines.launch

private const val WORLD = 1200f // lado do mapa-múndi, nas coordenadas dos lugares

/** O mapa-múndi: arrastar, aproximar com dois dedos ou com a roda, tocar num lugar. */
@Composable
fun WorldMap(catalog: Catalog, c: Campaign, s: CampaignState, selected: String, modifier: Modifier = Modifier, onSelect: (String) -> Unit) {
    val image = rememberImage(catalog.campaignArt("worldmap"))
    val measurer = rememberTextMeasurer(64)
    val here = c.data.places.getValue(s.place)
    val label = MaterialTheme.typography.labelMedium
    val scope = rememberCoroutineScope()
    val density = LocalDensity.current
    val pulse by rememberInfiniteTransition().animateFloat(0f, 1f, infiniteRepeatable(tween(1600, easing = LinearEasing), RepeatMode.Restart))
    val now by rememberUpdatedState(s)
    val pick by rememberUpdatedState(onSelect)

    BoxWithConstraints(modifier.clip(CutShape).clipToBounds().background(Color(0xFF00293F)).border(1.dp, Brand.GoldDark, CutShape)) {
        val view = with(density) { Size(maxWidth.toPx(), maxHeight.toPx()) }
        val least = max(view.width, view.height) / WORLD // o mapa sempre cobre a janela
        val most = max(least * 2, density.density * 2.2f)
        var zoom by remember(view) { mutableFloatStateOf((density.density * 0.95f).coerceIn(least, most)) }
        var center by remember { mutableStateOf(Offset(here.x.toFloat(), here.y.toFloat())) }
        fun fit(p: Offset): Offset {
            val hw = view.width / 2 / zoom
            val hh = view.height / 2 / zoom
            return Offset(if (hw * 2 >= WORLD) WORLD / 2 else p.x.coerceIn(hw, WORLD - hw), if (hh * 2 >= WORLD) WORLD / 2 else p.y.coerceIn(hh, WORLD - hh))
        }
        fun scaleBy(k: Float, at: Offset = Offset(view.width / 2, view.height / 2)) {
            val from = center + (at - Offset(view.width / 2, view.height / 2)) / zoom
            zoom = (zoom * k).coerceIn(least, most)
            center = fit(from - (at - Offset(view.width / 2, view.height / 2)) / zoom)
        }
        suspend fun glide(to: Offset) {
            val start = center
            Animatable(0f).animateTo(1f, tween(500)) { center = fit(start + (to - start) * value) }
        }
        LaunchedEffect(s.place, view) { glide(Offset(here.x.toFloat(), here.y.toFloat())) }

        Canvas(
            Modifier.fillMaxSize()
                .pointerInput(view) { detectTransformGestures { at, pan, k, _ -> scaleBy(k, at); center = fit(center - pan / zoom) } }
                .pointerInput(view) {
                    detectTapGestures { at ->
                        val p = fit(center) + (at - Offset(view.width / 2, view.height / 2)) / zoom
                        now.known.mapNotNull { c.data.places[it] }.minByOrNull { (Offset(it.x.toFloat(), it.y.toFloat()) - p).getDistanceSquared() }
                            ?.takeIf { (Offset(it.x.toFloat(), it.y.toFloat()) - p).getDistance() * zoom < 34.dp.toPx() }?.let { pick(it.code) }
                    }
                }
                .pointerInput(view) {
                    awaitPointerEventScope {
                        while (true) {
                            val e = awaitPointerEvent()
                            val wheel = e.changes.firstOrNull()?.scrollDelta?.y ?: 0f
                            if (e.type == PointerEventType.Scroll && wheel != 0f) scaleBy(if (wheel < 0) 1.15f else 1 / 1.15f, e.changes.first().position)
                        }
                    }
                },
        ) {
            val origin = fit(center) - Offset(size.width / 2, size.height / 2) / zoom
            fun at(x: Int, y: Int) = (Offset(x.toFloat(), y.toFloat()) - origin) * zoom
            if (image != null) {
                val k = image.width / WORLD
                val src = IntOffset((origin.x * k).toInt().coerceIn(0, image.width - 1), (origin.y * k).toInt().coerceIn(0, image.height - 1))
                val part = IntSize((size.width / zoom * k).toInt().coerceIn(1, image.width - src.x), (size.height / zoom * k).toInt().coerceIn(1, image.height - src.y))
                drawImage(image, src, part, dstSize = IntSize((part.width / k * zoom).toInt() + 2, (part.height / k * zoom).toInt() + 2), filterQuality = FilterQuality.High)
            }
            val places = s.known.mapNotNull { c.data.places[it] }
            val near = c.roads(s).associateBy { it.to }
            for (a in places) for (r in c.data.roads(a.code)) {
                if (r.to !in s.known || r.to < a.code) continue
                val b = c.data.places.getValue(r.to)
                val mine = a.code == s.place && b.code in near || b.code == s.place && a.code in near
                road(at(a.x, a.y), at(b.x, b.y), r.sea, mine)
            }
            for (p in places) {
                val spot = at(p.x, p.y)
                if (spot.x < -80.dp.toPx() || spot.y < -80.dp.toPx() || spot.x > size.width + 80.dp.toPx() || spot.y > size.height + 80.dp.toPx()) continue
                val mark = attitude(s.relation(p.owner)).color()
                val r = 8.dp.toPx()
                if (p.code == s.place) {
                    drawCircle(Brand.GoldLight.copy(alpha = 1 - pulse), r * (1.2f + pulse * 1.6f), spot, style = Stroke(2.dp.toPx()))
                    drawCircle(Brand.GoldLight, r * 1.5f, spot)
                }
                if (p.code == selected) drawCircle(Color.White, r * 1.75f, spot, style = Stroke(2.dp.toPx()))
                drawCircle(Color(0xFF1A1108), r * 1.2f, spot)
                drawCircle(mark, r, spot, style = if (p.code in s.visited) Fill else Stroke(3.dp.toPx()))
                // Um losango para os lugares já vistos onde ainda há uma batalha da história.
                if (p.code in s.visited && c.deeds(s, p.code).any { it.kind == DeedKind.BATTLE && !it.replayable }) diamond(spot + Offset(r * 1.3f, -r * 1.3f), 5.dp.toPx())
                name(measurer, p.name, label, spot, r, p.textY > p.y, p.code == s.place || p.code == selected)
            }
        }
        Column(Modifier.align(Alignment.TopEnd).padding(8.dp)) {
            MapButton(Icons.Rounded.MyLocation, tr("Onde estou", "Dónde estoy", "Where I am")) { scope.launch { glide(Offset(here.x.toFloat(), here.y.toFloat())) } }
            MapButton(Icons.Rounded.Add, tr("Aproximar", "Acercar", "Zoom in")) { scaleBy(1.3f) }
            MapButton(Icons.Rounded.Remove, tr("Afastar", "Alejar", "Zoom out")) { scaleBy(1 / 1.3f) }
        }
    }
}

@Composable
private fun MapButton(icon: ImageVector, text: String, onClick: () -> Unit) {
    IconButton(onClick, Modifier.padding(3.dp).size(44.dp).clip(CutShape).background(Color.Black.copy(alpha = 0.55f)).border(1.dp, Brand.GoldDark, CutShape)) { Icon(icon, text, tint = Brand.GoldLight) }
}

private fun DrawScope.road(a: Offset, b: Offset, sea: Boolean, mine: Boolean) {
    val dash = PathEffect.dashPathEffect(floatArrayOf(7.dp.toPx(), 6.dp.toPx()))
    val color = if (sea) Color(0xFF9FDCFF) else Color(0xFFF4D79A)
    drawLine(Color.Black.copy(alpha = 0.5f), a, b, (if (mine) 5 else 3.5f).toFloat().dp.toPx(), StrokeCap.Round, dash)
    drawLine(color.copy(alpha = if (mine) 1f else 0.5f), a, b, (if (mine) 2.6f else 1.6f).dp.toPx(), StrokeCap.Round, dash)
}

private fun DrawScope.diamond(at: Offset, r: Float) {
    val p = Path().apply { moveTo(at.x, at.y - r); lineTo(at.x + r, at.y); lineTo(at.x, at.y + r); lineTo(at.x - r, at.y); close() }
    drawPath(p, Brand.gold)
    drawPath(p, Color(0xFF2A1A05), style = Stroke(1.2.dp.toPx()))
}

private fun DrawScope.name(measurer: TextMeasurer, text: String, style: TextStyle, spot: Offset, r: Float, below: Boolean, strong: Boolean) {
    val t = measurer.measure(text, style.copy(color = if (strong) Brand.GoldLight else Color.White, fontSize = if (strong) 14.sp else 12.5.sp, shadow = Shadow(Color.Black, Offset(0f, 1.5f), 6f)), maxLines = 1)
    val at = Offset(spot.x - t.size.width / 2f, if (below) spot.y + r * 1.9f else spot.y - r * 1.9f - t.size.height)
    drawRect(Color.Black.copy(alpha = 0.38f), at - Offset(4.dp.toPx(), 0f), Size(t.size.width + 8.dp.toPx(), t.size.height.toFloat()))
    drawText(t, topLeft = at)
}
