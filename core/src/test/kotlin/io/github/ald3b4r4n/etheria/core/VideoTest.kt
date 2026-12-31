package io.github.ald3b4r4n.etheria.core

import io.github.ald3b4r4n.etheria.core.campaign.Episode
import io.github.ald3b4r4n.etheria.core.video.BinkFile
import io.github.ald3b4r4n.etheria.core.video.BinkImage
import io.github.ald3b4r4n.etheria.core.video.BinkSound
import io.github.ald3b4r4n.etheria.core.video.Movie
import io.github.ald3b4r4n.etheria.core.video.MoviePlayer
import io.github.ald3b4r4n.etheria.core.video.SoundOut
import java.io.File
import java.io.IOException
import java.util.zip.CRC32
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.sin
import kotlin.test.assertEquals
import kotlin.test.assertFailsWith
import kotlin.test.assertNull
import kotlin.test.assertTrue
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import org.junit.Assume.assumeTrue
import org.junit.Test

class VideoTest {
    private val game = System.getProperty("etheria.game")?.let(::File)?.takeIf { File(it, "Video").isDirectory }

    /** Imagens e som de cada vídeo, conferidos quadro a quadro com outro decodificador ao escrever este. */
    private val known = mapOf(
        "Logo" to (0x39a03d40L to 0x9650fccaL),
        "Intro" to (0x82111ecaL to 0xe8859debL),
        "Episode1" to (0xdc31482bL to 0xfe2d6d88L),
        "Episode2" to (0x1aa80bcfL to 0xdebedd3eL),
        "Episode3" to (0xe468fbf9L to 0x343498b3L),
        "Episode4" to (0x58a52bf2L to 0x5d240c70L),
        "Episode5" to (0x2f2025a7L to 0x4261266aL),
        "Episode6" to (0xaed468e2L to 0x70c9c086L),
        "Episode7" to (0xeecefdb0L to 0x70c9c086L),
        "Episode8" to (0x8256015bL to 0x729feb88L),
    )

    @Test
    fun `os vídeos do jogo saem iguais à referência`() {
        assumeTrue(game != null)
        val found = Movie.all(game!!).parallelStream().map { m ->
            BinkFile(m.file).use { f ->
                val image = BinkImage(f.width, f.height)
                val sound = BinkSound(f.soundRate, f.channels)
                val seen = CRC32()
                val heard = CRC32()
                for (i in 0 until f.frames) {
                    image.decode(f.image(i))
                    for (p in 0..2) seen.update(image.plane(p))
                    // Os dois bits de baixo ficam de fora: dependem do arredondamento.
                    sound.decode(f.sound(i)).forEach { heard.update((it + 2) shr 6 and 255) }
                }
                m.name to (seen.value to heard.value)
            }
        }.toList().toMap()
        assertEquals(Movie.NAMES, found.keys.toList())
        assertEquals(known, found)
    }

    @Test
    fun `cada episódio tem falas e narração`() {
        assumeTrue(game != null)
        for (m in Movie.all(game!!).drop(1)) {
            val scene = m.scene!!
            assertTrue(scene.voice!!.isFile, m.name)
            val told = scene.delay + scene.lines.sumOf { it.second }
            val length = BinkFile(m.file).use { it.seconds * 1000 }
            assertTrue(abs(told - length) < 6000, "${m.name}: falas $told ms, vídeo $length ms")
        }
        assertNull(Movie.of(game, "Logo")!!.scene)
    }

    /** Uma saída que "toca" vinte vezes mais rápido e guarda o que recebeu. */
    private class Tape(private val rate: Int, private val channels: Int) : SoundOut {
        val data = ArrayList<Short>()
        var closed = false
        override var played = 0L
        override fun write(data: ShortArray, from: Int, count: Int) {
            for (i in 0 until count) this.data += data[from + i]
            Thread.sleep(count / channels * 50L / rate)
            played += count / channels
        }
        override fun pause() = Unit
        override fun resume() = Unit
        override fun close() { closed = true }
    }

    @Test
    fun `a narração entra no som depois do silêncio, e o vídeo segue o relógio do som`() {
        assumeTrue(game != null)
        val movie = Movie.of(game!!, "Episode1")!!
        val dir = File.createTempFile("voz", "").apply { delete(); mkdirs() }
        try {
            // Um apito de meio segundo, na metade da taxa do vídeo.
            val beep = ByteArray(22050) { i -> val v = (sin(2 * PI * 441 * (i / 2) / 22050) * 20000).toInt(); (if (i and 1 == 0) v else v shr 8).toByte() }
            val wav = File(dir, "voz.wav").apply { writeBytes(header(beep.size) + beep) }
            var tape: Tape? = null
            val player = MoviePlayer(Movie("Episode1", movie.file, Episode(wav, 200, listOf("um" to 1000, "dois" to 2000))), 0f, 1f) { rate, channels -> Tape(rate, channels).also { tape = it } }
            val shown = ArrayList<Pair<Double, String?>>()
            runBlocking { withTimeout(30000) { player.play { pixels, w, h -> assertEquals(w * h, pixels.size); shown += player.position to player.caption() } } }
            val d = tape!!.data
            assertTrue(tape.closed)
            assertTrue(d.take(8820).all { it.toInt() == 0 }, "200 ms de silêncio")
            assertTrue(d.subList(8820, 8820 + 22000).any { it > 19000 })
            assertTrue(d.drop(8820 + 22100).all { it.toInt() == 0 }, "a voz acaba")
            assertTrue(shown.size > 40, "${shown.size} quadros")
            assertTrue(shown.zipWithNext().all { (a, b) -> b.first >= a.first - 0.05 })
            assertEquals(listOf(null, "um", "dois", null), shown.map { it.second }.fold(ArrayList<String?>()) { l, c -> if (l.isEmpty() || l.last() != c) l += c; l })
        } finally {
            dir.deleteRecursively()
        }
    }

    private fun header(size: Int): ByteArray {
        fun le(v: Int, n: Int) = ByteArray(n) { (v shr 8 * it).toByte() }
        return "RIFF".toByteArray() + le(36 + size, 4) + "WAVEfmt ".toByteArray() + le(16, 4) + le(1, 2) + le(1, 2) + le(22050, 4) + le(44100, 4) + le(2, 2) + le(16, 2) + "data".toByteArray() + le(size, 4)
    }

    @Test
    fun `arquivo estragado não derruba o programa`() {
        val f = File.createTempFile("ruim", ".bik")
        try {
            f.writeBytes(ByteArray(10))
            assertFailsWith<IOException> { BinkFile(f) }
            f.writeBytes("BIKi".toByteArray() + ByteArray(200) { 0x7f })
            assertFailsWith<IOException> { BinkFile(f) }
            // Ruído no lugar da imagem: ou decodifica qualquer coisa, ou avisa.
            val noise = java.util.Random(7)
            repeat(200) {
                val d = ByteArray(4000).also(noise::nextBytes)
                try { BinkImage(64, 48).decode(d) } catch (_: IOException) { }
                BinkSound(44100, 2).decode(d.copyOf(1000))
            }
        } finally {
            f.delete()
        }
    }
}
