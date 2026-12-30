package io.github.ald3b4r4n.etheria.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.Immutable
import androidx.compose.runtime.remember
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp

/** Paleta da marca: couro escuro, ouro velho, brasa e o azul do cristal. */
object Brand {
    val Gold = Color(0xFFE3B25A)
    val GoldLight = Color(0xFFFCE4A8)
    val GoldDark = Color(0xFF98681F)
    val Ink = Color(0xFF2A1A05)
    val Ember = Color(0xFFD9622B)
    val Ether = Color(0xFF63BDF0)
    val Night = Color(0xFF0F0B08)
    val Green = Color(0xFF6CBF5A)
    val Red = Color(0xFFE5533D)

    val gold = Brush.verticalGradient(listOf(GoldLight, Gold, GoldDark))
    val hero = Brush.linearGradient(listOf(Color(0xFF3B1D12), Color(0xFF1B120D), Color(0xFF14263C)))
}

@Immutable
data class EtheriaColors(val isDark: Boolean, val card: Color, val cardBorder: Color, val muted: Color, val track: Color)

val LocalEtheriaColors = staticCompositionLocalOf { EtheriaColors(true, Color.Black, Color.Black, Color.Gray, Color.DarkGray) }

private val DarkScheme = darkColorScheme(
    primary = Brand.Gold,
    onPrimary = Brand.Ink,
    primaryContainer = Color(0xFF43300F),
    onPrimaryContainer = Brand.GoldLight,
    secondary = Brand.Ether,
    onSecondary = Color(0xFF00263C),
    secondaryContainer = Color(0xFF17354B),
    onSecondaryContainer = Color(0xFFD2ECFF),
    tertiary = Brand.Ember,
    background = Brand.Night,
    onBackground = Color(0xFFF0E6D4),
    surface = Color(0xFF17110C),
    onSurface = Color(0xFFF0E6D4),
    surfaceVariant = Color(0xFF2A2018),
    onSurfaceVariant = Color(0xFFBBAC95),
    surfaceContainerLowest = Color(0xFF0C0906),
    surfaceContainerLow = Color(0xFF15100B),
    surfaceContainer = Color(0xFF1B140E),
    surfaceContainerHigh = Color(0xFF231A12),
    surfaceContainerHighest = Color(0xFF2D2218),
    outline = Color(0xFF7D6A4C),
    outlineVariant = Color(0xFF3C2F21),
    error = Brand.Red,
    onError = Color(0xFF2B0000),
)

private val LightScheme = lightColorScheme(
    primary = Color(0xFF845814),
    onPrimary = Color.White,
    primaryContainer = Color(0xFFFBE2B0),
    onPrimaryContainer = Color(0xFF2C1A00),
    secondary = Color(0xFF14618F),
    onSecondary = Color.White,
    secondaryContainer = Color(0xFFCFE8FA),
    onSecondaryContainer = Color(0xFF00263C),
    tertiary = Color(0xFFAA431A),
    background = Color(0xFFF4EAD6),
    onBackground = Color(0xFF261B10),
    surface = Color(0xFFFFFAF0),
    onSurface = Color(0xFF261B10),
    surfaceVariant = Color(0xFFEBDFC6),
    onSurfaceVariant = Color(0xFF5E503C),
    surfaceContainerLowest = Color.White,
    surfaceContainerLow = Color(0xFFFBF4E6),
    surfaceContainer = Color(0xFFF1E6D0),
    surfaceContainerHigh = Color(0xFFECE0C7),
    surfaceContainerHighest = Color(0xFFE6D8BC),
    outline = Color(0xFFA08C69),
    outlineVariant = Color(0xFFDCCDAE),
    error = Color(0xFFB3261E),
    onError = Color.White,
)

private fun typography(title: FontFamily, body: FontFamily): Typography {
    val b = Typography()
    fun TextStyle.title() = copy(fontFamily = title, fontWeight = FontWeight.Bold)
    // A Alegreya Sans é mais miúda que a fonte padrão: um pouco maior para ler igual.
    fun TextStyle.body(weight: FontWeight = FontWeight.Medium) = copy(fontFamily = body, fontWeight = weight, fontSize = fontSize * 1.08f, letterSpacing = 0.1.sp)
    return Typography(
        displayLarge = b.displayLarge.title(), displayMedium = b.displayMedium.title(), displaySmall = b.displaySmall.title(),
        headlineLarge = b.headlineLarge.title(), headlineMedium = b.headlineMedium.title(), headlineSmall = b.headlineSmall.title(),
        titleLarge = b.titleLarge.title().copy(fontSize = 20.sp),
        titleMedium = b.titleMedium.body(FontWeight.Bold), titleSmall = b.titleSmall.body(FontWeight.Bold),
        bodyLarge = b.bodyLarge.body(), bodyMedium = b.bodyMedium.body(), bodySmall = b.bodySmall.body(),
        labelLarge = b.labelLarge.body(FontWeight.Bold), labelMedium = b.labelMedium.body(FontWeight.Bold), labelSmall = b.labelSmall.body(FontWeight.Bold),
    )
}

@Composable
fun EtheriaTheme(dark: Boolean, title: FontFamily, body: FontFamily, content: @Composable () -> Unit) {
    val extra = if (dark) {
        EtheriaColors(true, Color(0xFF1B140E), Color(0xFF47371F), Color(0xFF9C8C74), Color(0xFF33271B))
    } else {
        EtheriaColors(false, Color(0xFFFFFAF0), Color(0xFFD9C79F), Color(0xFF7A6B53), Color(0xFFE6D8BC))
    }
    val type = remember(title, body) { typography(title, body) }
    CompositionLocalProvider(LocalEtheriaColors provides extra) {
        MaterialTheme(colorScheme = if (dark) DarkScheme else LightScheme, typography = type, content = content)
    }
}
