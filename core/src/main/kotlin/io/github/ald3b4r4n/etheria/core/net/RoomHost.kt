package io.github.ald3b4r4n.etheria.core.net

import io.github.ald3b4r4n.etheria.core.Battle
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.GameMap
import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.IniFile
import io.github.ald3b4r4n.etheria.core.Party
import io.github.ald3b4r4n.etheria.core.Player
import io.github.ald3b4r4n.etheria.core.RandomMap
import io.github.ald3b4r4n.etheria.core.Seat
import java.io.File
import java.net.InetSocketAddress
import java.net.ServerSocket
import java.net.Socket
import java.security.MessageDigest
import java.security.SecureRandom
import kotlin.concurrent.thread
import kotlin.random.Random

/** O que o anfitrião escolhe ao abrir a sala. [mapName] é como o mapa aparece para quem procura salas. */
data class Opening(val title: String, val battle: Battle, val password: String = "", val port: Int = Lobby.PORT)

/**
 * A sala de quem a abriu: recebe os convidados, guarda a mesa e, na partida, leva os recados de todos ao [Hub].
 * Tudo o que mexe na sala passa pelo mesmo cadeado; mandar um recado nunca espera a rede.
 */
class RoomHost(private val me: Profile, private val catalog: Catalog, private val version: String, opening: Opening) : Lobby() {
    /** Uma ligação que chegou; [seat] só depois de se apresentar. */
    private class Caller(val pipe: Pipe) {
        var seat = -1
        val nonce = ByteArray(16).also(random::nextBytes)
    }

    private class Member(val key: String, var name: String, var hero: Hero) {
        var link: Caller? = null
        var ready = false
        var hasMap = true
        var ping = 0
        /** O último mapa que foi mandado a ele, e quando. */
        var sent = "" to 0L
        /** Qual abertura do motor dele a partida conhece ([Ask.ENGINE]). */
        var opening = 0
    }

    private val id = random.nextInt()
    private val lock = Any()
    private val roomKey = ByteArray(16).also(random::nextBytes)
    private val password = opening.password
    private val title = clean(opening.title, 60)
    private var battle = opening.battle
    /** O mapa da mesa, nulo se é sorteado. Um mapa feito pelo jogador entra como estava quando foi escolhido. */
    private var map: GameMap? = null
    private var handicap = true
    private var capacity = 0
    private val places = MutableList(Hub.SIDES) { Place.CLOSED }
    private val members = java.util.TreeMap<Int, Member>()
    private val callers = HashSet<Caller>()
    private val banned = HashSet<String>()
    private var mine = 0
    private var hub: Hub? = null
    private var door: EngineDoor? = null
    private var script: Map<String, String> = emptyMap()

    @Volatile private var closed = false
    private val server: ServerSocket = open(opening.port)
    val port: Int = server.localPort
    private val beacon: Beacon
    override val hosting get() = true

    init {
        members[0] = Member("", clean(me.name, NAME), me.hero)
        places[0] = Place.PERSON
        map = pick(battle)
        capacity = sizeOf(battle, map)
        for (i in 1 until capacity) places[i] = Place.FREE
        settle()
        ties.value = Tie.In
        publish()
        beacon = Beacon { synchronized(lock) { rooms.value!!.let { Found(id, "", port, it.title, it.mapName, it.people.size, it.places.count { p -> p == Place.FREE || p == Place.PERSON }, version, password.isNotEmpty(), it.playing) } } }
        thread(name = "sala-porta", isDaemon = true) {
            runCatching { while (true) greet(server.accept()) }
        }
        thread(name = "sala-relogio", isDaemon = true) {
            while (!closed) {
                Thread.sleep(15)
                synchronized(lock) { beat() }
            }
        }
    }

    private fun open(port: Int): ServerSocket {
        val s = ServerSocket()
        s.reuseAddress = false
        runCatching { s.bind(InetSocketAddress(port), 16) }.onFailure { s.bind(InetSocketAddress(0), 16) } // outra sala neste aparelho
        return s
    }

    // ---- o anfitrião arruma a mesa

    private fun sizeOf(b: Battle, m: GameMap?) = if (b.isRandom) RandomMap.PLAYERS else m?.players ?: 2

    private fun pick(b: Battle): GameMap? = if (b.isRandom) null else catalog.map(b.map)?.let { m -> if (m.mine) runCatching { catalog.shelf?.share(m) }.getOrNull() else m }

    /** Mapa e regras. Falso quando há gente demais para o mapa novo. */
    fun setBattle(f: (Battle) -> Battle): Boolean = edit {
        val b = f(battle)
        lay(b, if (b.map == battle.map) map else pick(b) ?: if (b.isRandom) null else return@edit false)
    }

    /** O jogador mexeu nos mapas dele: se o da mesa mudou, vale o novo. */
    fun mapsChanged() {
        synchronized(lock) {
            val now = catalog.map(battle.map)
            if (now != null && now.mine && now.mark != map?.mark) edit { pick(battle)?.let { lay(battle, it) } == true }
        }
    }

    private fun lay(b: Battle, next: GameMap?): Boolean {
        val size = sizeOf(b, next)
        if (members.size > size || size < 2) return false
        if (size != capacity) {
            for (from in members.keys.filter { it >= size }) places.indices.first { it < size && places[it] != Place.PERSON }.let { swap(from, it) }
            for (i in places.indices) places[i] = if (i >= size) Place.CLOSED else if (i >= capacity && places[i] == Place.CLOSED) Place.FREE else places[i]
            capacity = size
        }
        battle = b.copy(seats = battle.seats)
        if (next?.mark != map?.mark) battle = if (next?.fixed == true) battle.dressed(next, catalog) else if (map?.fixed == true) battle.undressed() else battle
        map = next
        return true
    }

    fun setHandicap(on: Boolean) = edit { handicap = on; true }

    /** Um lugar sem ninguém: fechado, à espera de um jogador ou da máquina. */
    fun setPlace(seat: Int, place: Place) = edit {
        if (seat !in 0 until capacity || places[seat] == Place.PERSON || place == Place.PERSON) return@edit false
        places[seat] = place
        if (place == Place.AI) dress(seat)
        true
    }

    /** A máquina em [seat]: raça, time, cor, recursos e nível. */
    fun setSeat(seat: Int, f: (Seat) -> Seat) = edit {
        if (places[seat] != Place.AI) return@edit false
        put(seat, f(battle.seats[seat]))
        true
    }

    fun kick(seat: Int) = edit {
        val m = members[seat]?.takeIf { seat != mine } ?: return@edit false
        banned += m.key
        m.link?.let { refuse(it, Refusal.KICKED) }
        remove(seat, Talk.Kind.KICKED)
        true
    }

    /** Começa a partida; falso se algo ainda impede ([Room.block]). */
    fun start(): Boolean = synchronized(lock) {
        val now = rooms.value ?: return false
        if (closed || hub != null || now.block != null) return false
        val rng = Random(random.nextLong())
        val ini = IniFile(File(""))
        battle.copy(map = map?.file ?: battle.map).fill(ini, catalog, rng, "", me.hero, Party(members.mapValues { Player(it.value.name, it.value.hero) }, handicap))
        script = Script.read(ini.text())
        val sides = members.mapValues { battle.seats[it.key].team }
        members.values.forEach { it.opening = 0 }
        val h = Hub(sides, mine, ::deliver)
        hub = h
        door = EngineDoor({}, { type, body -> synchronized(lock) { if (hub === h) h.receive(mine, type, body, clock()) } }) {
            synchronized(lock) {
                if (hub === h) h.lost(mine, clock())
                returned()
            }
        }
        for ((side, m) in members) m.link?.pipe?.let { sendStart(it, side, again = false) }
        publish()
        onStart(local(script, door!!, mine))
        true
    }

    private fun sendStart(to: Pipe, side: Int, again: Boolean) = to.send(Tell.START, frame {
        writeByte(side)
        writeBoolean(again)
        writeUTF(script.entries.joinToString("\n") { "${it.key}=${it.value}" })
    })

    override fun change(f: (Seat) -> Seat) {
        edit(everyone = false) { put(mine, f(battle.seats[mine])); true }
    }

    override fun move(to: Int) {
        edit { goTo(mine, to, canPush = true) }
    }

    override fun hero(h: Hero) {
        edit(everyone = false) { members[mine]!!.hero = h; true }
    }

    override fun say(text: String) = synchronized(lock) { said(mine, text) }

    override fun back(): Unit = synchronized(lock) {
        val d = door ?: return
        outside.value = false
        onStart(local(script, d, mine))
    }

    override fun giveUp() = synchronized(lock) {
        outside.value = false
        hub?.receive(mine, Up.BYE, ByteArray(0), clock()) ?: Unit
    }

    override fun returned() = synchronized(lock) {
        val h = hub ?: return
        outside.value = !closed && door?.open != true && h.state(mine) != Hub.State.LEFT
    }

    override fun close() = synchronized(lock) {
        if (closed) return
        closed = true
        callers.toList().forEach { refuse(it, Refusal.CLOSED) }
        runCatching { server.close() }
        beacon.close()
        door?.close()
        ties.value = Tie.Out(Refusal.CLOSED)
    }

    // ---- a mesa

    /** Mexe na sala, se ela não estiver em partida. [everyone]: o que muda vale para todos, que têm de dizer de novo que estão prontos. */
    private inline fun edit(everyone: Boolean = true, f: () -> Boolean): Boolean = synchronized(lock) {
        if (closed || hub != null || !f()) return false
        if (everyone) members.values.forEach { it.ready = false }
        settle()
        publish()
        true
    }

    /** Lugares e batalha contam a mesma história. */
    private fun settle() {
        battle = battle.copy(seats = battle.seats.mapIndexed { i, s -> s.copy(open = places[i] == Place.AI || places[i] == Place.PERSON) })
    }

    /** Um lado que entra: uma cor que ninguém usa, e um time também, se o mapa não disser qual é. */
    private fun dress(seat: Int) {
        val others = battle.seats.filterIndexed { i, _ -> i != seat && (places[i] == Place.AI || places[i] == Place.PERSON) }
        val fixed = map?.takeIf { it.fixed }
        val s = (if (fixed != null) battle.dressed(fixed, catalog) else battle).seats[seat]
        val color = s.color.takeIf { c -> others.none { it.color == c } } ?: (0 until Hub.SIDES).first { c -> others.none { it.color == c } }
        val team = s.team.takeIf { t -> fixed != null || others.none { it.team == t } } ?: (0 until Hub.SIDES).first { t -> others.none { it.team == t } }
        battle = battle.copy(seats = battle.seats.mapIndexed { i, x -> if (i == seat) s.copy(color = color, team = team) else x })
    }

    private fun put(seat: Int, s: Seat) {
        val race = if (s.race.isEmpty() || catalog.race(s.race) != null) s.race else ""
        val taken = battle.seats.filterIndexed { i, _ -> i != seat && (places[i] == Place.AI || places[i] == Place.PERSON) }.any { it.color == s.color }
        val color = if (taken || s.color !in 0 until Hub.SIDES) battle.seats[seat].color else s.color
        val clean = s.copy(race = race, team = s.team.coerceIn(0, Hub.SIDES - 1), color = color, resources = s.resources.coerceIn(-1, 20000))
        battle = battle.copy(seats = battle.seats.mapIndexed { i, x -> if (i == seat) clean else x })
    }

    private fun swap(a: Int, b: Int) {
        val seats = battle.seats.toMutableList()
        seats[a] = battle.seats[b].also { seats[b] = battle.seats[a] }
        val moved = battle.copy(seats = seats)
        // Num mapa de lados certos a raça, o time e os recursos são do lugar, não de quem muda.
        val fixed = map?.takeIf { it.fixed }?.let { moved.dressed(it, catalog).seats }
        battle = moved.copy(seats = seats.mapIndexed { i, s -> if (fixed != null && (i == a || i == b)) fixed[i] else s })
        places[a] = places[b].also { places[b] = places[a] }
        val ma = members.remove(a)
        val mb = members.remove(b)
        if (ma != null) members[b] = ma
        if (mb != null) members[a] = mb
        members.forEach { (i, m) -> m.link?.seat = i }
        mine = if (mine == a) b else if (mine == b) a else mine
    }

    private fun goTo(from: Int, to: Int, canPush: Boolean): Boolean {
        if (to !in 0 until capacity || places[to] != Place.FREE && !(canPush && places[to] != Place.PERSON)) return false
        swap(from, to)
        return true
    }

    private fun remove(seat: Int, why: Talk.Kind) {
        val m = members.remove(seat) ?: return
        m.link?.seat = -1
        places[seat] = Place.FREE
        settle()
        note(Talk(why, m.name))
        everyone(Tell.TALK, frame { writeByte(why.ordinal); writeUTF(m.name); writeUTF(""); writeByte(-1) })
    }

    private fun picture(viewer: Int): Room {
        return Room(
            title, battle, capacity, places.toList(),
            members.entries.associate { (i, m) -> i to Person(m.name, m.hero.level, m.hero.race, m.hero.cls, m.hero.portrait, m.ready, i == mine, i == mine || m.link != null, m.ping, m.hasMap) },
            map?.name.orEmpty(), map?.mark.orEmpty(), handicap, hub != null, viewer, map?.story == true,
        )
    }

    private fun publish() {
        rooms.value = picture(mine)
        for ((seat, m) in members) m.link?.pipe?.send(Tell.ROOM, frame { picture(seat).write(this) })
    }

    private fun everyone(type: Int, body: ByteArray) = members.values.forEach { it.link?.pipe?.send(type, body) }

    private fun said(seat: Int, text: String) {
        val line = clean(text, LINE)
        val name = members[seat]?.name ?: return
        if (line.isEmpty()) return
        note(Talk(Talk.Kind.SAID, name, line, seat))
        everyone(Tell.TALK, frame { writeByte(Talk.Kind.SAID.ordinal); writeUTF(name); writeUTF(line); writeByte(seat) })
    }

    // ---- os convidados

    private fun greet(socket: Socket) {
        socket.soTimeout = SILENCE // quem está na sala dá sinal a cada dois segundos
        val c = Caller(Pipe(socket, "sala", packs = true))
        synchronized(lock) {
            if (closed || callers.count { it.seat < 0 } >= STRANGERS) return socket.close()
            callers += c
        }
        c.pipe.send(Tell.WHO, frame { writeInt(PROTOCOL); write(roomKey); write(c.nonce) })
        c.pipe.start({ type, body -> synchronized(lock) { if (!closed) hear(c, type, body) } }) {
            synchronized(lock) {
                callers -= c
                val m = members[c.seat]?.takeIf { it.link === c } ?: return@synchronized
                m.link = null
                val h = hub
                if (h != null) h.lost(c.seat, clock()) else remove(c.seat, Talk.Kind.LEFT)
                if (!closed) publish()
            }
        }
    }

    private fun refuse(c: Caller, why: Refusal, detail: String = "") {
        c.pipe.send(Tell.REFUSED, frame { writeByte(why.ordinal); writeUTF(detail) })
        c.pipe.finish()
    }

    private fun hear(c: Caller, type: Int, body: ByteArray) {
        if (c.seat < 0) return if (type == Ask.HELLO) hello(c, body) else c.pipe.close()
        val seat = c.seat
        val m = members[seat] ?: return
        val b = body.open()
        when (type) {
            Ask.PING -> {
                c.pipe.send(Tell.PONG, body)
                b.readLong()
                val ping = b.readUnsignedShort()
                if (kotlin.math.abs(ping - m.ping) > 20 || (ping < 100) != (m.ping < 100)) {
                    m.ping = ping
                    publish()
                }
            }
            Ask.SEAT -> if (hub == null) {
                val was = battle.seats[seat]
                put(seat, was.copy(race = clean(b.readUTF(), 1), team = b.readUnsignedByte(), color = b.readUnsignedByte(), resources = b.readInt()))
                m.ready = b.readBoolean()
                m.hasMap = map == null || b.readUTF() == map?.mark
                if (!m.hasMap) m.ready = false
                publish()
            }
            Ask.HERO -> if (hub == null) {
                m.hero = heroFrom(b.readUTF())
                publish()
            }
            Ask.MOVE -> if (hub == null && goTo(seat, b.readUnsignedByte(), canPush = false)) {
                settle()
                publish()
            }
            Ask.MAP -> {
                val mark = b.readUTF()
                val own = map?.takeIf { it.mine && it.mark == mark }?.own ?: return
                if (m.sent.first == mark && clock() - m.sent.second < AGAIN) return
                m.sent = mark to clock()
                runCatching { own.readBytes() }.onSuccess { data -> c.pipe.send(Tell.MAP, frame { writeUTF(mark); write(data) }) }
            }
            Ask.TALK -> said(seat, b.readUTF())
            Ask.GAME -> if (body.isNotEmpty() && body[0].toInt() !in setOf(Up.HELLO, Up.READY)) hub?.receive(seat, body[0].toInt(), body.copyOfRange(1, body.size), clock())
            Ask.ENGINE -> hub?.let { h ->
                val opening = b.readInt()
                when (b.readUnsignedByte()) {
                    Motor.READY -> if (opening == m.opening) h.relinked(seat) else {
                        m.opening = opening
                        h.receive(seat, Up.READY, words(b.readInt()), clock())
                    }
                    Motor.GONE -> h.lost(seat, clock())
                }
            }
            Ask.LEAVE -> {
                val h = hub
                if (h == null) remove(seat, Talk.Kind.LEFT) else {
                    h.receive(seat, Up.BYE, ByteArray(0), clock())
                    h.lost(seat, clock())
                    m.link = null
                    c.seat = -1
                }
                c.pipe.finish()
                publish()
            }
        }
    }

    private fun hello(c: Caller, body: ByteArray) {
        val b = body.open()
        val magic = b.readUTF()
        val protocol = b.readInt()
        if (magic != MAGIC) return c.pipe.close()
        val theirs = b.readUTF()
        if (protocol != PROTOCOL || theirs != version) return refuse(c, Refusal.VERSION, version)
        val mark = b.readUTF()
        val proof = ByteArray(32).also(b::readFully)
        val key = clean(b.readUTF(), 64)
        val name = clean(b.readUTF(), NAME)
        val hero = heroFrom(b.readUTF())
        val race = clean(b.readUTF(), 1)
        if (!MessageDigest.isEqual(proof, digest(c.nonce, password.toByteArray()))) return refuse(c, Refusal.PASSWORD)
        if (key in banned) return refuse(c, Refusal.KICKED)
        if (mark != catalog.mark) return refuse(c, Refusal.RULES)
        val old = members.entries.firstOrNull { it.value.key == key && key.isNotEmpty() }
        val seat = when {
            old != null -> old.key
            hub != null -> return refuse(c, Refusal.PLAYING)
            else -> places.indexOf(Place.FREE).takeIf { it >= 0 } ?: return refuse(c, Refusal.FULL)
        }
        val m = old?.value ?: Member(key, unique(name.ifEmpty { "?" }), hero).also {
            members[seat] = it
            places[seat] = Place.PERSON
            put(seat, battle.seats[seat].copy(race = race, resources = -1))
            dress(seat)
            settle()
        }
        m.link?.let { before -> // a ligação antiga ainda não tinha dado por si que morreu
            before.seat = -1
            before.pipe.close()
            hub?.lost(seat, clock())
        }
        m.link = c
        c.seat = seat
        c.pipe.limit = Pipe.LARGE
        c.pipe.send(Tell.WELCOME)
        hub?.let { if (it.state(seat) != Hub.State.LEFT) sendStart(c.pipe, seat, again = true) }
        if (old == null) {
            note(Talk(Talk.Kind.JOINED, m.name))
            everyone(Tell.TALK, frame { writeByte(Talk.Kind.JOINED.ordinal); writeUTF(m.name); writeUTF(""); writeByte(-1) })
        }
        publish()
    }

    /** Dois jogadores com o mesmo nome não se distinguem na conversa. */
    private fun unique(name: String): String {
        val used = members.values.map { it.name }
        return if (name !in used) name else (2..9).map { "${name.take(NAME - 2)} $it" }.first { it !in used }
    }

    // ---- a partida

    private fun deliver(side: Int, type: Int, body: ByteArray) {
        if (side == mine) door?.send(type, body) else members[side]?.link?.pipe?.send(Tell.GAME, byteArrayOf(type.toByte()) + body)
    }

    private fun beat() {
        val h = hub ?: return
        h.tick(clock())
        if (!h.over) return
        hub = null
        door?.close()
        door = null
        outside.value = false
        members.keys.filter { it != mine && members[it]!!.link == null }.forEach { remove(it, Talk.Kind.LEFT) }
        members.values.forEach { it.ready = false }
        publish()
    }

    private fun clock() = System.nanoTime() / 1_000_000

    internal companion object {
        private val random = SecureRandom()

        /** Sem sinal por esse tempo, a ligação morreu. */
        const val SILENCE = 12_000
        private const val STRANGERS = 16

        /** O mesmo mapa só vai de novo a alguém depois desse tempo. */
        private const val AGAIN = 3_000
    }
}
