package io.github.ald3b4r4n.etheria.core.net

import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.Seat
import java.net.InetSocketAddress
import java.net.Socket
import java.security.SecureRandom
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread

/** A sala de quem entrou na de outro. Se a ligação cair, tenta de novo com o mesmo segredo e volta para o mesmo lugar. */
class RoomGuest(private val address: String, private val port: Int, private var me: Profile, private val catalog: Catalog, private val version: String, private val password: String = "") : Lobby() {
    private val lock = Any()
    private var pipe: Pipe? = null
    private var ready = false
    private var refused: Tie.Out? = null
    private var ping = 0
    /** O mapa pedido ao anfitrião nesta ligação. */
    private var asked = ""

    private var door: EngineDoor? = null
    private var script: Map<String, String> = emptyMap()
    private var side = 0
    /** O motor daqui: qual abertura, como está e a conta com que o mapa abriu ([Ask.ENGINE]). */
    private var opening = 0
    private var motor = Motor.GONE
    private var sum = 0
    private var left = false

    @Volatile private var closed = false
    override val hosting get() = false

    init {
        thread(name = "convidado", isDaemon = true) { live() }
        thread(name = "convidado-sinal", isDaemon = true) {
            while (!closed) {
                synchronized(lock) { pipe?.send(Ask.PING, frame { writeLong(System.nanoTime()); writeShort(ping) }) }
                Thread.sleep(2000)
            }
        }
    }

    private fun live() {
        var deadline = 0L
        var been = false
        while (!closed) {
            val gone = CountDownLatch(1)
            var inside = false
            val p = runCatching {
                val s = Socket()
                s.connect(InetSocketAddress(address, port), 6000)
                s.soTimeout = RoomHost.SILENCE
                Pipe(s, "convidado", packs = true).apply {
                    limit = Pipe.LARGE
                    start({ type, body -> synchronized(lock) { if (!closed) inside = hear(this, type, body) || inside } }, gone::countDown)
                }
            }.getOrNull()
            if (p != null) {
                gone.await()
                synchronized(lock) { pipe = null }
            }
            val now = System.nanoTime()
            been = been || inside
            if (inside) deadline = now + TimeUnit.SECONDS.toNanos(if (rooms.value?.playing == true && !left) 600 else 20)
            synchronized(lock) {
                if (closed) return
                val out = refused ?: if (!been) Tie.Out(Refusal.NO_ANSWER) else if (now > deadline) Tie.Out(Refusal.BROKEN) else null
                if (out != null) return end(out)
                ties.value = Tie.Retrying
            }
            Thread.sleep(1500)
        }
    }

    private fun end(why: Tie.Out) {
        closed = true
        door?.close() // o motor segue sozinho, com a máquina no lugar dos outros
        outside.value = false
        ties.value = why
    }

    /** Verdadeiro quando a sala nos deixou entrar. */
    private fun hear(from: Pipe, type: Int, body: ByteArray): Boolean {
        val b = body.open()
        when (type) {
            Tell.WHO -> {
                val theirs = b.readInt()
                val room = ByteArray(16).also(b::readFully)
                val nonce = ByteArray(16).also(b::readFully)
                from.send(Ask.HELLO, frame {
                    writeUTF(MAGIC)
                    writeInt(if (theirs == PROTOCOL) PROTOCOL else -1)
                    writeUTF(version)
                    writeUTF(catalog.mark)
                    write(digest(nonce, password.toByteArray()))
                    writeUTF(hex(digest(me.secret.toByteArray(), room)).take(32)) // em cada sala, um segredo
                    writeUTF(me.name)
                    writeUTF(heroText(me.hero))
                    writeUTF(me.race)
                })
            }
            Tell.WELCOME -> {
                pipe = from
                asked = ""
                ties.value = Tie.In
                tellMotor()
                return true
            }
            Tell.REFUSED -> refused = Tie.Out(Refusal.entries.getOrElse(b.readUnsignedByte()) { Refusal.BROKEN }, clean(b.readUTF(), 40))
            Tell.ROOM -> room(Room.read(b))
            Tell.TALK -> {
                val kind = Talk.Kind.entries.getOrNull(b.readUnsignedByte()) ?: return false
                note(Talk(kind, clean(b.readUTF(), NAME), clean(b.readUTF(), LINE), b.readByte().toInt()))
            }
            Tell.START -> begin(b.readUnsignedByte(), b.readBoolean(), Script.read(b.readUTF()))
            Tell.GAME -> if (body.isNotEmpty()) door?.send(body[0].toInt(), body.copyOfRange(1, body.size))
            Tell.MAP -> {
                val mark = b.readUTF()
                if (mark == asked && catalog.shelf?.take(mark, b.readBytes()) != null) rooms.value?.let { room(it) }
            }
            Tell.PONG -> ping = ((System.nanoTime() - b.readLong()) / 1_000_000).toInt().coerceIn(0, 60_000)
        }
        return false
    }

    private fun room(r: Room) {
        rooms.value = r
        val mine = r.people[r.me] ?: return
        ready = mine.ready
        if (r.homemade && asked != r.mapMark && !r.mapIn(catalog) && catalog.shelf?.find(r.mapMark) == null) {
            asked = r.mapMark
            pipe?.send(Ask.MAP, frame { writeUTF(asked) })
        }
        if (mine.hasMap != r.mapIn(catalog)) tellSeat(r.battle.seats[r.me], ready)
        if (r.playing || door == null) return
        door?.close() // todos saíram: a mesa volta a se arrumar
        door = null
        motor = Motor.GONE
        outside.value = false
    }

    /** [again]: a partida já corria quando chegamos. */
    private fun begin(side: Int, again: Boolean, common: Map<String, String>) {
        val map = common["map"].orEmpty()
        if (side >= Hub.SIDES || !map.startsWith("random:") && catalog.map(map) == null) return
        this.side = side
        script = common
        if (door != null) return // caímos e voltamos com a partida aberta
        left = false
        opening = 0
        door = EngineDoor({
            synchronized(lock) {
                opening = random.nextInt()
                motor = Motor.OPENING
            }
        }, { type, body -> synchronized(lock) { fromMotor(type, body) } }) {
            synchronized(lock) {
                motor = Motor.GONE
                tellMotor()
                returned()
            }
        }
        // Na volta de quem fechou o aplicativo, a escolha é dele.
        if (again) outside.value = true else onStart(local(script, door!!, side))
    }

    private fun fromMotor(type: Int, body: ByteArray) {
        if (type == Up.READY) {
            if (body.size < 4) return
            motor = Motor.READY
            sum = body.word()
            return tellMotor()
        }
        if (type == Up.BYE) left = true
        pipe?.send(Ask.GAME, byteArrayOf(type.toByte()) + body)
    }

    private fun tellMotor() {
        if (opening != 0 && !left) pipe?.send(Ask.ENGINE, frame { writeInt(opening); writeByte(motor); writeInt(sum) })
    }

    private fun tellSeat(s: Seat, ready: Boolean) {
        val r = rooms.value ?: return
        pipe?.send(Ask.SEAT, frame {
            writeUTF(s.race)
            writeByte(s.team)
            writeByte(s.color)
            writeInt(s.resources)
            writeBoolean(ready)
            writeUTF(if (r.mapIn(catalog)) r.mapMark else "-")
        })
    }

    override fun change(f: (Seat) -> Seat): Unit = synchronized(lock) {
        val r = rooms.value ?: return
        tellSeat(f(r.battle.seats[r.me]), ready)
    }

    fun setReady(on: Boolean): Unit = synchronized(lock) {
        val r = rooms.value ?: return
        tellSeat(r.battle.seats[r.me], on)
    }

    override fun move(to: Int) {
        synchronized(lock) { pipe?.send(Ask.MOVE, frame { writeByte(to) }) }
    }

    override fun hero(h: Hero) {
        synchronized(lock) {
            me = me.copy(hero = h)
            pipe?.send(Ask.HERO, frame { writeUTF(heroText(h)) })
        }
    }

    override fun say(text: String) {
        synchronized(lock) { pipe?.send(Ask.TALK, frame { writeUTF(clean(text, LINE)) }) }
    }

    override fun back(): Unit = synchronized(lock) {
        val d = door ?: return
        outside.value = false
        onStart(local(script, d, side))
    }

    override fun giveUp() {
        synchronized(lock) {
            outside.value = false
            left = true
            pipe?.send(Ask.GAME, byteArrayOf(Up.BYE.toByte()))
        }
    }

    override fun returned() = synchronized(lock) {
        outside.value = !closed && !left && door != null && door?.open != true && rooms.value?.playing == true
    }

    override fun close() {
        synchronized(lock) {
            if (closed) return
            pipe?.send(Ask.LEAVE)
            pipe?.finish()
            end(Tie.Out(Refusal.CLOSED))
        }
    }

    private companion object {
        val random = SecureRandom()
    }
}
