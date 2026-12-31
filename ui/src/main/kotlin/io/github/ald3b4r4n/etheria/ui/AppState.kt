package io.github.ald3b4r4n.etheria.ui

import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.AutoStories
import androidx.compose.material.icons.rounded.Castle
import androidx.compose.material.icons.rounded.Explore
import androidx.compose.material.icons.rounded.Info
import androidx.compose.material.icons.rounded.Keyboard
import androidx.compose.material.icons.rounded.Groups
import androidx.compose.material.icons.rounded.Map
import androidx.compose.material.icons.rounded.Save
import androidx.compose.material.icons.rounded.Shield
import androidx.compose.material.icons.rounded.Terrain
import androidx.compose.material.icons.rounded.Tune
import androidx.compose.ui.graphics.vector.ImageVector
import io.github.ald3b4r4n.etheria.core.Battle
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.GameMap
import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.HeroBook
import io.github.ald3b4r4n.etheria.core.IniFile
import io.github.ald3b4r4n.etheria.core.Language
import io.github.ald3b4r4n.etheria.core.MapFile
import io.github.ald3b4r4n.etheria.core.RandomMap
import io.github.ald3b4r4n.etheria.core.SavedGame
import io.github.ald3b4r4n.etheria.core.Tutorial
import io.github.ald3b4r4n.etheria.core.Victory
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.core.video.Movie
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

enum class Screen(private val pt: String, private val es: String, private val en: String, val icon: ImageVector) {
    HOME("Início", "Inicio", "Home", Icons.Rounded.Castle),
    CAMPAIGN("Campanha", "Campaña", "Campaign", Icons.Rounded.Explore),
    BATTLE("Batalha", "Batalla", "Battle", Icons.Rounded.Map),
    MAPS("Mapas", "Mapas", "Maps", Icons.Rounded.Terrain),
    NETWORK("Em rede", "En red", "Online", Icons.Rounded.Groups),
    HERO("Herói", "Héroe", "Hero", Icons.Rounded.Shield),
    SAVES("Saves", "Partidas", "Saves", Icons.Rounded.Save),
    LORE("História", "Historia", "Lore", Icons.Rounded.AutoStories),
    KEYS("Atalhos", "Atajos", "Shortcuts", Icons.Rounded.Keyboard),
    SETTINGS("Ajustes", "Ajustes", "Settings", Icons.Rounded.Tune),
    ABOUT("Sobre", "Info", "About", Icons.Rounded.Info);

    val label: String get() = tr(pt, es, en)

    /** Onde falta espaço, a tela sai da barra e abre pelo Início. */
    val spare: Boolean get() = this == MAPS || this == NETWORK || this == LORE || this == KEYS
}

/** Como terminou a última partida (result.ini, escrito pelo motor). */
data class LastResult(val won: Boolean, val map: String, val seconds: Int, val kills: Int, val lost: Int, val tutorial: Boolean = false)

class AppState(val platform: Platform, private val scope: CoroutineScope) {
    val updater = Updater(platform, scope)
    private val work = platform.workspace

    private val _screen = MutableStateFlow(Screen.HOME)
    val screen: StateFlow<Screen> = _screen.asStateFlow()

    private val _battle = MutableStateFlow(platform.settings.battle)
    val battle: StateFlow<Battle> = _battle.asStateFlow()

    private val _hero = MutableStateFlow(Hero.load(work.hero))
    val hero: StateFlow<Hero> = _hero.asStateFlow()

    private val _saves = MutableStateFlow(work.saves.list())
    val saves: StateFlow<List<SavedGame>> = _saves.asStateFlow()

    /** Batalhas interrompidas das campanhas, com o número de cada campanha. */
    private val _campaignSaves = MutableStateFlow(work.saves.campaign())
    val campaignSaves: StateFlow<List<Pair<Int, SavedGame>>> = _campaignSaves.asStateFlow()

    /** Os mapas que o jogador fez ou trouxe, e os que só têm rascunho. */
    private val _maps = MutableStateFlow<List<GameMap>>(emptyList())
    val maps: StateFlow<List<GameMap>> = _maps.asStateFlow()

    private val _result = MutableStateFlow<LastResult?>(null)
    val result: StateFlow<LastResult?> = _result.asStateFlow()

    /** O config.ini do motor, como mapa imutável para as telas acompanharem. */
    private val configFile = IniFile(work.config)
    private val _config = MutableStateFlow<Map<String, String>>(configFile.values.toMap())
    val config: StateFlow<Map<String, String>> = _config.asStateFlow()

    private val _dark = MutableStateFlow(platform.settings.darkTheme)
    val dark: StateFlow<Boolean> = _dark.asStateFlow()

    private val _language = MutableStateFlow(platform.settings.language)
    val language: StateFlow<Language> = _language.asStateFlow()

    /** Depois do idioma, de que a leitura da campanha depende. */
    val campaign = CampaignHost(this, scope)
    val online = Online(this, scope)

    private val _autoUpdate = MutableStateFlow(platform.settings.autoUpdate)
    val autoUpdate: StateFlow<Boolean> = _autoUpdate.asStateFlow()

    private val _opening = MutableStateFlow(platform.settings.opening)
    val opening: StateFlow<Boolean> = _opening.asStateFlow()

    /** O vídeo que está na tela e os que vêm depois dele. */
    private val _movie = MutableStateFlow<Movie?>(null)
    val movie: StateFlow<Movie?> = _movie.asStateFlow()
    private var next = emptyList<Movie>()

    private val _message = MutableStateFlow<String?>(null)
    val message: StateFlow<String?> = _message.asStateFlow()

    init {
        platform.onReturn = ::reload
        reload()
        if (platform.updatesEnabled && _autoUpdate.value) updater.check(silent = true)
        // A música da abertura acompanha os menus, mais baixa enquanto há uma narração.
        scope.launch {
            combine(platform.dataState, _config, campaign.episode, _movie) { data, config, episode, movie ->
                if (data !is DataState.Ready || movie != null) 0f else (config["audio.music"]?.toFloatOrNull() ?: 0.45f) * if (episode?.voice != null) 0.3f else 1f
            }.distinctUntilChanged().collect(platform::playTheme)
        }
        // Como no original: o logotipo e a abertura antes do menu, uma vez a cada vez que o programa abre.
        if (!opened && _opening.value) scope.launch {
            val game = (platform.dataState.first { it is DataState.Ready } as DataState.Ready).game
            if (opened) return@launch
            opened = true
            val movies = withContext(Dispatchers.IO) { Movie.OPENING.mapNotNull { Movie.of(game, it) } }
            if (_movie.value == null) watch(movies)
        }
    }

    /** Relê o que o motor escreve: herói, saves, resultado e opções mudadas dentro do jogo. */
    fun reload() {
        configFile.reload()
        if (configFile.string("lang") != _language.value.code) setConfig("lang", _language.value.code)
        _config.value = configFile.values.toMap()
        _hero.value = Hero.load(work.hero)
        campaign.reload()
        online.returned()
        listSaves()
        listMaps()
        val r = IniFile(work.result)
        // O resultado de uma batalha da campanha é dela, não da tela inicial; o do tutorial é daqui.
        val tutorial = r.string("campaign") == Tutorial.SLOT
        _result.value = if (r.string("map").isEmpty() || r.string("campaign").isNotEmpty() && !tutorial) null else
            LastResult(r.bool("won"), r.string("map"), r.int("seconds"), r.int("kills"), r.int("lost"), tutorial)
        r.string("error").takeIf { it.isNotEmpty() }?.let {
            work.result.delete()
            toast(tr("O jogo não abriu: $it", "El juego no se abrió: $it", "The game did not open: $it"))
        }
    }

    fun go(screen: Screen) {
        if (screen == Screen.SAVES) listSaves()
        if (screen == Screen.MAPS || screen == Screen.BATTLE) listMaps()
        _screen.value = screen
    }

    // ---- vídeos

    fun watch(movies: List<Movie>) {
        next = movies.drop(1)
        _movie.value = movies.firstOrNull()
    }

    /** O vídeo acabou ou foi pulado. */
    fun movieOver() = watch(next)

    // ---- partida

    fun updateBattle(change: (Battle) -> Battle) {
        val next = change(_battle.value)
        _battle.value = next
        platform.settings.battle = next
        val own = _maps.value.firstOrNull { it.file.equals(next.map, true) }
        if (own != null) platform.settings.set(MAP_MARK, own.mark)
    }

    /** A partida guardada, ajustada ao mapa escolhido (ou a um mapa para dois, se ainda não houver, ou se ele for para menos de [least]). */
    fun battleFor(catalog: Catalog, least: Int = 1): Battle {
        val b = _battle.value
        if (b.isRandom) return b.fit(RandomMap.PLAYERS)
        val map = catalog.map(b.map)?.takeIf { it.players >= least } ?: catalog.maps.firstOrNull { it.name.equals("The Hill", true) } ?: catalog.maps.first()
        return b.copy(map = map.file).fit(map.players, map.least)
    }

    fun startBattle(catalog: Catalog) {
        val b = battleFor(catalog)
        if (!b.ready(catalog.map(b.map))) {
            toast(tr("Coloque pelo menos dois times na batalha.", "Pon al menos dos equipos en la batalla.", "Put at least two teams in the battle."))
            return
        }
        val hero = _hero.value
        if (b.rules.guest == 0 && (b.heroes || b.rules.victory == Victory.ASSASSINS) && !heroReady()) return
        updateBattle { b }
        val title = catalog.map(b.map)?.takeIf { it.campaign }?.title(campaign.rules.value?.data?.battleNames.orEmpty()).orEmpty()
        launch(hero.portrait) { b.write(IniFile(work.match), catalog, title = title, hero = hero) }
    }

    /** Um herói de antes da 0.15 ainda precisa de uma classe; falso leva à tela dele. */
    internal fun heroReady(): Boolean {
        if (!_hero.value.exists || _hero.value.cls.isNotEmpty()) return true
        toast(tr("Antes da batalha, escolha a raça e a classe do seu herói.", "Antes de la batalla, elige la raza y la clase de tu héroe.", "Before the battle, choose your hero's race and class."))
        go(Screen.HERO)
        return false
    }

    /** Quem ainda não tem herói ganha um, da raça com que joga. */
    internal fun ensureHero() {
        if (!_hero.value.exists) updateHero { it.copy(name = tr("Herói", "Héroe", "Hero")).recast(_battle.value.seats.first().race.ifEmpty { "H" }, HeroBook.FIRST) }
    }

    /** O tutorial do jogo original, com um herói emprestado que leva o nome do seu. */
    fun startTutorial() = launch(-1, needsHero = false) { Tutorial.write(IniFile(work.match), _hero.value.name.ifBlank { tr("Herói", "Héroe", "Hero") }) }

    fun load(s: SavedGame) = launch(_hero.value.portrait) { work.writeLoad(s.slot) }

    /** A raça do jogador na próxima batalha, que é também a do herói mostrado. */
    fun chooseRace(id: String) = updateBattle { b -> b.copy(seats = b.seats.mapIndexed { i, s -> if (i == 0) s.copy(race = id) else s }) }

    /** Um som do mapa da campanha original, no volume dos efeitos. */
    fun sound(name: String) {
        val file = (platform.dataState.value as? DataState.Ready)?.catalog?.sound(name)?.takeIf { it.isFile } ?: return
        platform.playSound(file, (_config.value["audio.effects"]?.toFloatOrNull() ?: 0.8f).coerceIn(0f, 1f))
    }

    /** Abre o motor com o que [prepare] gravar no match.ini; falso se não deu. */
    internal fun launch(portrait: Int, needsHero: Boolean = true, prepare: () -> Unit): Boolean {
        if (platform.dataState.value !is DataState.Ready) {
            toast(tr("Traga os arquivos do jogo primeiro, na tela Início.", "Trae primero los archivos del juego, en la pantalla Inicio.", "Bring the game files first, on the Home screen."))
            go(Screen.HOME)
            return false
        }
        return runCatching {
            if (needsHero) ensureHero()
            work.result.delete()
            prepare()
            IniFile(work.match).apply { set("portrait", portrait) }.save()
            platform.play()
        }.onFailure { toast(it.message ?: tr("Não foi possível iniciar o jogo", "No se pudo iniciar el juego", "Could not start the game")) }.isSuccess
    }

    // ---- mapas do jogador

    /** Relê a pasta dos mapas: o editor pode ter mudado algum, até o da batalha que está montada ou o da sala aberta. */
    private fun listMaps() {
        val now = work.maps.list()
        if (now != _maps.value) {
            _maps.value = now
            online.mapsChanged()
        }
        val catalog = (platform.dataState.value as? DataState.Ready)?.catalog ?: return
        val map = now.firstOrNull { it.fixed && it.own != null && it.file.equals(_battle.value.map, true) } ?: return
        if (map.mark != platform.settings.string(MAP_MARK, "")) updateBattle { it.on(map, catalog) }
    }

    /** Mexe na pasta dos mapas fora da linha da tela e relê a lista. */
    private fun onMaps(work: () -> Unit) {
        scope.launch {
            withContext(Dispatchers.IO) { runCatching(work) }.onFailure { toast(it.message ?: "maps") }
            listMaps()
        }
    }

    fun editMap(m: GameMap) = launch(_hero.value.portrait, needsHero = false) { work.writeEdit(m.file) }

    /** Abre o editor num mapa que ainda não existe; ele só entra na lista depois de gravado, ou se ficar em rascunho. */
    fun newMap(title: String, from: String, size: Int, ground: Char) {
        val name = MapFile.titled(title).ifEmpty { tr("Mapa sem nome", "Mapa sin nombre", "Untitled map") }
        launch(_hero.value.portrait, needsHero = false) { work.writeEdit("@" + work.maps.name(name), name, from, size, ground) }
    }

    fun playMap(m: GameMap) {
        val catalog = (platform.dataState.value as? DataState.Ready)?.catalog ?: return
        updateBattle { it.on(m, catalog) }
        go(Screen.BATTLE)
    }

    fun renameMap(m: GameMap, title: String) = onMaps { work.maps.rename(m, title) }
    fun duplicateMap(m: GameMap) = onMaps { work.maps.duplicate(m, MapFile.titled(m.name.take(MapFile.TITLE - 8) + tr(" (cópia)", " (copia)", " (copy)"))) }
    fun deleteMap(m: GameMap) = onMaps { work.maps.delete(m) }
    fun dropDraft(m: GameMap) = onMaps { work.maps.dropDraft(m) }

    fun importMap() = platform.importMap { error ->
        if (error != null) toast(error)
        listMaps()
    }

    fun exportMap(m: GameMap) {
        platform.exportFile(m.own ?: return, m.file.drop(1)) { error -> toast(error ?: tr("Mapa copiado", "Mapa copiado", "Map copied")) }
    }

    private fun listSaves() {
        _saves.value = work.saves.list()
        _campaignSaves.value = work.saves.campaign()
    }

    fun deleteSave(s: SavedGame) = deleteSaves(listOf(s))

    fun deleteSaves(all: List<SavedGame>) {
        all.forEach(work.saves::delete)
        listSaves()
    }

    /** O herói das partidas rápidas some; a tela passa a oferecer a criação de outro. */
    fun deleteHero() {
        work.hero.delete()
        _hero.value = Hero()
    }

    fun updateHero(change: (Hero) -> Hero) {
        val next = change(_hero.value)
        _hero.value = next
        runCatching { next.save(work.hero) }.onFailure { toast(it.message ?: "hero.ini") }
    }

    // ---- opções

    fun setConfig(key: String, value: Any) = setConfig(mapOf(key to value))

    fun setConfig(values: Map<String, Any>) {
        values.forEach { (k, v) -> configFile.set(k, v) }
        runCatching { configFile.save() }.onFailure { toast(it.message ?: "config.ini") }
        _config.value = configFile.values.toMap()
    }

    fun setDark(v: Boolean) {
        _dark.value = v
        platform.settings.darkTheme = v
    }

    fun setLanguage(v: Language) {
        platform.settings.language = v
        _language.value = v
        setConfig("lang", v.code)
    }

    fun setOpening(v: Boolean) {
        _opening.value = v
        platform.settings.opening = v
    }

    fun setAutoUpdate(v: Boolean) {
        _autoUpdate.value = v
        platform.settings.autoUpdate = v
    }

    fun toast(text: String) {
        _message.value = text
    }

    fun messageShown() {
        _message.value = null
    }

    private companion object {
        /** A abertura já passou desde que o programa foi aberto (a tela do Android pode ser refeita). */
        var opened = false

        /** A marca do mapa do jogador escolhido para a batalha, para saber se o editor mexeu nele. */
        const val MAP_MARK = "battleMap"
    }
}
