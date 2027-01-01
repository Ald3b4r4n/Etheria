package io.github.ald3b4r4n.etheria.ui

import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.consumeWindowInsets
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.NavigationBarItemDefaults
import androidx.compose.material3.Scaffold
import androidx.compose.material3.SnackbarHost
import androidx.compose.material3.SnackbarHostState
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import io.github.ald3b4r4n.etheria.ui.components.CutShape
import io.github.ald3b4r4n.etheria.ui.components.Emblem
import io.github.ald3b4r4n.etheria.ui.components.LocalPlatform
import io.github.ald3b4r4n.etheria.ui.components.LocalFaces
import io.github.ald3b4r4n.etheria.ui.components.LocalRemade
import io.github.ald3b4r4n.etheria.ui.screens.AboutScreen
import io.github.ald3b4r4n.etheria.ui.screens.BattleScreen
import io.github.ald3b4r4n.etheria.ui.screens.HeroScreen
import io.github.ald3b4r4n.etheria.ui.screens.CampaignScreen
import io.github.ald3b4r4n.etheria.ui.screens.HomeScreen
import io.github.ald3b4r4n.etheria.ui.screens.KeysScreen
import io.github.ald3b4r4n.etheria.ui.screens.LoreScreen
import io.github.ald3b4r4n.etheria.ui.screens.MapsScreen
import io.github.ald3b4r4n.etheria.ui.screens.MovieScreen
import io.github.ald3b4r4n.etheria.ui.screens.NetworkScreen
import io.github.ald3b4r4n.etheria.ui.screens.SavesScreen
import io.github.ald3b4r4n.etheria.ui.screens.SettingsScreen
import io.github.ald3b4r4n.etheria.ui.theme.Brand
import io.github.ald3b4r4n.etheria.ui.theme.EtheriaTheme

/**
 * A interface do aplicativo, a mesma no Android e no Windows: barra embaixo no
 * celular em pé, barra lateral em telas largas (celular deitado, tablet e PC).
 */
@Composable
fun EtheriaApp(state: AppState) {
    val dark by state.dark.collectAsState()
    // Trocar o idioma recompõe tudo: os textos vêm de tr(), lido na composição.
    val language by state.language.collectAsState()
    val config by state.config.collectAsState()
    CompositionLocalProvider(LocalPlatform provides state.platform, LocalRemade provides (config["video.heroes"] != "original"), LocalFaces provides (config["video.portraits"] != "original")) {
        key(language) {
            EtheriaTheme(dark, state.platform.titleFont, state.platform.bodyFont) {
                val movie by state.movie.collectAsState()
                Box(Modifier.fillMaxSize()) {
                    Frame(state)
                    movie?.let { MovieScreen(state, it) }
                }
            }
        }
    }
}

@Composable
private fun Frame(state: AppState) {
    val screen by state.screen.collectAsState()
    val message by state.message.collectAsState()
    val snackbar = remember { SnackbarHostState() }
    LaunchedEffect(message) {
        message?.let {
            snackbar.showSnackbar(it)
            state.messageShown()
        }
    }
    BoxWithConstraints(Modifier.fillMaxSize().background(MaterialTheme.colorScheme.background)) {
        val wide = maxWidth >= 640.dp
        val fullBar = maxWidth >= 1000.dp
        val low = maxHeight < 480.dp // celular deitado: sem emblema, para caber todas as telas
        Scaffold(
            containerColor = MaterialTheme.colorScheme.background,
            contentWindowInsets = WindowInsets(0),
            snackbarHost = { SnackbarHost(snackbar) },
            bottomBar = { if (!wide) BottomBar(state, screen) },
        ) { padding ->
            Row(Modifier.fillMaxSize().padding(padding).consumeWindowInsets(padding).windowInsetsPadding(WindowInsets.safeDrawing)) {
                if (wide) SideBar(state, screen, fullBar, low)
                AnimatedContent(screen, Modifier.weight(1f).fillMaxHeight(), transitionSpec = { fadeIn() togetherWith fadeOut() }) { s ->
                    when (s) {
                        Screen.HOME -> HomeScreen(state, wide)
                        Screen.CAMPAIGN -> CampaignScreen(state, wide)
                        Screen.BATTLE -> BattleScreen(state, wide)
                        Screen.MAPS -> MapsScreen(state)
                        Screen.NETWORK -> NetworkScreen(state, wide)
                        Screen.HERO -> HeroScreen(state, wide)
                        Screen.SAVES -> SavesScreen(state)
                        Screen.LORE -> LoreScreen(state, wide)
                        Screen.KEYS -> KeysScreen(state)
                        Screen.SETTINGS -> SettingsScreen(state)
                        Screen.ABOUT -> AboutScreen(state)
                    }
                }
            }
        }
    }
}

@Composable
private fun BottomBar(state: AppState, screen: Screen) {
    NavigationBar(containerColor = MaterialTheme.colorScheme.surfaceContainer) {
        // Mapas, Rede, História e atalhos não cabem aqui: no celular em pé, abrem pelo Início.
        Screen.entries.filter { !it.spare }.forEach { s ->
            NavigationBarItem(
                selected = s == screen || (s == Screen.HOME && screen.spare),
                onClick = { state.go(s) },
                icon = { Icon(s.icon, s.label) },
                // Sete telas numa barra estreita: letra um pouco menor, para nenhum nome sair cortado.
                label = { Text(s.label, maxLines = 1, softWrap = false, overflow = TextOverflow.Visible, style = MaterialTheme.typography.labelSmall.copy(fontSize = 10.sp, letterSpacing = 0.sp)) },
                colors = NavigationBarItemDefaults.colors(
                    indicatorColor = MaterialTheme.colorScheme.primaryContainer,
                    selectedIconColor = MaterialTheme.colorScheme.primary,
                    selectedTextColor = MaterialTheme.colorScheme.primary,
                ),
            )
        }
    }
}

@Composable
private fun SideBar(state: AppState, screen: Screen, full: Boolean, low: Boolean) {
    Column(
        Modifier.fillMaxHeight().width(if (full) 220.dp else 92.dp)
            .background(Brush.verticalGradient(listOf(Color(0xFF241812), Color(0xFF0C0907))))
            .drawBehind { drawLine(Brand.Gold.copy(alpha = 0.4f), Offset(size.width - 1f, 0f), Offset(size.width - 1f, size.height), 1.5f) }
            .verticalScroll(rememberScrollState())
            .padding(horizontal = if (full) 14.dp else 6.dp, vertical = if (low) 4.dp else 12.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(if (low) 2.dp else 4.dp),
    ) {
        if (!low) Emblem(if (full) 124.dp else 54.dp)
        if (full) Text("ETHERIA", style = MaterialTheme.typography.titleLarge.copy(letterSpacing = 4.sp), color = Brand.Gold)
        if (!low) Spacer(Modifier.height(if (full) 14.dp else 4.dp))
        // Com o celular deitado, essas também abrem pelo Início: as outras telas já enchem a altura.
        Screen.entries.filter { !low || !it.spare }.forEach { s ->
            val selected = s == screen || (low && s == Screen.HOME && screen.spare)
            val item = Modifier.fillMaxWidth().clip(CutShape)
                .then(if (selected) Modifier.background(Brand.Gold.copy(alpha = 0.14f)).border(1.dp, Brand.gold, CutShape) else Modifier)
                .clickable { state.go(s) }
            val tint = if (selected) Brand.GoldLight else Color(0xFFB8AB97)
            if (full) {
                Row(item.padding(horizontal = 14.dp, vertical = 12.dp), verticalAlignment = Alignment.CenterVertically) {
                    Icon(s.icon, null, tint = tint)
                    Spacer(Modifier.width(14.dp))
                    Text(s.label, style = MaterialTheme.typography.titleSmall, color = tint)
                }
            } else {
                Column(item.padding(vertical = 7.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                    Icon(s.icon, s.label, tint = tint)
                    Text(s.label, style = MaterialTheme.typography.labelSmall, color = tint)
                }
            }
        }
        if (full) {
            Spacer(Modifier.height(16.dp))
            Text("v${state.platform.appVersion}", style = MaterialTheme.typography.labelSmall, color = Color(0xFF7A6C58))
        }
    }
}
