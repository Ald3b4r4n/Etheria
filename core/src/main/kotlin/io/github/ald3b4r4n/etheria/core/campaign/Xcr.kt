package io.github.ald3b4r4n.etheria.core.campaign

import java.io.File
import java.io.IOException
import java.io.RandomAccessFile
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.charset.Charset

/** Os textos do jogo são Windows-1252. */
internal val GAME_TEXT: Charset = Charset.forName("windows-1252")

/** Contêiner "xcr File 1.00" (docs/FORMATOS.md). Só leitura, sempre da cópia do jogador. */
class Xcr(private val file: File) {
    private class Entry(val offset: Long, val size: Int, val coded: Boolean)

    private val entries = LinkedHashMap<String, Entry>()

    /** Os nomes como estão no arquivo. */
    val names = ArrayList<String>()

    init {
        RandomAccessFile(file, "r").use { f ->
            val head = ByteArray(HEADER)
            f.readFully(head)
            if (!String(head, 0, 9, Charsets.ISO_8859_1).startsWith("xcr File ")) throw IOException("${file.name}: não é um XCR")
            val count = ByteBuffer.wrap(head).order(ByteOrder.LITTLE_ENDIAN).getInt(20)
            if (count < 0 || HEADER + count.toLong() * RECORD > f.length()) throw IOException("${file.name}: tabela inválida")
            val table = ByteArray(count * RECORD)
            f.readFully(table)
            val b = ByteBuffer.wrap(table).order(ByteOrder.LITTLE_ENDIAN)
            for (i in 0 until count) {
                val at = i * RECORD
                var end = at
                while (end < at + 256 && table[end] != 0.toByte()) end++
                val name = String(table, at, end - at, GAME_TEXT)
                val offset = b.getInt(at + 512).toLong()
                val size = b.getInt(at + 516)
                if (offset < 0 || size < 0 || offset + size > f.length()) continue
                names += name
                entries[name.lowercase()] = Entry(offset, size, b.getInt(at + 528) and 1 != 0)
            }
        }
    }

    fun has(name: String) = name.lowercase() in entries

    fun read(name: String): ByteArray? {
        val e = entries[name.lowercase()] ?: return null
        val data = ByteArray(e.size)
        RandomAccessFile(file, "r").use { f ->
            f.seek(e.offset)
            f.readFully(data)
        }
        if (e.coded) for (i in data.indices) data[i] = PLAIN[data[i].toInt() and 255]
        return data
    }

    fun text(name: String): String? = read(name)?.toString(GAME_TEXT)

    companion object {
        private const val HEADER = 28
        private const val RECORD = 532

        /** Para cada byte cifrado, o byte em claro: a tabela sai de um gerador congruencial. */
        private val PLAIN = ByteArray(256).also { plain ->
            val seen = BooleanArray(256)
            var state = 0x2D8
            var next = 0
            while (next < 256) {
                state = (state * 0x6255 + 0x3619) and 0xFFFF
                val coded = minOf(255, (state shl 8) / 65535)
                if (seen[coded]) continue
                seen[coded] = true
                plain[coded] = next++.toByte()
            }
        }
    }
}
