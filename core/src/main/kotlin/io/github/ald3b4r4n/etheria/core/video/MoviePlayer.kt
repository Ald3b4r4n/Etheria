package io.github.ald3b4r4n.etheria.core.video

import java.io.File
import java.io.IOException
import java.io.RandomAccessFile
import kotlin.math.abs
import kotlin.math.roundToInt
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** Uma saída de som de 16 bits do aparelho, com os canais intercalados. Quem escreve é também quem fecha. */
interface SoundOut {
    /** Entrega [count] amostras a partir de [from]; espera até caberem. */
    fun write(data: ShortArray, from: Int, count: Int)

    /** Quantos instantes de som já saíram pelo alto-falante. */
    val played: Long
    fun pause()
    fun resume()
    fun close()
}

/** Toca um vídeo do jogo: a imagem segue o relógio do som, e a narração entra misturada nele. */
class MoviePlayer(private val movie: Movie, private val volume: Float, private val voiceVolume: Float, private val open: (rate: Int, channels: Int) -> SoundOut?) {
    @Volatile var paused = false

    /** Onde o vídeo está, em segundos. */
    @Volatile var position = 0.0
        private set

    /** A legenda deste instante, ou nula entre uma e outra. */
    fun caption(): String? {
        val scene = movie.scene ?: return null
        var at = scene.delay / 1000.0
        if (position < at) return null
        for ((text, time) in scene.lines) {
            at += time / 1000.0
            if (position < at) return text
        }
        return null
    }

    /** Toca até o fim. Cada imagem chega em [show] na hora dela; o vetor é reaproveitado na seguinte. */
    suspend fun play(show: (pixels: IntArray, width: Int, height: Int) -> Unit) = withContext(Dispatchers.Default) {
        BinkFile(movie.file).use { file ->
            val out = if (file.channels > 0) runCatching { open(file.soundRate, file.channels) }.getOrNull() else null
            coroutineScope {
                val clock = Clock(out, file.soundRate)
                val sound = launch(Dispatchers.IO) {
                    if (out != null) try {
                        feed(file, out)
                    } catch (_: IOException) {
                        // A placa sumiu (fone desligado, por exemplo): o vídeo segue mudo.
                    } finally {
                        clock.alone = true
                        out.close()
                    }
                }
                val image = BinkImage(file.width, file.height)
                val pixels = IntArray(file.width * file.height)
                for (i in 0 until file.frames) {
                    image.decode(file.image(i))
                    val due = i / file.rate
                    // Atrasado mais de dois quadros: decodifica (o próximo depende dele), mas não mostra.
                    if (clock.now() > due + 2 / file.rate && i < file.frames - 1) continue
                    image.colors(pixels)
                    clock.until(due)
                    show(pixels, file.width, file.height)
                }
                clock.until(file.seconds)
                sound.join()
            }
        }
    }

    /** Entre um aviso e outro da placa de som, o tempo corre pelo relógio do sistema; os avisos o acertam. */
    private inner class Clock(private val out: SoundOut?, private val rate: Int) {
        @Volatile var alone = out == null
        private var last = System.nanoTime()
        private val start = last
        private var at = 0.0

        fun now(): Double {
            val t = System.nanoTime()
            if (!paused) at += (t - last) / 1e9
            last = t
            if (!alone) {
                val heard = out!!.played / rate.toDouble()
                // A placa leva um instante para começar; se não começar, o vídeo segue sem ela.
                if (heard == 0.0) at = if (t - start < 1_500_000_000) 0.0 else at
                else at = if (abs(heard - at) > 0.2) heard else at + (heard - at) * 0.08
            }
            position = at
            return at
        }

        suspend fun until(due: Double) {
            while (true) {
                kotlin.coroutines.coroutineContext.ensureActive()
                val wait = due - now()
                if (wait <= 0) return
                delay((wait * 1000).toLong().coerceIn(1, 25))
            }
        }
    }

    private suspend fun CoroutineScope.feed(file: BinkFile, out: SoundOut) {
        val sound = BinkSound(file.soundRate, file.channels)
        val narrator = movie.scene?.voice?.let { f -> runCatching { Narrator(f, file.soundRate) }.getOrNull() }
        try {
            narrator?.silence = (movie.scene?.delay ?: 0) * file.soundRate / 1000
            val piece = file.soundRate / 20 * file.channels
            var written = 0L
            suspend fun send(data: ShortArray) {
                for (i in data.indices) data[i] = (data[i] * volume).toInt().toShort()
                narrator?.mix(data, file.channels, voiceVolume)
                var at = 0
                while (at < data.size && isActive) {
                    if (paused) {
                        out.pause()
                        while (paused && isActive) delay(20)
                        out.resume()
                        continue
                    }
                    val count = minOf(piece, data.size - at)
                    out.write(data, at, count)
                    at += count
                    written += count / file.channels
                }
            }
            for (i in 0 until file.frames) if (isActive) send(sound.decode(file.sound(i)))
            while (isActive && narrator?.over == false) send(ShortArray(piece))
            // Deixa sair o que ainda está na fila.
            var limit = 100
            while (isActive && out.played < written && limit-- > 0) delay(10)
        } finally {
            narrator?.close()
        }
    }
}

/** A narração de uma cena (.wav de 16 bits), lida aos poucos e levada à taxa do vídeo. */
internal class Narrator(file: File, private val rate: Int) {
    private val input = RandomAccessFile(file, "r")
    private var own = 0
    private var channels = 0
    private var left = 0L
    private var now = 0
    private var next = 0
    private var step = 0L
    private val buffer = ByteArray(16384)
    private var have = 0
    private var at = 0
    /** Instantes de silêncio antes da primeira palavra. */
    var silence = 0
    var over = false
        private set

    init {
        try {
            val head = ByteArray(12).also { input.readFully(it) }
            if (String(head, 0, 4, Charsets.ISO_8859_1) != "RIFF") throw IOException(file.name)
            while (left == 0L) {
                val piece = ByteArray(8).also { input.readFully(it) }
                val size = int(piece, 4).toLong() and 0xffffffffL
                when (String(piece, 0, 4, Charsets.ISO_8859_1)) {
                    "fmt " -> {
                        val f = ByteArray(size.toInt().coerceIn(16, 4096)).also { input.readFully(it) }
                        if (int(f, 0) and 0xffff != 1 || int(f, 12) ushr 16 != 16) throw IOException(file.name)
                        channels = int(f, 0) ushr 16
                        own = int(f, 4)
                    }
                    "data" -> left = minOf(size, input.length() - input.filePointer).also { if (it <= 0) throw IOException(file.name) }
                    else -> input.seek(input.filePointer + size + (size and 1))
                }
            }
            if (channels !in 1..2 || own !in 4000..192000) throw IOException(file.name)
            now = sample(); next = sample()
        } catch (e: Exception) {
            input.close()
            throw e
        }
    }

    private fun raw(): Int {
        if (at + 2 > have) {
            have = if (left < 2) 0 else input.read(buffer, 0, minOf(left, buffer.size.toLong()).toInt())
            at = 0
            if (have < 2) { have = 0; over = true; return 0 }
            left -= have
        }
        return ((buffer[at].toInt() and 255) or (buffer[at + 1].toInt() shl 8)).also { at += 2 }
    }

    private fun sample() = if (channels == 2) (raw() + raw()) / 2 else raw()

    fun mix(data: ShortArray, to: Int, volume: Float) {
        var i = 0
        while (i < data.size && !over) {
            if (silence > 0) { silence--; i += to; continue }
            val v = ((now + (next - now) * step / rate.toDouble()) * volume).roundToInt()
            repeat(to) { c -> data[i + c] = (data[i + c] + v).coerceIn(-32768, 32767).toShort() }
            step += own
            while (step >= rate) { step -= rate; now = next; next = sample() }
            i += to
        }
    }

    fun close() = input.close()
}
