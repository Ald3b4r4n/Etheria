package io.github.ald3b4r4n.etheria.core.video

/** Lê bits do mais baixo para o mais alto; depois do fim, só vêm zeros. */
internal class BitReader(private val data: ByteArray, from: Int, to: Int) {
    private val start = from.toLong() * 8
    private val end = to.toLong() * 8
    private var at = start

    val done get() = at >= end

    private fun byte(i: Int) = if (i.toLong() * 8 < end && i < data.size) data[i].toInt() and 255 else 0

    fun peek(count: Int): Int {
        val i = (at ushr 3).toInt()
        val shift = (at and 7).toInt()
        val word = byte(i).toLong() or (byte(i + 1).toLong() shl 8) or (byte(i + 2).toLong() shl 16) or (byte(i + 3).toLong() shl 24) or (byte(i + 4).toLong() shl 32)
        return ((word ushr shift) and ((1L shl count) - 1)).toInt()
    }

    fun skip(count: Int) { at += count }
    fun bits(count: Int): Int = if (count == 0) 0 else peek(count).also { at += count }
    fun bit(): Boolean {
        val i = (at ushr 3).toInt()
        val b = byte(i) ushr (at and 7).toInt() and 1
        at++
        return b != 0
    }

    /** Um número seguido do sinal, que só existe quando ele não é zero. */
    fun signed(count: Int): Int { val v = bits(count); return if (v != 0 && bit()) -v else v }
    fun align32() { at = start + ((at - start + 31) and 31L.inv()) }
}
