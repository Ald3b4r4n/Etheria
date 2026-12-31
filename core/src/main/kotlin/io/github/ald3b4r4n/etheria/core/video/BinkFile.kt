package io.github.ald3b4r4n.etheria.core.video

import java.io.Closeable
import java.io.File
import java.io.IOException
import java.io.RandomAccessFile

/**
 * Um vídeo do jogo original (`Video/<nome>.bik`, formato Bink da versão "i").
 *
 * O arquivo é um índice de quadros; cada quadro traz o pedaço de som correspondente e, em seguida,
 * a imagem. Aqui só se lê o arquivo: a imagem sai de [BinkImage] e o som, de [BinkSound].
 */
class BinkFile(file: File) : Closeable {
    private val input = RandomAccessFile(file, "r")
    val width: Int
    val height: Int
    val frames: Int
    /** Quadros por segundo. */
    val rate: Double
    /** Amostras por segundo e canais do som; zero em vídeo mudo. */
    val soundRate: Int
    val channels: Int
    private val tracks: Int
    private val offsets: LongArray

    init {
        try {
            val head = ByteArray(44)
            if (input.length() < head.size) throw IOException("vídeo cortado: ${file.name}")
            input.readFully(head)
            if (String(head, 0, 4, Charsets.ISO_8859_1) != "BIKi") throw IOException("formato de vídeo desconhecido: ${file.name}")
            frames = int(head, 8)
            width = int(head, 20)
            height = int(head, 24)
            val per = int(head, 32)
            if (frames !in 1..1_000_000 || width !in 8..4096 || height !in 8..4096 || per <= 0) throw IOException("cabeçalho inválido: ${file.name}")
            rate = int(head, 28).toDouble() / per
            tracks = int(head, 40)
            if (tracks !in 0..16 || rate <= 0) throw IOException("cabeçalho inválido: ${file.name}")
            val sound = ByteArray(tracks * 12).also { input.readFully(it) }
            // O som é sempre o de transformada de cosseno (bit 12); o outro tipo não aparece neste jogo.
            val flags = if (tracks > 0) int(sound, tracks * 4) else 0
            val known = tracks > 0 && (flags ushr 16) and 0x1000 != 0
            soundRate = if (known) flags and 0xffff else 0
            channels = if (!known) 0 else if ((flags ushr 16) and 0x2000 != 0) 2 else 1
            val table = ByteArray((frames + 1) * 4).also { input.readFully(it) }
            offsets = LongArray(frames + 1) { int(table, it * 4).toLong() and 0xfffffffeL }
            offsets[frames] = minOf(if (offsets[frames] == 0L) input.length() else offsets[frames], input.length())
        } catch (e: Exception) {
            input.close()
            throw if (e is IOException) e else IOException(e)
        }
    }

    val seconds get() = frames / rate

    /** O quadro inteiro, como está no arquivo. */
    @Synchronized
    private fun read(i: Int): ByteArray {
        val size = offsets[i + 1] - offsets[i]
        if (size !in 0..(16L shl 20)) throw IOException("quadro inválido")
        return ByteArray(size.toInt()).also { input.seek(offsets[i]); input.readFully(it) }
    }

    /** Onde começa a imagem do quadro, depois dos sons. */
    private fun imageAt(d: ByteArray): Int {
        var at = 0
        repeat(tracks) {
            if (at + 4 > d.size) return d.size
            val size = int(d, at)
            if (size < 0 || size > d.size - at - 4) return d.size
            at += 4 + size
        }
        return at
    }

    /** Os dados da imagem do quadro [i], prontos para [BinkImage.decode]. */
    fun image(i: Int): ByteArray = read(i).let { it.copyOfRange(imageAt(it), it.size) }

    /** Os dados do som do quadro [i] (vazio se ele não traz som). */
    fun sound(i: Int): ByteArray {
        if (channels == 0) return ByteArray(0)
        val d = read(i)
        val size = if (d.size < 4) 0 else int(d, 0)
        return if (size in 1..d.size - 4) d.copyOfRange(4, 4 + size) else ByteArray(0)
    }

    override fun close() = input.close()
}

internal fun int(b: ByteArray, at: Int) =
    (b[at].toInt() and 255) or ((b[at + 1].toInt() and 255) shl 8) or ((b[at + 2].toInt() and 255) shl 16) or ((b[at + 3].toInt() and 255) shl 24)
