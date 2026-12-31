package io.github.ald3b4r4n.etheria.core

import java.io.File
import java.io.IOException
import java.io.InputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.security.MessageDigest
import java.text.Normalizer
import java.util.concurrent.ConcurrentHashMap

/**
 * O que o aplicativo lê de um mapa (.SCN) sem abrir o motor: o nome, o tamanho, os lados e o minimapa (docs/FORMATOS.md).
 * [fixed]: cada lado tem o seu lugar no mapa, porque há acontecimentos, construções ou tropas dele. [story]: algum acontecimento dá a vitória ou a derrota.
 */
class MapFile private constructor(private val data: ByteArray, private val head: Int, private val mini: Int, val seats: List<MapSeat>, val fixed: Boolean, val story: Boolean) {
    private fun int(at: Int) = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN).getInt(at)

    val name: String get() = String(data, head + NAME_AT, NAME_SIZE, Charsets.ISO_8859_1).substringBefore('\u0000').trim()
    val width get() = int(head + 0x44)
    val height get() = int(head + 0x48)

    /** O minimapa, 0xAARRGGBB, [MINI] por [MINI]; nulo se o arquivo não tem. */
    fun picture(): IntArray? = if (mini < 0) null else IntArray(MINI * MINI) { i ->
        val p = mini + i * 3
        0xFF shl 24 or (data[p + 2].toInt() and 255 shl 16) or (data[p + 1].toInt() and 255 shl 8) or (data[p].toInt() and 255)
    }

    /** O mesmo mapa com outro nome. */
    fun renamed(title: String): ByteArray = data.copyOf().also { d ->
        d.fill(0, head + NAME_AT, head + NAME_AT + NAME_SIZE)
        titled(title).toByteArray(Charsets.ISO_8859_1).copyInto(d, head + NAME_AT)
    }

    companion object {
        const val MINI = 128

        /** Um mapa de 256 por 256 cheio de enfeites e acontecimentos não chega à metade disso. */
        const val MOST = 4 shl 20
        const val TITLE = 31
        private const val NAME_AT = 0x20
        private const val NAME_SIZE = 32
        private const val SEAT = 44

        /** O que cabe no nome de um mapa: letras latinas, numa linha só. */
        fun titled(s: String) = s.filter { it.code in 32..126 || it.code in 160..255 }.trim().take(TITLE).trim()

        /** Nulo se não é um mapa que o motor abra. */
        fun read(data: ByteArray): MapFile? {
            if (data.size > MOST) return null
            val b = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN)
            var at = 0
            var head = -1
            var mini = -1
            var tiles = 0
            var events = 0
            var story = false
            var seats = emptyList<MapSeat>()
            val owners = ArrayList<Int>()
            while (at + 8 <= data.size) {
                val size = b.getInt(at + 4)
                if (size < 8 || size > data.size - at) return null
                val body = at + 8
                val n = size - 8
                when (String(data, at, 4, Charsets.ISO_8859_1)) {
                    "SCNH" -> if (n >= 0x4C) head = body
                    "SIDH" -> seats = (0 until minOf(6, n / SEAT)).filter { i -> b.getShort(body + i * SEAT) != 0.toShort() && b.getInt(body + i * SEAT + 0x14) >= 0 && b.getInt(body + i * SEAT + 0x18) >= 0 }
                        .mapIndexed { k, i ->
                            fun field(o: Int) = b.getShort(body + i * SEAT + o).toInt()
                            MapSeat(k, field(2), field(8), field(12), field(16), field(10) != 0, field(18) != 0)
                        }
                    "SM24" -> if (n >= MINI * MINI * 3) mini = body
                    "MAPH" -> tiles = n / 16
                    "BLDH" -> if (n >= 102) owners += b.getShort(body + 100).toInt()
                    "ARMH" -> if (n >= 150) owners += b.getShort(body + 148).toInt()
                    "EVSH" -> {
                        // Só valem os primeiros, tantos quantos estão marcados como em uso; o primeiro repete os termos de vitória.
                        val used = (0 until n / TRIGGER).count { data[body + it * TRIGGER + 1193].toInt() == 1 }
                        val on = (1 until used).map { body + it * TRIGGER }.filter { b.getInt(it + 1152) != 0 }
                        events += on.size
                        story = story || on.any { t -> (0 until 4).any { k -> (t + 16 + k * EFFECT).let { e -> b.getShort(e) != 0.toShort() && b.getShort(e + 6).toInt() in WIN..LOSE } } }
                    }
                }
                at += size
            }
            if (at != data.size || head < 0 || tiles < 1 || seats.isEmpty()) return null
            return MapFile(data, head, mini, seats, events > 0 || owners.any { it in 0..5 }, story).takeIf { it.width in 1..512 && it.height in 1..512 }
        }

        private const val TRIGGER = 1196
        private const val EFFECT = 284
        private const val WIN = 3
        private const val LOSE = 4
    }
}

/**
 * Os mapas feitos ou trazidos pelo jogador. Para o motor, `maps/PRAIA.SCN` é "@PRAIA.SCN", e o que ainda não foi gravado no
 * editor fica ao lado, em `.draft`. Em `net/` ficam os das partidas em rede, com a marca do arquivo no lugar do nome: "@NET-<marca>.SCN".
 */
class MapShelf(val dir: File) {
    private val net = File(dir, "net")

    /** O que já foi lido; o tamanho e a data dizem se o arquivo mudou. */
    private val known = ConcurrentHashMap<String, Pair<Long, GameMap?>>()

    /** Os que dá para jogar, em ordem de nome, e depois deles os que só têm rascunho. */
    fun list(): List<GameMap> {
        val files = dir.listFiles().orEmpty().filter { it.isFile }
        val whole = files.filter { FILE.matches(it.name) && !reserved(it.name) }.mapNotNull { read(it, "@${it.name}") }
        val drafts = files.filter { it.name.endsWith(DRAFT) }.associateBy { it.name.removeSuffix(DRAFT) }
        val fresh = drafts.filterKeys { n -> FILE.matches(n) && !reserved(n) && whole.none { it.file.equals("@$n", true) } }.mapNotNull { (n, f) -> read(f, "@$n") }
        return whole.map { it.copy(draft = it.file.drop(1) in drafts) }.sortedBy { it.name.lowercase() } + fresh.map { it.copy(draft = true, own = null) }.sortedBy { it.name.lowercase() }
    }

    /** O mapa que o motor chama de [file]; nulo se não existe ou nunca foi gravado. */
    fun map(file: String): GameMap? {
        if (!file.startsWith("@")) return null
        if (file.startsWith(NET, true)) return arrived(file.drop(NET.length).substringBeforeLast('.').lowercase())
        val name = file.drop(1)
        return dir.listFiles().orEmpty().firstOrNull { it.isFile && it.name.equals(name, true) && FILE.matches(it.name) }?.let { read(it, "@${it.name}") }
    }

    private fun read(f: File, file: String): GameMap? {
        val stamp = f.lastModified() * 31 + f.length()
        known[f.path]?.let { (at, map) -> if (at == stamp) return map }
        val map = runCatching {
            if (f.length() > MapFile.MOST) return@runCatching null
            val data = f.readBytes()
            MapFile.read(data)?.let { m -> GameMap(file, m.name.ifEmpty { f.name.substringBefore('.') }, m.seats.size, m.width, m.height, m.seats, markOf(data), f, m.fixed, m.story) }
        }.getOrNull()
        known[f.path] = stamp to map
        return map
    }

    // ---- criar e arrumar

    /** Um nome de arquivo livre para um mapa que se chama [title]; o motor só o conhece assim, e o título fica dentro dele. */
    fun name(title: String): String {
        val plain = Normalizer.normalize(title, Normalizer.Form.NFD).replace(Regex("[^A-Za-z0-9 _-]"), "").replace(Regex("\\s+"), " ").trim().take(40).trim()
        val base = if (plain.isEmpty() || reserved("$plain.SCN") || DEVICES.matches(plain)) "Mapa $plain".trim() else plain
        val used = dir.list().orEmpty().map { it.lowercase().removeSuffix(DRAFT) }.toSet()
        return (sequenceOf(base) + generateSequence(2) { it + 1 }.map { "$base $it" }).first { "$it.scn".lowercase() !in used } + ".SCN"
    }

    /** Guarda um mapa trazido de fora. O que já está aqui não ganha cópia. */
    fun import(file: String, input: InputStream): GameMap {
        val data = input.readLimited(MapFile.MOST) ?: throw IOException(notAMap())
        val map = MapFile.read(data) ?: throw IOException(notAMap())
        val mark = markOf(data)
        list().firstOrNull { it.mark == mark && it.own != null }?.let { return it }
        return add(map.name.ifEmpty { file.substringAfterLast('/').substringBeforeLast('.') }, data)
    }

    private fun add(title: String, data: ByteArray): GameMap {
        val f = File(dir, name(title))
        write(f, data)
        return read(f, "@${f.name}") ?: throw IOException(f.name)
    }

    /** Troca o título; o nome do arquivo, que as partidas conhecem, fica. */
    fun rename(m: GameMap, title: String) = files(m).forEach { f -> MapFile.read(f.readBytes())?.let { write(f, it.renamed(title)) } }

    fun duplicate(m: GameMap, title: String): GameMap {
        val data = (m.own ?: files(m).first()).readBytes()
        return add(title, MapFile.read(data)?.renamed(title) ?: throw IOException(notAMap()))
    }

    fun delete(m: GameMap) = files(m).forEach { it.delete() }

    /** Esquece o que não foi gravado no editor. */
    fun dropDraft(m: GameMap) {
        File(dir, m.file.drop(1) + DRAFT).delete()
    }

    private fun files(m: GameMap) = listOf("", DRAFT).map { File(dir, m.file.drop(1) + it) }.filter { it.isFile }

    // ---- em rede

    /** O mapa que chegou de uma sala, ou foi mostrado nela, pela marca do arquivo. */
    fun arrived(mark: String): GameMap? = if (MARK.matches(mark)) File(net, "$mark.SCN").takeIf { it.isFile }?.let { read(it, "$NET$mark.SCN") } else null

    /** Deixa um mapa do jogador pronto para uma partida em rede, onde todos usam o mesmo arquivo. A sala fica com este, mesmo que o original mude. */
    fun share(m: GameMap): GameMap {
        arrived(m.mark)?.let { return it.also { use(it) } }
        return take(m.mark, (m.own ?: throw IOException(m.file)).readBytes()) ?: throw IOException(m.file)
    }

    /** O mapa com a marca [mark], pronto para uma partida em rede: o que já chegou, ou um do jogador que é o mesmo. */
    fun find(mark: String): GameMap? = arrived(mark) ?: list().firstOrNull { it.own != null && it.mark == mark }?.let { runCatching { share(it) }.getOrNull() }

    /** Guarda o que veio da rede com a marca [mark]; nulo se não é um mapa, ou não é esse. */
    fun take(mark: String, data: ByteArray): GameMap? {
        if (!MARK.matches(mark) || data.size > MapFile.MOST || markOf(data) != mark || MapFile.read(data) == null) return null
        write(File(net, "$mark.SCN"), data)
        net.listFiles().orEmpty().filter { it.isFile }.sortedByDescending { it.lastModified() }.drop(KEPT).forEach { it.delete() }
        return arrived(mark)
    }

    private fun use(m: GameMap) {
        m.own?.setLastModified(System.currentTimeMillis())
    }

    private fun write(f: File, data: ByteArray) {
        f.parentFile?.mkdirs()
        val temp = File(f.path + ".tmp")
        temp.writeBytes(data)
        if (!temp.renameTo(f)) {
            f.delete()
            if (!temp.renameTo(f)) throw IOException(f.name)
        }
    }

    companion object {
        const val NET = "@NET-"
        const val DRAFT = ".draft"

        /** Quantos mapas da rede ficam guardados: os usados por último. */
        private const val KEPT = 24
        private val MARK = Regex("[0-9a-f]{32}")
        private val FILE = Regex("[A-Za-z0-9 _-]{1,60}\\.[Ss][Cc][Nn]")

        /** Nomes que o Windows guarda para ele. */
        private val DEVICES = Regex("(con|prn|aux|nul|com\\d|lpt\\d)", RegexOption.IGNORE_CASE)

        private fun reserved(file: String) = "@$file".startsWith(NET, true)

        fun markOf(data: ByteArray): String = MessageDigest.getInstance("SHA-256").digest(data).take(16).joinToString("") { "%02x".format(it) }

        fun notAMap() = tr("Este arquivo não é um mapa do Battlecry III (.scn).", "Este archivo no es un mapa de Battlecry III (.scn).", "This file is not a Battlecry III map (.scn).")

        /** Tudo o que há em [this], ou nulo se passar de [most]. */
        private fun InputStream.readLimited(most: Int): ByteArray? {
            val out = java.io.ByteArrayOutputStream()
            val part = ByteArray(1 shl 16)
            while (true) {
                val n = read(part)
                if (n < 0) return out.toByteArray()
                if (out.size() + n > most) return null
                out.write(part, 0, n)
            }
        }
    }
}
