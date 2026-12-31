package io.github.ald3b4r4n.etheria.core.net

import java.io.Closeable
import java.net.InetAddress
import java.net.ServerSocket
import java.security.MessageDigest
import java.security.SecureRandom
import kotlin.concurrent.thread

/**
 * Onde o motor deste aparelho encontra a sala. Só ouve o próprio aparelho, numa porta qualquer, e só aceita quem
 * traz a senha desta partida, que o motor lê no match.ini.
 */
internal class EngineDoor(private val onOpen: () -> Unit, private val onFrame: (Int, ByteArray) -> Unit, private val onGone: () -> Unit) : Closeable {
    val token: String = hex(ByteArray(16).also { SecureRandom().nextBytes(it) })
    private val server = ServerSocket(0, 4, InetAddress.getByAddress(byteArrayOf(127, 0, 0, 1)))
    val port: Int = server.localPort

    @Volatile private var engine: Pipe? = null
    val open: Boolean get() = engine?.open == true

    init {
        thread(name = "motor-porta", isDaemon = true) {
            runCatching { while (true) greet(server.accept()) }
        }
    }

    private fun greet(socket: java.net.Socket) {
        socket.soTimeout = 10_000
        val pipe = Pipe(socket, "motor", packs = false)
        pipe.start({ type, body ->
            if (engine === pipe) onFrame(type, body)
            else if (type == Up.HELLO && MessageDigest.isEqual(body, token.toByteArray())) {
                socket.soTimeout = 0
                pipe.limit = Pipe.LARGE
                val old = engine
                engine = pipe
                old?.close()
                onOpen()
            } else pipe.close()
        }) {
            if (engine === pipe) {
                engine = null
                onGone()
            }
        }
    }

    fun send(type: Int, body: ByteArray) {
        engine?.send(type, body)
    }

    override fun close() {
        runCatching { server.close() }
        engine?.finish()
    }
}
