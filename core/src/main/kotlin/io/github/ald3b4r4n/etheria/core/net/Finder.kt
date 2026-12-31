package io.github.ald3b4r4n.etheria.core.net

import java.io.Closeable
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.Inet4Address
import java.net.InetAddress
import java.net.InetSocketAddress
import java.net.NetworkInterface
import kotlin.concurrent.thread

/** Uma sala que respondeu à busca na rede local. [id] a reconhece quando ela responde por mais de um endereço. */
data class Found(val id: Int, val address: String, val port: Int, val title: String, val map: String, val people: Int, val capacity: Int, val version: String, val locked: Boolean, val playing: Boolean)

/** A resposta do anfitrião a quem procura salas. Só responde a endereços de rede local, e nunca com mais do que recebeu. */
internal class Beacon(private val tell: () -> Found) : Closeable {
    private val socket = runCatching {
        DatagramSocket(null).apply {
            reuseAddress = true
            bind(InetSocketAddress(Lobby.SEEK))
        }
    }.getOrNull() // outro programa usa a porta: ainda se entra pelo endereço

    init {
        socket?.let { s ->
            thread(name = "sala-farol", isDaemon = true) {
                runCatching {
                    val p = DatagramPacket(ByteArray(1024), 1024)
                    while (true) {
                        p.length = 1024
                        s.receive(p)
                        if (p.length != QUERY.size || !isNear(p.address) || !p.data.copyOf(p.length).contentEquals(QUERY)) continue
                        val f = tell()
                        val b = frame {
                            writeUTF(MAGIC)
                            writeInt(f.id)
                            writeShort(f.port)
                            writeUTF(f.title)
                            writeUTF(f.map)
                            writeByte(f.people)
                            writeByte(f.capacity)
                            writeUTF(f.version)
                            writeBoolean(f.locked)
                            writeBoolean(f.playing)
                        }
                        if (b.size <= QUERY.size) runCatching { s.send(DatagramPacket(b, b.size, p.socketAddress)) }
                    }
                }
            }
        }
    }

    override fun close() {
        socket?.close()
    }

    companion object {
        internal val QUERY = "$MAGIC?".toByteArray().copyOf(400)
        internal fun isNear(a: InetAddress) = a.isSiteLocalAddress || a.isLoopbackAddress || a.isLinkLocalAddress
    }
}

/** Procura salas na rede local enquanto estiver aberto; [onFound] traz a lista das que responderam há pouco. */
class Finder(private val onFound: (List<Found>) -> Unit) : Closeable {
    private val socket = DatagramSocket().apply { broadcast = true; soTimeout = 1200 }
    @Volatile private var closed = false

    init {
        thread(name = "sala-busca", isDaemon = true) {
            val seen = LinkedHashMap<Int, Pair<Found, Long>>()
            var asked = 0L
            var told: List<Found>? = null
            val p = DatagramPacket(ByteArray(1024), 1024)
            while (!closed) {
                val now = System.nanoTime() / 1_000_000
                if (asked == 0L || now - asked >= 1200) {
                    asked = now
                    for (to in targets()) runCatching { socket.send(DatagramPacket(Beacon.QUERY, Beacon.QUERY.size, to, Lobby.SEEK)) }
                    seen.values.removeAll { now - it.second > 5000 }
                    val all = seen.values.map { it.first }
                    if (all != told) onFound(all.also { told = it })
                }
                p.length = 1024
                val f = runCatching {
                    socket.receive(p)
                    p.data.copyOf(p.length).open().run {
                        require(readUTF() == MAGIC)
                        Found(readInt(), p.address.hostAddress.orEmpty(), readUnsignedShort(), clean(readUTF(), 60), clean(readUTF(), 80), readUnsignedByte(), readUnsignedByte(), clean(readUTF(), 20), readBoolean(), readBoolean())
                    }
                }.getOrNull() ?: continue
                if (seen.size < 100 || f.id in seen) seen[f.id] = f.copy(address = seen[f.id]?.first?.address ?: f.address) to now
            }
        }
    }

    private fun targets(): List<InetAddress> {
        val nets = runCatching { NetworkInterface.getNetworkInterfaces().toList() }.getOrDefault(emptyList())
        val near = nets.filter { runCatching { it.isUp }.getOrDefault(false) }.flatMap { it.interfaceAddresses }.mapNotNull { it.broadcast }
        return (near + InetAddress.getByAddress(byteArrayOf(-1, -1, -1, -1))).distinct()
    }

    override fun close() {
        closed = true
        socket.close()
    }

    companion object {
        /** Os endereços deste aparelho nas redes a que está ligado, para passar a quem vai entrar. */
        fun addresses(): List<String> = runCatching {
            NetworkInterface.getNetworkInterfaces().toList().filter { it.isUp && !it.isLoopback }.flatMap { n -> n.inetAddresses.toList().filterIsInstance<Inet4Address>().filter { !it.isLinkLocalAddress } }
                .sortedByDescending { it.isSiteLocalAddress }.mapNotNull { it.hostAddress }.distinct()
        }.getOrDefault(emptyList())
    }
}
