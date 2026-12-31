package io.github.ald3b4r4n.etheria.core.net

import java.io.BufferedOutputStream
import java.io.ByteArrayOutputStream
import java.io.Closeable
import java.io.DataInputStream
import java.io.IOException
import java.net.Socket
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.LinkedBlockingQueue
import java.util.zip.Deflater
import java.util.zip.Inflater
import kotlin.concurrent.thread

/** Os recados entre o motor e a sala: os mesmos números de engine/src/net/online.cpp. */
internal object Up {
    const val HELLO = 1
    const val READY = 2
    const val ORDER = 3
    const val DONE = 4
    const val STATE = 5
    const val CHAT = 6
    const val BYE = 7
}

internal object Down {
    const val GO = 1
    const val TURN = 2
    const val ASK = 3
    const val LOAD = 4
    const val CHAT = 5
    const val SEATS = 6
    const val ALONE = 7
}

/** Na lista de um turno: não é ordem de um lado, é decisão da sala. */
internal const val ROOM = 0x80

internal fun ByteArray.word(at: Int = 0): Int = ByteBuffer.wrap(this).order(ByteOrder.LITTLE_ENDIAN).getInt(at)

internal fun words(vararg v: Int): ByteArray = ByteBuffer.allocate(v.size * 4).order(ByteOrder.LITTLE_ENDIAN).apply { v.forEach(::putInt) }.array()

/**
 * Uma ligação que leva recados inteiros: tamanho (4 bytes), tipo (1) e conteúdo. Quem escreve não espera;
 * quem chega é entregue numa linha de execução própria. [packs]: os recados grandes viajam comprimidos.
 */
internal class Pipe(private val socket: Socket, private val name: String, private val packs: Boolean) : Closeable {
    /** Até quanto se aceita de quem ainda não se apresentou, e depois. */
    @Volatile var limit = SMALL
    private val queue = LinkedBlockingQueue<ByteArray>()

    @Volatile private var closed = false
    val open: Boolean get() = !closed

    fun start(onFrame: (Int, ByteArray) -> Unit, onClose: () -> Unit) {
        socket.tcpNoDelay = true
        thread(name = "$name-out", isDaemon = true) {
            runCatching {
                val out = BufferedOutputStream(socket.getOutputStream(), 1 shl 16)
                while (true) {
                    val f = queue.take()
                    if (f.isEmpty()) break
                    out.write(f)
                    if (queue.isEmpty()) out.flush()
                }
                out.flush()
            }
            close()
        }
        thread(name = "$name-in", isDaemon = true) {
            runCatching {
                val input = DataInputStream(socket.getInputStream().buffered(1 shl 16))
                while (true) {
                    val size = Integer.reverseBytes(input.readInt())
                    if (size < 1 || size > limit) throw IOException("recado de $size bytes")
                    val type = input.readUnsignedByte()
                    val body = ByteArray(size - 1).also(input::readFully)
                    if (packs && type and PACKED != 0) onFrame(type and PACKED.inv(), inflate(body, limit)) else onFrame(type, body)
                }
            }
            close()
            onClose()
        }
    }

    fun send(type: Int, body: ByteArray = NONE) {
        if (closed) return
        val small = if (packs && body.size > WORTH) deflate(body).takeIf { it.size < body.size } else null
        val data = small ?: body
        val f = ByteBuffer.allocate(5 + data.size).order(ByteOrder.LITTLE_ENDIAN)
        f.putInt(data.size + 1).put((if (small != null) type or PACKED else type).toByte()).put(data)
        queue.put(f.array())
    }

    /** Manda o que falta e então desliga. */
    fun finish() {
        queue.put(NONE)
    }

    override fun close() {
        if (closed) return
        closed = true
        queue.put(NONE)
        runCatching { socket.close() }
    }

    companion object {
        const val SMALL = 1 shl 16
        const val LARGE = 16 shl 20
        private const val PACKED = 0x80
        private const val WORTH = 2048
        private val NONE = ByteArray(0)

        private fun deflate(b: ByteArray): ByteArray {
            val d = Deflater(Deflater.BEST_SPEED)
            try {
                d.setInput(b)
                d.finish()
                val out = ByteArrayOutputStream(b.size / 4)
                val part = ByteArray(1 shl 15)
                while (!d.finished()) out.write(part, 0, d.deflate(part))
                return out.toByteArray()
            } finally {
                d.end()
            }
        }

        private fun inflate(b: ByteArray, most: Int): ByteArray {
            val i = Inflater()
            try {
                i.setInput(b)
                val out = ByteArrayOutputStream(b.size * 3)
                val part = ByteArray(1 shl 15)
                while (!i.finished()) {
                    val n = i.inflate(part)
                    if (n == 0 && (i.needsInput() || i.needsDictionary())) throw IOException("recado comprimido cortado")
                    if (out.size() + n > most) throw IOException("recado comprimido grande demais")
                    out.write(part, 0, n)
                }
                return out.toByteArray()
            } finally {
                i.end()
            }
        }
    }
}
