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
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.MyLocation
import androidx.compose.material.icons.rounded.Remove
import androidx.compose.material.icons.rounded.Replay
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.clipToBounds
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.Shadow
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Fill
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.translate
import androidx.compose.ui.graphics.drawscope.withTransform
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.VectorPainter
import androidx.compose.ui.graphics.vector.rememberVectorPainter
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
import io.github.ald3b4r4n.etheria.core.campaign.Place
import io.github.ald3b4r4n.etheria.core.campaign.Replay
import io.github.ald3b4r4n.etheria.core.campaign.attitude
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.Trip
import io.github.ald3b4r4n.etheria.ui.components.CutShape
import io.github.ald3b4r4n.etheria.ui.components.LocalRemade
import io.github.ald3b4r4n.etheria.ui.components.rememberImage
import io.github.ald3b4r4n.etheria.ui.theme.Brand
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.atan2
import kotlin.math.exp
import kotlin.math.max
import kotlin.math.roundToInt
import kotlin.math.sin
import kotlinx.coroutines.launch

private const val WORLD = 1200f // lado do mapa-múndi, nas coordenadas dos lugares

/**
 * O mapa-múndi: arrastar, aproximar com dois dedos ou com a roda, tocar num lugar. Durante uma viagem a câmera
 * segue o herói, e qualquer toque chama [onSelect] (que apressa a chegada).
 */
@Composable
fun WorldMap(catalog: Catalog, c: Campaign, s: CampaignState, selected: String, trip: Trip?, modifier: Modifier = Modifier, onSelect: (String) -> Unit) {
    val image = rememberImage(catalog.campaignArt("worldmap"))
    val remade = LocalRemade.current
    val walker = rememberImage(remember(catalog, s.race, remade) { catalog.walk(raceLetter(s.race), remade) })
    val measurer = rememberTextMeasurer(64)
    val again = rememberVectorPainter(Icons.Rounded.Replay)
    // Nos lugares já vistos: se ainda há batalha de uma vez só, e se há alguma que dá para repetir.
    val marks = remember(c, s) { s.visited.associateWith { p -> c.deeds(s, p).filter { it.kind == DeedKind.BATTLE }.map { c.replay(p, it) != Replay.ONCE }.let { (false in it) to (true in it) } } }
    val here = c.data.places.getValue(s.place)
    val label = MaterialTheme.typography.labelMedium
    val scope = rememberCoroutineScope()
    val density = LocalDensity.current
    val pulse by rememberInfiniteTransition().animateFloat(0f, 1f, infiniteRepeatable(tween(1600, easing = LinearEasing), RepeatMode.Restart))
    val now by rememberUpdatedState(s)
    val pick by rememberUpdatedState(onSelect)
    val moving by rememberUpdatedState(trip)
    var clock by remember { mutableLongStateOf(0L) }

    BoxWithConstraints(modifier.clip(CutShape).clipToBounds().background(Color(0xFF00293F)).border(1.dp, Brand.GoldDark, CutShape)) {
        val view = with(density) { Size(maxWidth.toPx(), maxHeight.toPx()) }
        val least = max(view.width, view.height) / WORLD // o mapa sempre cobre a janela
        val most = max(least * 2, density.density * 2.2f)
        var asked by remember { mutableFloatStateOf(density.density * 0.95f) }
        val zoom by remember(least, most) { derivedStateOf { asked.coerceIn(least, most) } }
        // Para onde a câmera olha. Só se ajusta às bordas ao desenhar: a janela muda de tamanho durante a viagem.
        var center by remember { mutableStateOf(Offset(here.x.toFloat(), here.y.toFloat())) }
        fun fit(p: Offset): Offset {
            val hw = view.width / 2 / zoom
            val hh = view.height / 2 / zoom
            return Offset(if (hw * 2 >= WORLD) WORLD / 2 else p.x.coerceIn(hw, WORLD - hw), if (hh * 2 >= WORLD) WORLD / 2 else p.y.coerceIn(hh, WORLD - hh))
        }
        fun scaleBy(k: Float, at: Offset = Offset(view.width / 2, view.height / 2)) {
            val from = fit(center) + (at - Offset(view.width / 2, view.height / 2)) / zoom
            asked = (zoom * k).coerceIn(least, most)
            center = fit(from - (at - Offset(view.width / 2, view.height / 2)) / asked)
        }
        suspend fun glide(to: Offset) {
            val start = center
            Animatable(0f).animateTo(1f, tween(500)) { center = start + (to - start) * value }
        }
        LaunchedEffect(s.place, trip) {
            if (trip == null) return@LaunchedEffect glide(Offset(here.x.toFloat(), here.y.toFloat()))
            val a = c.data.places.getValue(trip.from)
            val b = c.data.places.getValue(trip.road.to)
            var last = System.nanoTime()
            while (true) withFrameNanos {
                clock = System.nanoTime()
                // A câmera alcança o herói aos poucos, sem tranco, venha de onde vier.
                center += (between(a, b, trip.at(clock)) - center) * (1 - exp(-(clock - last) / 1e9f * 7))
                last = clock
            }
        }
        // Escolhido na lista, e não no mapa: o lugar pode estar fora da vista.
        LaunchedEffect(selected) {
            val p = c.data.places[selected]?.takeIf { trip == null && selected != s.place } ?: return@LaunchedEffect
            val to = Offset(p.x.toFloat(), p.y.toFloat())
            val off = (to - fit(center)) * zoom
            if (abs(off.x) > view.width * 0.42f || abs(off.y) > view.height * 0.4f) glide(to)
        }

        Canvas(
            Modifier.fillMaxSize()
                .pointerInput(view) { detectTransformGestures { at, pan, k, _ -> scaleBy(k, at); if (moving == null) center = fit(fit(center) - pan / zoom) } }
                .pointerInput(view) {
                    detectTapGestures { at ->
                        moving?.let { return@detectTapGestures pick(it.road.to) }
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
            val traveller = trip?.let { t ->
                val a = c.data.places.getValue(t.from)
                val b = c.data.places.getValue(t.road.to)
                val from = at(a.x, a.y)
                val spot = from + (at(b.x, b.y) - from) * t.at(clock)
                drawLine(Color.Black.copy(alpha = 0.6f), from, spot, 6.dp.toPx(), StrokeCap.Round)
                drawLine(if (t.road.sea) Color(0xFFCDEEFF) else Brand.GoldLight, from, spot, 3.4.dp.toPx(), StrokeCap.Round)
                spot
            }
            for (p in places) {
                val spot = at(p.x, p.y)
                if (spot.x < -80.dp.toPx() || spot.y < -80.dp.toPx() || spot.x > size.width + 80.dp.toPx() || spot.y > size.height + 80.dp.toPx()) continue
                val mark = attitude(s.relation(p.owner)).color()
                val r = 8.dp.toPx()
                if (p.code == s.place && trip == null) {
                    beacon(spot, r, pulse)
                    drawCircle(Brand.GoldLight, r * 1.5f, spot)
                }
                if (p.code == (trip?.road?.to ?: selected)) drawCircle(Color.White, r * 1.75f, spot, style = Stroke(2.dp.toPx()))
                drawCircle(Color(0xFF1A1108), r * 1.2f, spot)
                drawCircle(mark, r, spot, style = if (p.code in s.visited) Fill else Stroke(3.dp.toPx()))
                val (once, often) = marks[p.code] ?: (false to false)
                if (once) diamond(spot + Offset(r * 1.3f, -r * 1.3f), 5.dp.toPx())
                if (often) loop(spot + Offset(r * 1.4f, r * 1.2f), 6.5.dp.toPx(), again)
                name(measurer, p.name, label, spot, r, p.textY > p.y, p.code == s.place || p.code == selected)
            }
            if (trip != null && traveller != null) {
                val a = c.data.places.getValue(trip.from)
                val b = c.data.places.getValue(trip.road.to)
                val still = trip.at(clock) >= trip.reach
                val seconds = clock / 1_000_000 % 1_000_000 / 1000f
                beacon(traveller, 8.dp.toPx(), pulse)
                if (trip.road.sea) ship(traveller, b.x < a.x, seconds)
                else if (walker != null) figure(walker, traveller, heading(a, b), if (still) 0 else (seconds * 11).toInt() % STEPS)
                else drawCircle(Brand.GoldLight, 9.dp.toPx(), traveller)
            }
        }
        val legend = listOfNotNull(Replay.ONCE.takeIf { marks.values.any { it.first } }, Replay.ALWAYS.takeIf { marks.values.any { it.second } })
        if (trip == null && legend.isNotEmpty()) Column(Modifier.align(Alignment.BottomStart).padding(8.dp).clip(CutShape).background(Color.Black.copy(alpha = 0.55f)).padding(horizontal = 8.dp, vertical = 5.dp)) {
            legend.forEach { Legend(it) }
        }
        Column(Modifier.align(Alignment.TopEnd).padding(8.dp)) {
            MapButton(Icons.Rounded.MyLocation, tr("Onde estou", "Dónde estoy", "Where I am")) { scope.launch { glide(Offset(here.x.toFloat(), here.y.toFloat())) } }
            MapButton(Icons.Rounded.Add, tr("Aproximar", "Acercar", "Zoom in")) { scaleBy(1.3f) }
            MapButton(Icons.Rounded.Remove, tr("Afastar", "Alejar", "Zoom out")) { scaleBy(1 / 1.3f) }
        }
    }
}

@Composable
private fun Legend(r: Replay) = Row(verticalAlignment = Alignment.CenterVertically) {
    ReplayMark(r)
    Text(r.label(), Modifier.padding(start = 6.dp), style = MaterialTheme.typography.labelSmall, color = Color.White)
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

private fun between(a: Place, b: Place, k: Float) = Offset(a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k)

private const val STEPS = 8

/** A linha da folha em que o herói anda nessa direção: 0 é norte, no sentido horário. */
private fun heading(a: Place, b: Place) = (atan2((b.x - a.x).toFloat(), (a.y - b.y).toFloat()) / (PI.toFloat() / 4)).roundToInt().mod(8)

/** Os anéis vermelhos que se abrem no lugar do herói, como no original. */
private fun DrawScope.beacon(at: Offset, r: Float, pulse: Float) {
    for (k in 0..1) {
        val p = (pulse + k * 0.5f) % 1f
        val fade = 1 - p * p
        drawCircle(Color.Black.copy(alpha = 0.55f * fade), r * (1.1f + p * 1.7f), at, style = Stroke(4.6.dp.toPx()))
        drawCircle(lerp(Color(0xFFFF2A1A), Color(0xFFB00000), p).copy(alpha = fade), r * (1.1f + p * 1.7f), at, style = Stroke(2.8.dp.toPx()))
    }
}

private fun DrawScope.figure(sheet: ImageBitmap, at: Offset, row: Int, step: Int) {
    val w = sheet.width / STEPS
    val h = sheet.height / 8
    val tall = 100.dp.toPx()
    val wide = tall * w / h
    drawImage(sheet, IntOffset(step * w, row * h), IntSize(w, h), IntOffset((at.x - wide / 2).roundToInt(), (at.y - tall * 0.85f).roundToInt()), IntSize(wide.roundToInt(), tall.roundToInt()), filterQuality = FilterQuality.High)
}

/** Um barco a vela balançando, com a esteira atrás. */
private fun DrawScope.ship(at: Offset, left: Boolean, seconds: Float) {
    val u = 24.dp.toPx() // meio barco
    val dark = Color(0xFF1E1208)
    val side = if (left) -1f else 1f
    for (k in 0..2) {
        val p = (seconds * 0.9f + k / 3f) % 1f
        drawLine(Color.White.copy(alpha = 0.7f * (1 - p)), at + Offset(-side * u * (0.7f + p * 1.3f), u * (0.3f + k * 0.07f)), at + Offset(-side * u * (1.05f + p * 1.5f), u * (0.32f + k * 0.07f)), 1.8.dp.toPx(), StrokeCap.Round)
    }
    val lift = sin(seconds * 3.4f) * 1.6.dp.toPx()
    withTransform({
        translate(at.x, at.y + lift)
        scale(side * u, u, Offset.Zero)
        rotate(sin(seconds * 2.3f) * 4f, Offset.Zero)
    }) {
        fun shape(vararg p: Float) = Path().apply { moveTo(p[0], p[1]); for (i in 2 until p.size step 2) lineTo(p[i], p[i + 1]); close() }
        fun sail(x: Float, top: Float, foot: Float, belly: Float) = Path().apply { moveTo(x, top); quadraticTo(x + belly, (top + foot) / 2 - 0.05f, x + belly * 0.72f, foot); lineTo(x, foot + 0.04f); close() }
        fun paint(p: Path, c: Color) { drawPath(p, dark, style = Stroke(0.13f)); drawPath(p, c) }
        drawLine(dark, Offset(-0.02f, 0f), Offset(-0.02f, -1.62f), 0.1f)
        drawLine(dark, Offset(-0.52f, 0f), Offset(-0.52f, -1.12f), 0.08f)
        paint(sail(-0.5f, -1.05f, -0.18f, 0.42f), Color(0xFFD9C69C))
        paint(sail(0.02f, -1.5f, -0.14f, 0.72f), Color(0xFFF3E6C6))
        paint(shape(-0.02f, -1.78f, -0.5f, -1.68f, -0.02f, -1.56f), Color(0xFFD02A1E))
        val hull = Path().apply { moveTo(-0.98f, -0.2f); lineTo(-0.62f, -0.02f); lineTo(0.7f, -0.02f); lineTo(1.12f, -0.24f); quadraticTo(0.9f, 0.4f, 0.52f, 0.42f); lineTo(-0.6f, 0.42f); quadraticTo(-0.9f, 0.3f, -0.98f, -0.2f); close() }
        paint(hull, Color(0xFF7A4520))
        drawLine(Color(0xFFE3B25A), Offset(-0.7f, 0.1f), Offset(0.84f, 0.1f), 0.07f)
    }
}

private fun DrawScope.diamond(at: Offset, r: Float) {
    val p = Path().apply { moveTo(at.x, at.y - r); lineTo(at.x + r, at.y); lineTo(at.x, at.y + r); lineTo(at.x - r, at.y); close() }
    drawPath(p, Brand.gold)
    drawPath(p, Color(0xFF2A1A05), style = Stroke(1.2.dp.toPx()))
}

private fun DrawScope.loop(at: Offset, r: Float, icon: VectorPainter) {
    drawCircle(Brand.Ether, r, at)
    drawCircle(Color(0xFF05202F), r, at, style = Stroke(1.2.dp.toPx()))
    translate(at.x - r * 0.8f, at.y - r * 0.8f) { with(icon) { draw(Size(r * 1.6f, r * 1.6f), colorFilter = ColorFilter.tint(Color(0xFF05202F))) } }
}

private fun DrawScope.name(measurer: TextMeasurer, text: String, style: TextStyle, spot: Offset, r: Float, below: Boolean, strong: Boolean) {
    val t = measurer.measure(text, style.copy(color = if (strong) Brand.GoldLight else Color.White, fontSize = if (strong) 14.sp else 12.5.sp, shadow = Shadow(Color.Black, Offset(0f, 1.5f), 6f)), maxLines = 1)
    val at = Offset(spot.x - t.size.width / 2f, if (below) spot.y + r * 1.9f else spot.y - r * 1.9f - t.size.height)
    drawRect(Color.Black.copy(alpha = 0.38f), at - Offset(4.dp.toPx(), 0f), Size(t.size.width + 8.dp.toPx(), t.size.height.toFloat()))
    drawText(t, topLeft = at)
}
