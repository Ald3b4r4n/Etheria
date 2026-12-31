package io.github.ald3b4r4n.etheria.core.video

import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.exp
import kotlin.math.sqrt

/**
 * Decodifica o som de um vídeo Bink (o tipo de transformada de cosseno), na ordem.
 *
 * Cada bloco cobre 512 a 2048 amostras; as primeiras se misturam com o fim do bloco anterior.
 */
class BinkSound(rate: Int, private val channels: Int) {
    private val size = if (rate < 22050) 512 else if (rate < 44100) 1024 else 2048
    private val overlap = size / 16
    private val top = (rate + 1) / 2
    private val scale = 2.0 / sqrt(size.toDouble())
    private val quants = DoubleArray(96) { exp(it * 0.15289164787221953823) * scale }
    /** Onde começa cada faixa de frequências: cada uma tem a própria quantização. */
    private val bands: IntArray
    private val wave = Array(channels) { DoubleArray(size) }
    private val tail = Array(channels) { DoubleArray(overlap) }
    private val spare = DoubleArray(size)
    /** 1 / (2 cos) de cada nível da transformada, um depois do outro. */
    private val turns: DoubleArray
    private var first = true

    init {
        val used = EDGES.indexOfFirst { top <= it }.let { if (it < 0) EDGES.size else it + 1 }
        bands = IntArray(used + 1) { if (it == 0) 2 else if (it == used) size else (EDGES[it - 1] * size / top) and 1.inv() }
        turns = DoubleArray(size)
        var n = size
        while (n > 1) { for (i in 0 until n / 2) turns[n / 2 + i] = 0.5 / cos((i + 0.5) * PI / n); n /= 2 }
    }

    /** Uma parte do som: amostras de 16 bits, com os canais intercalados. */
    fun decode(data: ByteArray): ShortArray {
        if (data.size < 8) return ShortArray(0)
        val b = BitReader(data, 4, data.size)
        val fresh = size - overlap
        // O arquivo diz quantos bytes de som saem daqui; é o que encerra o último bloco.
        var out = ShortArray((int(data, 0) / 2).coerceIn(0, 1 shl 22) + fresh * channels)
        var at = 0
        while (!b.done) {
            if (!block(b)) break
            if (at + fresh * channels > out.size) out = out.copyOf(out.size * 2 + fresh * channels)
            for (i in 0 until fresh) for (c in 0 until channels) out[at++] = Math.round(wave[c][i]).coerceIn(-32768, 32767).toInt().toShort()
            b.align32()
        }
        return out.copyOf(at)
    }

    private fun number(b: BitReader): Double {
        val power = b.bits(5)
        val v = b.bits(23).toDouble() * (if (power >= 23) (1L shl (power - 23)).toDouble() else 1.0 / (1L shl (23 - power)))
        return if (b.bit()) -v else v
    }

    private fun block(b: BitReader): Boolean {
        b.skip(2)
        for (w in wave) {
            w[0] = number(b) * scale
            w[1] = number(b) * scale
            val quant = DoubleArray(bands.size - 1) { quants[minOf(b.bits(8), 95)] }
            if (b.done) return false
            var band = 0
            var q = quant[0]
            var i = 2
            while (i < size) {
                val end = minOf(i + (if (b.bit()) RUNS[b.bits(4)] else 1) * 8, size)
                val bits = b.bits(4)
                if (bits == 0) {
                    w.fill(0.0, i, end)
                    i = end
                    while (bands[band] < i) q = quant[band++]
                } else while (i < end) {
                    if (bands[band] == i) q = quant[band++]
                    val v = b.signed(bits)
                    w[i++] = q * v
                }
            }
            back(w, 0, size, spare)
        }
        val count = overlap * channels
        for (c in 0 until channels) {
            val w = wave[c]
            if (!first) for (i in 0 until overlap) { val k = i * channels + c; w[i] = (tail[c][i] * (count - k) + w[i] * k) / count }
            System.arraycopy(w, size - overlap, tail[c], 0, overlap)
        }
        first = false
        return true
    }

    /** Transformada de cosseno inversa: separa as frequências pares das ímpares e junta as duas metades. */
    private fun back(v: DoubleArray, at: Int, n: Int, t: DoubleArray) {
        if (n == 1) return
        val h = n / 2
        t[at] = v[at]
        t[at + h] = v[at + 1]
        for (i in 1 until h) { t[at + i] = v[at + 2 * i]; t[at + h + i] = v[at + 2 * i - 1] + v[at + 2 * i + 1] }
        back(t, at, h, v)
        back(t, at + h, h, v)
        for (i in 0 until h) {
            val x = t[at + i]
            val y = t[at + h + i] * turns[h + i]
            v[at + i] = x + y
            v[at + n - 1 - i] = x - y
        }
    }

    private companion object {
        val EDGES = intArrayOf(100, 200, 300, 400, 510, 630, 770, 920, 1080, 1270, 1480, 1720, 2000, 2320, 2700, 3150, 3700, 4400, 5300, 6400, 7700, 9500, 12000, 15500, 24500)
        val RUNS = intArrayOf(2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 32, 64)
    }
}
