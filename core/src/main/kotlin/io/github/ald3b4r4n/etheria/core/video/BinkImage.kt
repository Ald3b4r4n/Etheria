package io.github.ald3b4r4n.etheria.core.video

import java.io.IOException

/** Decodifica as imagens de um vídeo Bink, na ordem. Cada quadro parte do anterior. */
class BinkImage(val width: Int, val height: Int) {
    /** Um plano de cor: brilho ou uma das duas diferenças. */
    private class Plane(val wide: Int, val high: Int) {
        val stride = wide * 8
        val lines = high * 8
        var now = ByteArray(stride * lines)
        var before = ByteArray(stride * lines)
        fun turn() { val t = now; now = before; before = t }
    }

    private val luma = Plane((width + 7) shr 3, (height + 7) shr 3)
    private val chroma = List(2) { Plane((width + 15) shr 4, (height + 15) shr 4) }

    /** Uma lista de valores do mesmo tipo (tipos de bloco, cores, movimentos…), que chega em pedaços, linha a linha. */
    private class Queue(room: Int) {
        val data = IntArray(room)
        var lengthBits = 0
        var read = 0
        var write = 0
        var open = true
        var tree = Tree()
        fun reset(bits: Int) { lengthBits = bits; read = 0; write = 0; open = true }
        fun next(): Int { if (read >= write) throw IOException("quadro corrompido"); return data[read++] }
        fun put(v: Int) { if (write >= data.size) throw IOException("quadro corrompido"); data[write++] = v }
        fun fill(v: Int, count: Int) { if (count > data.size - write) throw IOException("quadro corrompido"); data.fill(v, write, write + count); write += count }
    }

    /** Uma das dezesseis árvores, com os símbolos embaralhados para este quadro. */
    private class Tree {
        private var codes = BinkTables.trees[0]
        private val symbols = IntArray(16)

        fun read(b: BitReader) {
            val which = b.bits(4)
            codes = BinkTables.trees[which]
            for (i in 0..15) symbols[i] = i
            if (which == 0) return
            if (b.bit()) {
                val seen = BooleanArray(16)
                var count = 0
                repeat(b.bits(3) + 1) { val s = b.bits(4); symbols[count++] = s; seen[s] = true }
                for (s in 0..15) if (!seen[s] && count < 16) symbols[count++] = s
            } else {
                // Os símbolos vêm de uma ordenação por intercalação: cada bit diz de qual metade sai o próximo.
                val other = IntArray(16)
                repeat(b.bits(2) + 1) { level ->
                    val half = 1 shl level
                    for (from in 0 until 16 step half * 2) {
                        var one = from
                        var two = from + half
                        for (to in from until from + half * 2) {
                            val second = if (one == from + half) true else if (two == from + half * 2) false else b.bit()
                            other[to] = symbols[if (second) two++ else one++]
                        }
                    }
                    other.copyInto(symbols)
                }
            }
        }

        fun next(b: BitReader): Int {
            val e = codes[b.peek(7)].toInt()
            b.skip(e and 15)
            return symbols[e shr 4 and 15]
        }
    }

    private val queues: List<Queue>
    private val highColors = List(16) { Tree() }
    private var lastColor = 0
    private val block = IntArray(64)
    private val colors = IntArray(64)
    private val order = IntArray(128)
    private val modes = IntArray(128)
    private val found = IntArray(64)
    private val half = IntArray(64)

    init {
        val blocks = luma.wide * luma.high
        queues = List(9) { Queue(when (it) { COLORS -> blocks * 64 + 64; PATTERNS -> blocks * 8 + 64; RUNS -> blocks * 48 + 64; else -> blocks + 64 }) }
    }

    /** Decodifica o próximo quadro. */
    fun decode(data: ByteArray) {
        val b = BitReader(data, 0, data.size)
        b.skip(32)
        // A segunda diferença de cor vem antes da primeira.
        for ((i, plane) in listOf(luma, chroma[1], chroma[0]).withIndex()) {
            plane.turn()
            if (b.done) plane.before.copyInto(plane.now) else plane(plane, b, if (i == 0) width else maxOf(width shr 1, 8))
        }
    }

    private fun plane(p: Plane, b: BitReader, pixels: Int) {
        begin(p, b, pixels)
        for (by in 0 until p.high) {
            types(queues[TYPES], b); types(queues[SUBTYPES], b)
            colors(queues[COLORS], b); patterns(queues[PATTERNS], b)
            motions(queues[MOVE_X], b); motions(queues[MOVE_Y], b)
            levels(queues[INTRA], b, false); levels(queues[INTER], b, true)
            runs(queues[RUNS], b)
            var bx = 0
            while (bx < p.wide) {
                val at = by * 8 * p.stride + bx * 8
                val type = queues[TYPES].next()
                // Bloco em dobro ocupa 16 × 16: nas linhas ímpares ele já está pronto.
                if (type == 1) {
                    if (by and 1 == 0 && bx and 1 == 0) doubled(p, b, at, bx + 1 < p.wide && by + 1 < p.high)
                    bx += 2
                    continue
                }
                when (type) {
                    0 -> copy(p, at, 0, 0)
                    2 -> move(p, at)
                    3 -> { runs(b); put(p, at) }
                    4 -> { move(p, at); residue(b, b.bits(7)); add(p, at) }
                    5 -> { transform(b, queues[INTRA].next(), BinkTables.intra); inverse(); put(p, at, block) }
                    6 -> { colors.fill(queues[COLORS].next()); put(p, at) }
                    7 -> { move(p, at); transform(b, queues[INTER].next(), BinkTables.inter); inverse(); add(p, at) }
                    8 -> { patterned(); put(p, at) }
                    9 -> { raw(); put(p, at) }
                    else -> throw IOException("bloco desconhecido")
                }
                bx++
            }
        }
        b.align32()
    }

    // --- as listas ---------------------------------------------------------------

    private fun begin(p: Plane, b: BitReader, pixels: Int) {
        fun size(v: Int) = 32 - Integer.numberOfLeadingZeros(v + 511)
        val across = ((pixels + 7) and 7.inv()) shr 3
        for ((i, q) in queues.withIndex()) {
            q.reset(when (i) { SUBTYPES -> size((((pixels + 7) and 7.inv()) + 7) shr 4); COLORS -> size(p.wide * 64); PATTERNS -> size(p.wide * 8); RUNS -> size(p.wide * 48); else -> size(across) })
            if (i == COLORS) { highColors.forEach { it.read(b) }; lastColor = 0 }
            if (i != INTRA && i != INTER) q.tree.read(b)
        }
    }

    /** Quantos valores chegam agora para a lista: zero se ainda há sobra ou se ela acabou. */
    private fun more(q: Queue, b: BitReader): Int {
        if (!q.open || q.read < q.write) return 0
        q.read = 0; q.write = 0
        val count = b.bits(q.lengthBits)
        if (count == 0) q.open = false
        return count
    }

    private fun types(q: Queue, b: BitReader) {
        val count = more(q, b)
        if (count == 0) return
        if (b.bit()) return q.fill(b.bits(4), count)
        var last = 0
        while (q.write < count) {
            val v = q.tree.next(b)
            if (v < 12) { last = v; q.put(v) } else q.fill(last, when (v) { 12 -> 4; 13 -> 8; 14 -> 12; else -> 32 })
        }
    }

    private fun color(q: Queue, b: BitReader): Int { lastColor = highColors[lastColor].next(b); return (lastColor shl 4) or q.tree.next(b) }
    private fun colors(q: Queue, b: BitReader) {
        val count = more(q, b)
        if (count == 0) return
        if (b.bit()) q.fill(color(q, b), count) else repeat(count) { q.put(color(q, b)) }
    }

    private fun patterns(q: Queue, b: BitReader) = repeat(more(q, b)) { val low = q.tree.next(b); q.put(low or (q.tree.next(b) shl 4)) }

    private fun motions(q: Queue, b: BitReader) {
        val count = more(q, b)
        if (count == 0) return
        if (b.bit()) q.fill(b.signed(4), count) else repeat(count) { val v = q.tree.next(b); q.put(if (v != 0 && b.bit()) -v else v) }
    }

    private fun runs(q: Queue, b: BitReader) {
        val count = more(q, b)
        if (count == 0) return
        if (b.bit()) q.fill(b.bits(4), count) else repeat(count) { q.put(q.tree.next(b)) }
    }

    /** O nível médio de cada bloco transformado: o primeiro inteiro, os outros pela diferença. */
    private fun levels(q: Queue, b: BitReader, signed: Boolean) {
        var left = more(q, b)
        if (left == 0) return
        var v = if (signed) b.signed(10) else b.bits(11)
        q.put(v)
        left--
        while (left > 0) {
            val group = minOf(left, 8)
            val size = b.bits(4)
            repeat(group) { if (size > 0) v += b.signed(size); q.put(v) }
            left -= group
        }
    }

    // --- os blocos ---------------------------------------------------------------

    private fun runs(b: BitReader) {
        val path = BinkTables.runs[b.bits(4)]
        val lengths = queues[RUNS]
        val from = queues[COLORS]
        var i = 0
        do {
            val run = lengths.next() + 1
            if (i + run > 64) throw IOException("quadro corrompido")
            if (b.bit()) { val v = from.next(); repeat(run) { colors[path[i++]] = v } } else repeat(run) { colors[path[i++]] = from.next() }
        } while (i < 63)
        if (i == 63) colors[path[63]] = from.next()
    }

    private fun patterned() {
        val off = queues[COLORS].next()
        val on = queues[COLORS].next()
        for (y in 0..7) { val row = queues[PATTERNS].next(); for (x in 0..7) colors[y * 8 + x] = if (row shr x and 1 != 0) on else off }
    }

    private fun raw() { for (i in 0..63) colors[i] = queues[COLORS].next() }

    private fun doubled(p: Plane, b: BitReader, at: Int, whole: Boolean) {
        when (queues[SUBTYPES].next()) {
            3 -> runs(b)
            5 -> { transform(b, queues[INTRA].next(), BinkTables.intra); inverse(); for (i in 0..63) colors[i] = block[i] and 255 }
            6 -> colors.fill(queues[COLORS].next())
            8 -> patterned()
            9 -> raw()
            else -> throw IOException("bloco desconhecido")
        }
        if (!whole) return
        for (y in 0..15) for (x in 0..15) p.now[at + y * p.stride + x] = colors[(y shr 1) * 8 + (x shr 1)].toByte()
    }

    private fun move(p: Plane, at: Int) { val dx = queues[MOVE_X].next(); copy(p, at, dx, queues[MOVE_Y].next()) }

    private fun copy(p: Plane, at: Int, dx: Int, dy: Int) {
        val x = (at % p.stride + dx).coerceIn(0, p.stride - 8)
        val y = (at / p.stride + dy).coerceIn(0, p.lines - 8)
        for (row in 0..7) System.arraycopy(p.before, (y + row) * p.stride + x, p.now, at + row * p.stride, 8)
    }

    private fun put(p: Plane, at: Int, from: IntArray = colors) {
        for (y in 0..7) { val row = at + y * p.stride; for (x in 0..7) p.now[row + x] = from[y * 8 + x].toByte() }
    }

    private fun add(p: Plane, at: Int) {
        for (y in 0..7) { val row = at + y * p.stride; for (x in 0..7) p.now[row + x] = (p.now[row + x] + block[y * 8 + x]).toByte() }
    }

    // --- os coeficientes -----------------------------------------------------------

    /**
     * Os coeficientes chegam por planos de bits, do mais forte ao mais fraco. A lista guarda grupos ainda
     * vazios: 0 = grupo de 16 que se abre em quatro de 4; 1 = os três restantes dele; 2 = grupo de 4; 3 = um só.
     */
    private inline fun walk(from: IntArray, b: BitReader, passes: IntProgression, before: (Int) -> Boolean, hit: (Int, Int) -> Boolean) {
        var first = 64
        var last = 64
        for (v in from) { order[last] = v shr 2; modes[last++] = v and 3 }
        for (pass in passes) {
            if (!before(pass)) return
            var i = first
            while (i < last) {
                var at = order[i]
                val mode = modes[i]
                if (at or mode == 0 || !b.bit()) { i++; continue }
                if (mode == 1) {
                    modes[i] = 2
                    repeat(3) { at += 4; order[last] = at; modes[last++] = 2 }
                    continue
                }
                if (mode == 3) {
                    order[i] = 0; modes[i++] = 0
                    if (!hit(at, pass)) return
                    continue
                }
                if (mode == 0) { order[i] = at + 4; modes[i] = 1 } else { order[i] = 0; modes[i++] = 0 }
                for (k in 0..3) {
                    if (b.bit()) { order[--first] = at + k; modes[first] = 3 } else if (!hit(at + k, pass)) return
                }
            }
        }
    }

    private fun transform(b: BitReader, level: Int, quants: Array<IntArray>) {
        block.fill(0)
        block[0] = level
        var count = 0
        walk(INTRA_ORDER, b, b.bits(4) - 1 downTo 0, { true }) { at, bits ->
            val v = if (bits == 0) 1 else b.bits(bits) or (1 shl bits)
            block[BinkTables.scan[at]] = if (b.bit()) -v else v
            found[count++] = at
            true
        }
        val quant = quants[b.bits(4)]
        block[0] = (block[0] * quant[0]) shr 11
        for (i in 0 until count) { val at = BinkTables.scan[found[i]]; block[at] = (block[at] * quant[found[i]]) shr 11 }
    }

    private fun residue(b: BitReader, budget: Int) {
        block.fill(0)
        var left = budget
        var count = 0
        walk(RESIDUE_ORDER, b, b.bits(3) downTo 0, { bit ->
            for (i in 0 until count) if (b.bit()) {
                val at = found[i]
                block[at] += if (block[at] < 0) -(1 shl bit) else 1 shl bit
                if (--left < 0) return@walk false
            }
            true
        }) { at, bit ->
            val to = BinkTables.scan[at]
            found[count++] = to
            block[to] = if (b.bit()) -(1 shl bit) else 1 shl bit
            --left >= 0
        }
    }

    /** A transformada inversa: colunas, depois linhas, com a aritmética inteira do formato. */
    private fun inverse() {
        for (i in 0..7) eight(block, i, 8, half, i, 8, 0, 0)
        for (i in 0..7) eight(half, i * 8, 1, block, i * 8, 1, 0x7f, 8)
    }

    private fun eight(s: IntArray, at: Int, step: Int, d: IntArray, to: Int, by: Int, round: Int, shift: Int) {
        val s0 = s[at]; val s1 = s[at + step]; val s2 = s[at + 2 * step]; val s3 = s[at + 3 * step]
        val s4 = s[at + 4 * step]; val s5 = s[at + 5 * step]; val s6 = s[at + 6 * step]; val s7 = s[at + 7 * step]
        val a0 = s0 + s4; val a1 = s0 - s4; val a2 = s2 + s6; val a3 = (2896 * (s2 - s6)) shr 11
        val a4 = s5 + s3; val a5 = s5 - s3; val a6 = s1 + s7; val a7 = s1 - s7
        val b0 = a4 + a6
        val b1 = (3784 * (a5 + a7)) shr 11
        val b2 = ((-5352 * a5) shr 11) - b0 + b1
        val b3 = ((2896 * (a6 - a4)) shr 11) - b2
        val b4 = ((2217 * a7) shr 11) + b3 - b1
        d[to] = (a0 + a2 + b0 + round) shr shift
        d[to + by] = (a1 + a3 - a2 + b2 + round) shr shift
        d[to + 2 * by] = (a1 - a3 + a2 + b3 + round) shr shift
        d[to + 3 * by] = (a0 - a2 - b4 + round) shr shift
        d[to + 4 * by] = (a0 - a2 + b4 + round) shr shift
        d[to + 5 * by] = (a1 - a3 + a2 - b3 + round) shr shift
        d[to + 6 * by] = (a1 + a3 - a2 - b2 + round) shr shift
        d[to + 7 * by] = (a0 + a2 - b0 + round) shr shift
    }

    // --- a saída -------------------------------------------------------------------

    /** Copia um plano sem as sobras das bordas: 0 é o brilho, 1 e 2 são as diferenças de azul e de vermelho. */
    fun plane(i: Int): ByteArray {
        val p = if (i == 0) luma else chroma[i - 1]
        val w = if (i == 0) width else (width + 1) shr 1
        val h = if (i == 0) height else (height + 1) shr 1
        return ByteArray(w * h).also { for (y in 0 until h) System.arraycopy(p.now, y * p.stride, it, y * w, w) }
    }

    /** O quadro em cores (`0xAARRGGBB`), com as diferenças de cor suavizadas entre os pontos vizinhos. */
    fun colors(to: IntArray) {
        val blue = chroma[0]
        val red = chroma[1]
        for (y in 0 until height) {
            val row = y * luma.stride
            val c0 = (y shr 1) * blue.stride
            val c1 = (if (y and 1 == 0) maxOf((y shr 1) - 1, 0) else minOf((y shr 1) + 1, (height - 1) shr 1)) * blue.stride
            for (x in 0 until width) {
                val near = x shr 1
                val far = if (x and 1 == 0) maxOf(near - 1, 0) else minOf(near + 1, (width - 1) shr 1)
                fun soft(p: ByteArray) = 9 * (p[c0 + near].toInt() and 255) + 3 * (p[c0 + far].toInt() and 255) + 3 * (p[c1 + near].toInt() and 255) + (p[c1 + far].toInt() and 255) - 2048
                val l = ((luma.now[row + x].toInt() and 255) - 16) * 76309
                val u = soft(blue.now)
                val v = soft(red.now)
                val r = (l + v * 6537 + 32768) shr 16
                val g = (l - u * 1604 - v * 3330 + 32768) shr 16
                val bl = (l + u * 8263 + 32768) shr 16
                to[y * width + x] = (255 shl 24) or (r.coerceIn(0, 255) shl 16) or (g.coerceIn(0, 255) shl 8) or bl.coerceIn(0, 255)
            }
        }
    }

    private companion object {
        const val TYPES = 0
        const val SUBTYPES = 1
        const val COLORS = 2
        const val PATTERNS = 3
        const val MOVE_X = 4
        const val MOVE_Y = 5
        const val INTRA = 6
        const val INTER = 7
        const val RUNS = 8
        val INTRA_ORDER = intArrayOf(4 shl 2, 24 shl 2, 44 shl 2, (1 shl 2) or 3, (2 shl 2) or 3, (3 shl 2) or 3)
        val RESIDUE_ORDER = intArrayOf(4 shl 2, 24 shl 2, 44 shl 2, 2)
    }
}
