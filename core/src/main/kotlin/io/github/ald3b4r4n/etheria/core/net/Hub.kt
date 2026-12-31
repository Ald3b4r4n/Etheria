package io.github.ald3b4r4n.etheria.core.net

import java.io.ByteArrayOutputStream

/**
 * O coração da partida em rede. Os aparelhos não trocam o que acontece no mapa, só as ordens: a cada décimo de
 * segundo daqui sai um turno com as ordens de todos, na mesma sequência para cada um, e a simulação, que é sempre
 * igual para as mesmas ordens, faz o resto. Aqui também se espera quem ficou para trás, a máquina assume o lugar de
 * quem caiu, e quem voltou (ou perdeu a conta) recebe uma cópia da partida de outro aparelho.
 *
 * Não conhece soquetes nem relógio: [out] leva um recado ao motor de um lado, e quem chama diz que horas são.
 */
class Hub(sides: Map<Int, Int>, private val host: Int, private val out: (side: Int, type: Int, body: ByteArray) -> Unit) {
    enum class State { HERE, LOADING, AWAY, LEFT }

    private inner class Player(val side: Int, val team: Int) {
        var state = State.LOADING
        var linked = false
        var ready: Int? = null
        /** Até que turno o motor dele já jogou, e a partir de qual a conta dele vale. */
        var done = 0
        var trust = 0
        var needsCopy = false
        var slowSince = NEVER
        var lostAt = NEVER
        val copies = ArrayDeque<Long>()
        val orders = ArrayDeque<ByteArray>()
        val sound: Boolean get() = linked && !needsCopy && state != State.LEFT && ready != null
    }

    private val players = sides.map { (side, team) -> Player(side, team) }.sortedBy { it.side }
    private val log = ArrayList<ByteArray>()
    private val decisions = ArrayList<Pair<Int, Int>>()
    private val sums = java.util.TreeMap<Int, MutableMap<Int, Int>>()
    private var next = 0L
    private var firstReady = NEVER
    private var asked: Player? = null
    private var askedAt = 0L
    private var told = ByteArray(0)
    private var quietSince = NEVER

    var started = false
        private set

    /** Não sobrou ninguém: a sala pode voltar a se arrumar. */
    var over = false
        private set
    val turn: Int get() = log.size

    fun state(side: Int): State? = player(side)?.state

    private fun player(side: Int) = players.firstOrNull { it.side == side }

    /** O que o motor de um lado mandou. */
    fun receive(side: Int, type: Int, body: ByteArray, now: Long) {
        val p = player(side) ?: return
        if (over || p.state == State.LEFT) return
        when (type) {
            Up.READY -> {
                if (body.size < 4) return
                p.linked = true
                p.lostAt = NEVER
                p.ready = body.word()
                p.done = 0
                if (firstReady == NEVER) firstReady = now
                if (started) { // abriu de novo no meio da partida
                    if (p.state == State.HERE) takeOver(p)
                    p.state = State.AWAY
                    greet(p)
                    p.needsCopy = true
                }
            }
            Up.ORDER -> if (started && p.state == State.HERE && p.orders.size < 256 && body.size in 1..MAX_ORDER) p.orders += body
            Up.DONE -> if (body.size >= 8) done(p, body.word(), body.word(4), now)
            Up.STATE -> if (body.size > 4 && p === asked) copied(p, body)
            Up.CHAT -> if (body.size in 2..MAX_CHAT) {
                val scope = body[0].toInt()
                val frame = byteArrayOf(side.toByte()) + body
                players.filter { it.linked && it.state != State.LEFT && (it === p || scope == 0 || (it.team == p.team) == (scope == 1)) }.forEach { out(it.side, Down.CHAT, frame) }
            }
            Up.BYE -> {
                if (started && p.state == State.HERE) takeOver(p)
                p.state = State.LEFT
                p.linked = false
            }
        }
    }

    /** A ligação com o aparelho caiu, ou o motor dele fechou. */
    fun lost(side: Int, now: Long) {
        val p = player(side) ?: return
        if (!p.linked) return
        p.linked = false
        p.lostAt = now
        if (asked === p) asked = null
    }

    /** A ligação voltou com o motor ainda aberto: ele recebe de novo os turnos que não confirmou. */
    fun relinked(side: Int) {
        val p = player(side) ?: return
        if (p.linked || p.state == State.LEFT || p.ready == null) return
        p.linked = true
        p.lostAt = NEVER
        greet(p)
        if (started && !p.needsCopy) replay(p, p.done)
    }

    private fun greet(p: Player) {
        if (started) out(p.side, Down.GO, NONE)
        if (told.isNotEmpty()) out(p.side, Down.SEATS, told)
    }

    fun tick(now: Long) {
        if (over) return
        if (!started) begin(now) else advance(now)
        tellSeats()
        if (players.all { it.state == State.LEFT }) over = true
        if (players.none { it.linked }) {
            if (quietSince == NEVER) quietSince = now
            else if (now - quietSince > ABANDONED) over = true
        } else quietSince = NEVER
    }

    private fun begin(now: Long) {
        val late = players.filter { it.state == State.LOADING && it.ready == null }
        if (firstReady == NEVER || late.isNotEmpty() && now - firstReady < LOAD_TIME) return
        started = true
        next = now
        late.forEach(::takeOver)
        val truth = (player(host)?.ready ?: players.firstNotNullOfOrNull { it.ready })
        for (p in players) {
            if (p.ready == null || p.state == State.LEFT) continue
            p.state = State.HERE
            out(p.side, Down.GO, NONE)
            if (p.ready != truth) mislaid(p, now) // o mapa dele não abriu igual
        }
    }

    private fun advance(now: Long) {
        for (p in players) {
            if (p.state != State.HERE) continue
            if (!p.linked && now - p.lostAt > GRACE) takeOver(p)
            else if (turn - p.done > BEHIND) {
                if (p.slowSince == NEVER) p.slowSince = now
                else if (now - p.slowSince > PATIENCE) takeOver(p)
            } else p.slowSince = NEVER
        }
        copies(now)
        // Todos tinham caído e a partida parou: quem voltou e já alcançou os outros não tem turno novo para provar isso.
        if (players.none { it.state == State.HERE }) players.filter { it.state == State.AWAY && it.sound && turn - it.done < CAUGHT_UP }.forEach(::giveBack)
        val here = players.filter { it.state == State.HERE }
        if (here.isEmpty() || here.any { it.slowSince != NEVER }) {
            next = now + TURN
            return
        }
        if (now - next > 5 * TURN) next = now // este aparelho engasgou: não despeja os turnos atrasados
        while (now >= next) {
            next += TURN
            emit()
        }
    }

    private fun emit() {
        val b = ByteArrayOutputStream()
        b.write(words(turn + 1))
        for ((side, what) in decisions) {
            b.write(ROOM or side)
            b.write(1)
            b.write(0)
            b.write(what)
        }
        decisions.clear()
        for (p in players) {
            var room = MAX_TURN
            while (p.orders.isNotEmpty() && room >= p.orders.first().size) {
                val o = p.orders.removeFirst()
                room -= o.size + 16
                b.write(p.side)
                b.write(o.size and 255)
                b.write(o.size shr 8)
                b.write(o)
            }
        }
        val t = b.toByteArray()
        log += t
        players.filter { it.sound }.forEach { out(it.side, Down.TURN, t) }
    }

    private fun replay(p: Player, after: Int) {
        for (i in after until log.size) out(p.side, Down.TURN, log[i])
    }

    private fun takeOver(p: Player) {
        p.state = State.AWAY
        p.slowSince = NEVER
        p.orders.clear()
        decisions += p.side to 1
    }

    private fun giveBack(p: Player) {
        p.state = State.HERE
        decisions += p.side to 0
    }

    // ---- a mesma partida em todos os aparelhos

    private fun done(p: Player, turn: Int, sum: Int, now: Long) {
        if (turn > this.turn || p.needsCopy) return
        p.done = maxOf(p.done, turn)
        if (p.state == State.AWAY && this.turn - turn < CAUGHT_UP) giveBack(p)
        if (turn <= p.trust) return // conta feita antes de receber a cópia
        sums.getOrPut(turn) { HashMap() }[p.side] = sum
        compare(turn, now)
    }

    private fun compare(turn: Int, now: Long) {
        val all = sums[turn] ?: return
        if (players.any { it.state == State.HERE && it.linked && !it.needsCopy && it.trust < turn && it.side !in all }) return
        sums.headMap(turn, true).clear()
        val groups = all.entries.groupBy({ it.value }, { it.key })
        if (groups.size < 2) return
        // Vale a conta da maioria; no empate, a do anfitrião.
        val truth = groups.maxWith(compareBy({ it.value.size }, { host in it.value })).key
        all.filter { it.value != truth }.keys.forEach { side -> player(side)?.let { mislaid(it, now) } }
    }

    private fun mislaid(p: Player, now: Long) {
        p.copies += now
        while (p.copies.isNotEmpty() && now - p.copies.first() > 180_000) p.copies.removeFirst()
        if (p.copies.size > MOST_COPIES) { // os dados dele são outros: não adianta insistir
            if (p.state == State.HERE) takeOver(p)
            out(p.side, Down.ALONE, NONE)
            p.state = State.LEFT
            return
        }
        p.needsCopy = true
    }

    /** Pede a cópia a quem está em dia. Sem ninguém, ele refaz o caminho desde o último turno que jogou. */
    private fun copies(now: Long) {
        if (players.none { it.needsCopy && it.linked && it.state != State.LEFT }) return
        if (asked != null && now - askedAt < COPY_TIME) return
        val from = players.filter { it.sound && it !== asked }.maxWithOrNull(compareBy({ it.state == State.HERE }, { it.side == host }, { it.done }))
        asked = from
        askedAt = now
        if (from != null) return out(from.side, Down.ASK, NONE)
        for (p in players) if (p.needsCopy && p.linked) {
            p.needsCopy = false
            p.trust = turn
            replay(p, p.done)
        }
    }

    private fun copied(from: Player, body: ByteArray) {
        asked = null
        val at = body.word()
        if (at !in 0..turn) return
        for (p in players) {
            if (!p.needsCopy || !p.linked || p === from) continue
            out(p.side, Down.LOAD, body)
            p.needsCopy = false
            p.trust = turn
            p.done = at
            replay(p, at)
        }
    }

    private fun tellSeats() {
        val b = ByteArray(SIDES + 1)
        for (p in players) {
            val s = if (!started && p.state == State.LOADING && p.ready != null) State.HERE else p.state
            b[p.side] = (s.ordinal + 1).toByte()
            if (if (started) p.slowSince != NEVER else s == State.LOADING) b[SIDES] = (b[SIDES].toInt() or (1 shl p.side)).toByte()
        }
        if (b.contentEquals(told)) return
        told = b
        players.filter { it.linked && it.state != State.LEFT }.forEach { out(it.side, Down.SEATS, b) }
    }

    companion object {
        /** Milissegundos de um turno: dois passos da simulação (kTurnTicks). */
        const val TURN = 100L
        const val SIDES = 8

        /** Quantos turnos alguém pode ficar para trás antes de todos esperarem por ele, e por quanto tempo esperam. */
        const val BEHIND = 35
        const val PATIENCE = 20_000L
        const val GRACE = 8_000L
        const val LOAD_TIME = 120_000L
        private const val COPY_TIME = 10_000L
        private const val ABANDONED = 600_000L
        private const val CAUGHT_UP = 15
        private const val MOST_COPIES = 5
        private const val MAX_ORDER = 8192
        private const val MAX_TURN = 24_000
        private const val MAX_CHAT = 600
        private const val NEVER = Long.MIN_VALUE
        private val NONE = ByteArray(0)
    }
}
