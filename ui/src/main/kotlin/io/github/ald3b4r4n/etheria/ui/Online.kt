package io.github.ald3b4r4n.etheria.ui

import io.github.ald3b4r4n.etheria.core.IniFile
import io.github.ald3b4r4n.etheria.core.RandomMap
import io.github.ald3b4r4n.etheria.core.net.Found
import io.github.ald3b4r4n.etheria.core.net.Finder
import io.github.ald3b4r4n.etheria.core.net.Lobby
import io.github.ald3b4r4n.etheria.core.net.Opening
import io.github.ald3b4r4n.etheria.core.net.Profile
import io.github.ald3b4r4n.etheria.core.net.Refusal
import io.github.ald3b4r4n.etheria.core.net.RoomGuest
import io.github.ald3b4r4n.etheria.core.net.RoomHost
import io.github.ald3b4r4n.etheria.core.net.Tie
import io.github.ald3b4r4n.etheria.core.tr
import java.security.SecureRandom
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.emptyFlow
import kotlinx.coroutines.flow.flatMapLatest
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** O jogo em rede para as telas: abrir uma sala, achar as dos outros, entrar e levar a partida ao motor. */
@OptIn(ExperimentalCoroutinesApi::class)
class Online(private val app: AppState, private val scope: CoroutineScope) {
    private val settings get() = app.platform.settings

    val lobby: StateFlow<Lobby?> = table.asStateFlow()

    private val _found = MutableStateFlow<List<Found>>(emptyList())
    val found: StateFlow<List<Found>> = _found.asStateFlow()

    /** Os endereços deste aparelho, para o anfitrião passar aos outros. */
    private val _addresses = MutableStateFlow<List<String>>(emptyList())
    val addresses: StateFlow<List<String>> = _addresses.asStateFlow()

    var name: String
        get() = settings.string("netName", "").ifBlank { app.hero.value.name.ifBlank { tr("Jogador", "Jugador", "Player") } }
        set(v) = settings.set("netName", v.trim())

    /** O último endereço em que se entrou. */
    val lastAddress: String get() = settings.string("netAddress", "")

    /** Reconhece este aparelho numa sala em que ele já esteve, se o aplicativo fechar no meio da partida. */
    private val secret: String
        get() = settings.string("netSecret", "").ifEmpty {
            ByteArray(16).also { SecureRandom().nextBytes(it) }.joinToString("") { "%02x".format(it) }.also { settings.set("netSecret", it) }
        }

    init {
        table.value?.onStart = ::open // a tela do Android pode ter sido refeita com a sala aberta
        scope.launch { table.flatMapLatest { it?.tie ?: emptyFlow() }.collect { if (it is Tie.Out) ended(it) } }
        // O herói evolui entre as partidas ou muda na tela dele: a sala fica sabendo.
        scope.launch { combine(table, app.hero) { l, h -> l to h }.distinctUntilChanged().collectLatest { (l, h) -> withContext(Dispatchers.IO) { l?.hero(h) } } }
    }

    fun create(title: String, password: String) {
        val catalog = (app.platform.dataState.value as? DataState.Ready)?.catalog ?: return
        if (table.value != null || !app.heroReady()) return
        app.ensureHero()
        val opening = Opening(title.trim().ifEmpty { tr("Sala de $name", "Sala de $name", "$name's room") }, app.battleFor(catalog, least = 2), password)
        start { RoomHost(profile(), catalog, app.platform.appVersion, opening) }
    }

    fun join(address: String, port: Int, password: String) {
        val catalog = (app.platform.dataState.value as? DataState.Ready)?.catalog ?: return
        if (table.value != null || !app.heroReady()) return
        app.ensureHero()
        start { RoomGuest(address, port, profile(), catalog, app.platform.appVersion, password) }
    }

    /** "192.168.0.10" ou "casa.exemplo:47331"; nulo se não dá para entender. */
    fun parse(text: String): Pair<String, Int>? {
        val t = text.trim()
        if (t.isEmpty() || t.any { it.isWhitespace() || it == '/' }) return null
        if (t.count { it == ':' } != 1) return t to Lobby.PORT // IPv6 tem vários
        val port = t.substringAfter(':').toIntOrNull()?.takeIf { it in 1..65535 } ?: return null
        return t.substringBefore(':').takeIf { it.isNotEmpty() }?.let { it to port }
    }

    fun remember(address: String) = settings.set("netAddress", address.trim())

    private fun profile() = Profile(name, app.hero.value, secret, app.battle.value.seats.first().race)

    private fun start(make: () -> Lobby) {
        scope.launch {
            val l = withContext(Dispatchers.IO) { runCatching(make) }.getOrElse {
                app.toast(tr("Não foi possível abrir a sala: ${it.message}", "No se pudo abrir la sala: ${it.message}", "Could not open the room: ${it.message}"))
                return@launch
            }
            l.onStart = ::open
            table.value = l
            app.platform.networking(l.room.value?.title ?: tr("Sala", "Sala", "Room"))
            if (l.hosting) _addresses.value = withContext(Dispatchers.IO) { Finder.addresses() }
        }
    }

    /** Sai da sala; a do anfitrião acaba para todos. Falso se não havia nenhuma. */
    fun leave(): Boolean {
        val l = table.value ?: return false
        table.value = null
        l.onStart = {}
        l.close()
        app.platform.networking(null)
        return true
    }

    private fun ended(why: Tie.Out) {
        if (table.value?.tie?.value != why) return
        leave()
        app.toast(refusalText(why, app.platform.appVersion))
    }

    /** Procura salas enquanto [on]. */
    fun search(on: Boolean) {
        if (on == (finder != null)) return
        finder?.close()
        finder = null
        _found.value = emptyList()
        app.platform.listening(on)
        if (on) finder = runCatching { Finder { _found.value = it } }.getOrNull()
    }

    private var finder: Finder? = null

    /** O jogador mexeu nos mapas dele: se um deles é o da mesa, a sala fica com o novo. */
    internal fun mapsChanged() {
        (table.value as? RoomHost)?.let { h -> scope.launch(Dispatchers.IO) { h.mapsChanged() } }
    }

    internal fun returned() {
        table.value?.returned()
    }

    /** A sala começou a partida: o motor abre com o que ela mandou. Vem de outra linha de execução. */
    private fun open(ini: Map<String, String>) {
        scope.launch {
            val catalog = (app.platform.dataState.value as? DataState.Ready)?.catalog ?: return@launch
            val map = ini["map"].orEmpty()
            val title = if (map.startsWith("random:")) RandomMap.title() else catalog.map(map)?.takeIf { it.campaign }?.title(app.campaign.rules.value?.data?.battleNames.orEmpty()).orEmpty()
            val opened = app.launch(app.hero.value.portrait, needsHero = false) {
                val f = IniFile(app.platform.workspace.match)
                f.values.clear()
                ini.forEach(f::set)
                f.values.remove("title")
                if (title.isNotEmpty()) f.set("title", title)
                f.save()
            }
            if (!opened) returned()
        }
    }

    private companion object {
        /** Do processo, não da tela: girar o aparelho ou voltar da partida não fecha a sala. */
        val table = MutableStateFlow<Lobby?>(null)
    }
}

fun refusalText(why: Tie.Out, version: String): String = when (why.why) {
    Refusal.NO_ANSWER -> tr("Ninguém respondeu nesse endereço. Confira se a sala está aberta e se os dois estão na mesma rede.", "Nadie respondió en esa dirección. Comprueba que la sala esté abierta y que ambos estén en la misma red.", "Nobody answered at that address. Check that the room is open and that you are both on the same network.")
    Refusal.VERSION -> tr("A sala usa o Etheria ${why.detail} e aqui é o $version. Todos precisam da mesma versão.", "La sala usa Etheria ${why.detail} y aquí es la $version. Todos necesitan la misma versión.", "The room runs Etheria ${why.detail} and this is $version. Everyone needs the same version.")
    Refusal.RULES -> tr("As regras do jogo daqui são diferentes das da sala. Todos precisam da mesma cópia do jogo e dos mesmos mods ligados.", "Las reglas del juego de aquí son distintas de las de la sala. Todos necesitan la misma copia del juego y los mismos mods activados.", "The game rules here differ from the room's. Everyone needs the same copy of the game and the same mods turned on.")
    Refusal.PASSWORD -> tr("A senha da sala não é essa.", "Esa no es la contraseña de la sala.", "That is not the room's password.")
    Refusal.FULL -> tr("A sala está cheia.", "La sala está llena.", "The room is full.")
    Refusal.PLAYING -> tr("A partida dessa sala já começou.", "La partida de esa sala ya empezó.", "That room's match has already started.")
    Refusal.KICKED -> tr("O anfitrião tirou você da sala.", "El anfitrión te sacó de la sala.", "The host removed you from the room.")
    Refusal.CLOSED -> tr("A sala foi fechada.", "La sala se cerró.", "The room was closed.")
    Refusal.BROKEN -> tr("A ligação com a sala se perdeu.", "Se perdió la conexión con la sala.", "The connection to the room was lost.")
}
