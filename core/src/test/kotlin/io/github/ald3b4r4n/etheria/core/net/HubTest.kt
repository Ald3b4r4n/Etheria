package io.github.ald3b4r4n.etheria.core.net

import java.util.PriorityQueue
import kotlin.random.Random
import kotlin.test.assertEquals
import kotlin.test.assertTrue
import org.junit.Test

/** A partida em rede com motores de mentira: a "simulação" deles é só somar os bytes dos turnos que chegam. */
class HubTest {
    private class Motor(val side: Int) {
        var turn = 0
        var sum = SEED
        var last = 0
        var go = false
        var alone = false
        var asked = false
        var seated = true
        val queue = ArrayDeque<ByteArray>()
        val chats = ArrayList<String>()

        fun take(type: Int, b: ByteArray) {
            when (type) {
                Down.GO -> go = true
                Down.TURN -> if (b.word() == last + 1) queue += b.also { last++ }
                Down.ASK -> asked = true
                Down.LOAD -> {
                    queue.clear()
                    turn = b.word()
                    last = turn
                    sum = b.word(4)
                    seated = b.word(8) shr side and 1 == 1
                    seats = b.word(8)
                }
                Down.CHAT -> chats += "${b[0]}/${b[1]}:" + b.decodeToString(2)
                Down.ALONE -> alone = true
            }
        }

        var seats = 255

        fun step(): ByteArray? {
            val b = queue.removeFirstOrNull() ?: return null
            assertEquals(++turn, b.word())
            for (x in b) sum = sum * 31 + x
            var at = 4
            while (at + 3 <= b.size) {
                val n = (b[at + 1].toInt() and 255) or (b[at + 2].toInt() and 255 shl 8)
                val who = b[at].toInt() and 255
                if (who and ROOM != 0) {
                    val bit = 1 shl (who and 7)
                    seats = if (b[at + 3].toInt() == 1) seats and bit.inv() else seats or bit
                }
                at += 3 + n
            }
            seated = seats shr side and 1 == 1
            return if (turn % 10 == 0) words(turn, sum) else null
        }
    }

    /** A sala, os motores e uma rede com atraso, sem passar por soquetes. */
    private class Table(sides: Map<Int, Int>, host: Int, val rng: Random, val delay: IntRange = 5..80) {
        class Post(val at: Long, val n: Int, val run: () -> Unit)
        var now = 0L
        private var count = 0
        private val post = PriorityQueue<Post>(compareBy({ it.at }, { it.n }))
        val motors = sides.keys.associateWith { Motor(it) }.toMutableMap()
        val cut = HashSet<Int>()
        val frozen = HashSet<Int>()
        private val lane = HashMap<Int, Long>()
        val hub = Hub(sides, host) { side, type, body ->
            val m = motors.getValue(side)
            if (side !in cut) send(side) { if (motors[side] === m && side !in cut) m.take(type, body) }
        }

        private fun send(side: Int, run: () -> Unit) {
            val at = maxOf(now + rng.nextInt(delay.first, delay.last + 1), lane[side] ?: 0) // TCP: não troca a ordem
            lane[side] = at
            post += Post(at, count++, run)
        }

        fun up(side: Int, type: Int, body: ByteArray = ByteArray(0)) {
            if (side !in cut) send(side) { if (side !in cut) hub.receive(side, type, body, now) }
        }

        fun ready(side: Int, sum: Int = 7) = up(side, Up.READY, words(sum))

        fun run(ms: Long, orders: Boolean = true) {
            val end = now + ms
            while (now < end) {
                now += 10
                while (post.isNotEmpty() && post.peek().at <= now) post.poll().run()
                for ((side, m) in motors) {
                    if (side in frozen) continue
                    if (m.asked) {
                        m.asked = false
                        up(side, Up.STATE, words(m.turn, m.sum, m.seats))
                    }
                    if (now % 50 == 0L) for (i in 0 until if (m.queue.size > 4) 8 else 1) m.step()?.let { up(side, Up.DONE, it) }
                    if (orders && m.go && rng.nextInt(20) == 0) up(side, Up.ORDER, rng.nextBytes(rng.nextInt(1, 30)))
                }
                if (now % 20 == 0L) hub.tick(now)
            }
        }

        fun settle() {
            run(3_000, orders = false)
            val all = motors.values.filter { !it.alone && hub.state(it.side) != Hub.State.LEFT }
            // Uns podem estar um turno à frente: adianta todos até o mesmo ponto.
            for (m in all) while (m.queue.isNotEmpty()) m.step()
            val best = all.maxOf { it.turn }
            val ahead = all.groupBy { it.turn }
            assertTrue(ahead.keys.all { best - it <= 2 }, "turnos ${ahead.keys}")
            for ((t, ms) in ahead) assertEquals(1, ms.map { it.sum }.distinct().size, "turno $t: ${ms.map { it.side to it.sum }}")
        }
    }

    @Test
    fun everyoneSeesTheSame() {
        for (seed in 1..20) {
            val t = Table(mapOf(0 to 1, 2 to 2, 5 to 1, 7 to 3), 0, Random(seed))
            for (s in listOf(2, 0, 7)) t.ready(s)
            t.run(2_000)
            assertTrue(!t.hub.started, "ainda falta um")
            t.ready(5)
            t.run(60_000)
            assertTrue(t.hub.turn in 560..600, "${t.hub.turn} turnos")
            t.settle()
            assertTrue(t.motors.values.all { t.hub.state(it.side) == Hub.State.HERE && it.seated })
        }
    }

    @Test
    fun fallAndReturn() {
        for (seed in 1..20) {
            val t = Table(mapOf(0 to 0, 1 to 1, 2 to 2), 0, Random(seed))
            t.motors.keys.forEach { t.ready(it) }
            t.run(20_000)
            // Queda curta: ninguém assume o lugar.
            t.cut += 1
            t.hub.lost(1, t.now)
            t.run(3_000)
            t.cut -= 1
            t.hub.relinked(1)
            t.run(5_000)
            assertEquals(Hub.State.HERE, t.hub.state(1))
            assertTrue(t.motors.values.all { it.seats == 255 })
            // Queda longa: a máquina assume, e devolve quando ele volta.
            t.cut += 1
            t.hub.lost(1, t.now)
            t.run(15_000)
            assertEquals(Hub.State.AWAY, t.hub.state(1))
            assertEquals(255 - 2, t.motors.getValue(0).seats)
            t.cut -= 1
            t.hub.relinked(1)
            t.run(10_000)
            assertEquals(Hub.State.HERE, t.hub.state(1))
            assertTrue(t.motors.values.all { it.seats == 255 })
            // O motor dele fechou e abriu de novo: recebe a partida de outro.
            t.cut += 2
            t.hub.lost(2, t.now)
            t.run(12_000)
            t.motors[2] = Motor(2)
            t.cut -= 2
            t.ready(2)
            t.run(10_000)
            assertEquals(Hub.State.HERE, t.hub.state(2))
            t.settle()
        }
    }

    @Test
    fun wrongCountIsFixed() {
        for (seed in 1..20) {
            val t = Table(mapOf(0 to 0, 1 to 1, 2 to 2), 0, Random(seed))
            t.ready(0)
            t.ready(1, sum = 8) // o mapa dele abriu diferente
            t.ready(2)
            t.motors.getValue(1).sum = 99
            t.run(15_000)
            assertTrue(t.motors.values.none { it.alone })
            t.settle()
            for (side in listOf(0, 1, 2)) { // qualquer um pode se perder, até o anfitrião: vale a maioria
                t.motors.getValue(side).sum++
                t.run(15_000)
                t.settle()
            }
            // Quem nunca acerta sai da partida, e os outros continuam.
            repeat(60) {
                t.motors.getValue(1).sum++
                t.run(2_000)
            }
            assertTrue(t.motors.getValue(1).alone)
            assertEquals(listOf(Hub.State.HERE, Hub.State.LEFT, Hub.State.HERE), listOf(0, 1, 2).map { t.hub.state(it) })
            t.settle()
        }
    }

    @Test
    fun slowOnesAreWaitedFor() {
        val t = Table(mapOf(0 to 0, 1 to 1), 0, Random(3))
        t.ready(0)
        t.ready(1)
        t.run(10_000)
        t.frozen += 1
        t.run(10_000)
        val stopped = t.hub.turn
        t.run(5_000)
        assertEquals(stopped, t.hub.turn) // todos esperam
        t.frozen -= 1
        t.run(10_000)
        assertTrue(t.hub.turn > stopped + 60)
        assertEquals(255, t.motors.getValue(0).seats)
        t.frozen += 1
        t.run(40_000)
        assertEquals(Hub.State.AWAY, t.hub.state(1)) // cansaram de esperar
        assertTrue(t.hub.turn > stopped + 200)
        t.frozen -= 1
        t.run(30_000)
        assertEquals(Hub.State.HERE, t.hub.state(1))
        t.settle()
    }

    @Test
    fun allGoneAndBack() {
        for (early in listOf(700L, 20_000L)) {
            val t = Table(mapOf(0 to 0, 1 to 1), 0, Random(4))
            t.ready(0)
            t.ready(1)
            t.run(early)
            for (s in 0..1) {
                t.cut += s
                t.hub.lost(s, t.now)
            }
            t.run(30_000)
            val stopped = t.hub.turn
            for (s in 0..1) t.motors[s] = Motor(s) // os dois motores fecharam
            t.cut.clear()
            t.ready(0)
            t.ready(1)
            t.run(20_000)
            assertTrue(t.hub.turn > stopped + 50, "parou em $stopped e ficou em ${t.hub.turn}")
            t.settle()
            t.up(0, Up.BYE)
            t.run(1_000)
            assertEquals(Hub.State.LEFT, t.hub.state(0))
            t.up(1, Up.BYE)
            t.run(1_000)
            assertTrue(t.hub.over)
        }
    }

    @Test
    fun talk() {
        val t = Table(mapOf(0 to 1, 1 to 1, 2 to 2), 0, Random(5))
        t.motors.keys.forEach { t.ready(it) }
        t.run(500)
        for (scope in 0..2) t.up(0, Up.CHAT, byteArrayOf(scope.toByte()) + "oi".toByteArray())
        t.run(500)
        assertEquals(listOf("0/0:oi", "0/1:oi", "0/2:oi"), t.motors.getValue(0).chats)
        assertEquals(listOf("0/0:oi", "0/1:oi"), t.motors.getValue(1).chats)
        assertEquals(listOf("0/0:oi", "0/2:oi"), t.motors.getValue(2).chats)
    }

    private companion object {
        const val SEED = 17
    }
}
