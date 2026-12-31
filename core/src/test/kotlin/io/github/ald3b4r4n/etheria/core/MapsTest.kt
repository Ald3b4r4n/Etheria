package io.github.ald3b4r4n.etheria.core

import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.io.path.createTempDirectory
import kotlin.random.Random
import kotlin.test.assertEquals
import kotlin.test.assertFailsWith
import kotlin.test.assertFalse
import kotlin.test.assertNotNull
import kotlin.test.assertNull
import kotlin.test.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test

/** Um mapa de mentira com o que o aplicativo lê: raça, time, recursos e ia de cada lado, e a quem pertence a construção que há nele. */
internal fun fakeMap(name: String, sides: List<List<Int>> = listOf(listOf(0, 0, 2, 2), listOf(1, 1, 2, 3)), owner: Int = 6, ending: Boolean = false): ByteArray {
    val out = ByteArrayOutputStream()
    fun part(tag: String, size: Int, fill: ByteBuffer.() -> Unit = {}) {
        val b = ByteBuffer.allocate(size + 8).order(ByteOrder.LITTLE_ENDIAN)
        b.put(tag.toByteArray()).putInt(size + 8)
        b.slice().order(ByteOrder.LITTLE_ENDIAN).fill()
        out.write(b.array())
    }
    part("SCNH", 344) {
        name.toByteArray(Charsets.ISO_8859_1).forEachIndexed { i, c -> put(0x20 + i, c) }
        putInt(0x40, sides.size).putInt(0x44, 64).putInt(0x48, 64)
    }
    part("SIDH", 7 * 44) {
        for (i in 0 until 7) {
            val s = sides.getOrNull(i)
            if (s != null) putShort(i * 44, 1).putShort(i * 44 + 2, s[0].toShort()).putShort(i * 44 + 8, s[1].toShort()).putShort(i * 44 + 12, s[2].toShort()).putShort(i * 44 + 16, s[3].toShort())
            putInt(i * 44 + 0x14, if (s != null) 10 + i else -1).putInt(i * 44 + 0x18, if (s != null) 20 else -1)
        }
    }
    part("SM24", 128 * 128 * 3) { put(0, 1).put(1, 2).put(2, 3) }
    part("MAPH", 49 * 16)
    part("BLDH", 152) { putShort(100, owner.toShort()) }
    if (ending) part("EVSH", 128 * 1196) {
        for (i in 0 until 2) put(i * 1196 + 1193, 1).putInt(i * 1196 + 1152, 1)
        putShort(1196 + 16, 1).putShort(1196 + 16 + 6, 3)
    }
    part("ENDX", 0)
    return out.toByteArray()
}

class MapsTest {
    private fun shelf(block: (MapShelf) -> Unit) {
        val dir = createTempDirectory("mapas").toFile()
        try {
            block(MapShelf(File(dir, "maps")))
        } finally {
            dir.deleteRecursively()
        }
    }

    @Test
    fun mapsAreRead() {
        val m = assertNotNull(MapFile.read(fakeMap("São João", listOf(listOf(5, 0, 4, 0), listOf(13, 1, 1, 7), listOf(2, 1, 0, 6)))))
        assertEquals("São João", m.name)
        assertEquals(listOf(64, 64), listOf(m.width, m.height))
        assertEquals(listOf(MapSeat(0, 5, 0, 4, 0), MapSeat(1, 13, 1, 1, 7), MapSeat(2, 2, 1, 0, 6)), m.seats)
        assertEquals(0xFF030201.toInt(), m.picture()!![0])
        assertEquals(listOf(false, false), listOf(m.fixed, m.story))
        assertTrue(MapFile.read(fakeMap("X", owner = 1))!!.fixed)
        MapFile.read(fakeMap("X", ending = true))!!.let { assertTrue(it.fixed && it.story) }
        val again = MapFile.read(m.renamed("  Praia\n das ★ Gaivotas e de mais um tanto de coisa"))!!
        assertEquals("Praia das  Gaivotas e de mais u", again.name)
        assertEquals(m.seats, again.seats)
    }

    @Test
    fun brokenFilesAreNotMaps() {
        val good = fakeMap("X", ending = true)
        val dice = Random(7)
        assertNull(MapFile.read(ByteArray(0)))
        assertNull(MapFile.read("GIF89a".toByteArray()))
        assertNull(MapFile.read(good.copyOf(good.size - 3)))
        assertNull(MapFile.read(ByteArray(MapFile.MOST + 1)))
        assertNull(MapFile.read(fakeMap("X", emptyList())))
        // Nenhum arquivo estragado derruba o aplicativo.
        repeat(3000) {
            val d = good.copyOf(if (dice.nextInt(4) == 0) dice.nextInt(good.size) else good.size)
            repeat(dice.nextInt(1, 40)) { if (d.isNotEmpty()) d[if (dice.nextBoolean()) dice.nextInt(d.size) else dice.nextInt(minOf(d.size, 800))] = dice.nextInt().toByte() }
            MapFile.read(d)?.apply { name.length + (picture()?.size ?: 0) + renamed("a").size }
        }
    }

    @Test
    fun shelfKeepsMaps() = shelf { s ->
        assertEquals(emptyList(), s.list())
        val data = fakeMap("Ilha do Pão")
        val a = s.import("qualquer.scn", data.inputStream())
        assertEquals(listOf("@Ilha do Pao.SCN", "Ilha do Pão", "2"), listOf(a.file, a.name, "${a.players}"))
        assertEquals(a, s.import("outro.scn", data.inputStream())) // o mesmo mapa não entra duas vezes
        assertFailsWith<IOException> { s.import("x.scn", "nada".byteInputStream()) }
        val b = s.duplicate(a, "Ilha do Pão")
        assertEquals("@Ilha do Pao 2.SCN", b.file)
        assertEquals(b, s.map("@ILHA DO PAO 2.scn"))
        s.rename(b, "Água Funda")
        assertEquals(listOf("Ilha do Pão", "Água Funda"), s.list().map { it.name })
        assertEquals("Água Funda", s.map(b.file)!!.name)

        // O que só tem rascunho aparece, mas não dá para jogar; o rascunho de um gravado é só um aviso.
        File(s.dir, "Nova.SCN.draft").writeBytes(fakeMap("Nova"))
        File(s.dir, "Ilha do Pao.SCN.draft").writeBytes(fakeMap("Ilha maior"))
        assertEquals(listOf(Triple("Ilha do Pão", true, true), Triple("Água Funda", false, true), Triple("Nova", true, false)), s.list().map { Triple(it.name, it.draft, it.own != null) })
        assertNull(s.map("@Nova.SCN"))
        assertEquals("Nova 2.SCN", s.name("Nova"))
        s.dropDraft(s.list()[0])
        assertFalse(s.list()[0].draft)
        s.list().forEach(s::delete)
        assertEquals(emptyList(), s.list())
        assertEquals(emptyList(), s.dir.listFiles().orEmpty().filter { it.isFile })
    }

    @Test
    fun namesFitTheSystem() = shelf { s ->
        assertEquals(listOf("Mapa.SCN", "Mapa con.SCN", "Mapa NET-1.SCN", "etcpasswd.SCN"), listOf("★", "con", "NET-1", "../../etc/passwd").map(s::name))
        File(s.dir, "Fora").mkdirs()
        File(s.dir, "NET-abc.SCN").writeBytes(fakeMap("Impostor"))
        assertEquals(emptyList(), s.list())
        assertNull(s.map("@../maps/NET-abc.SCN"))
    }

    @Test
    fun netMapsGoByMark() = shelf { s ->
        val data = fakeMap("Praia")
        val mark = MapShelf.markOf(data)
        assertNull(s.take("0".repeat(32), data)) // não é o que se pediu
        assertNull(s.take("../$mark", data))
        assertNull(s.arrived(mark))
        val m = assertNotNull(s.take(mark, data))
        assertEquals("@NET-$mark.SCN", m.file)
        assertEquals(m, s.map(m.file.lowercase()))
        assertEquals(emptyList(), s.list()) // não é do jogador
        val mine = s.import("x", fakeMap("Minha").inputStream())
        assertEquals("@NET-${mine.mark}.SCN", s.find(mine.mark)!!.file)
        s.rename(mine, "Outra")
        assertEquals("Minha", s.arrived(mine.mark)!!.name) // a sala fica com o que escolheu
        for (i in 0 until 40) fakeMap("M$i").let { s.take(MapShelf.markOf(it), it) }
        assertEquals(24, File(s.dir, "net").list()!!.size)
    }

    /** O mapa de lados certos chega à partida como foi feito; o outro só ganha os lugares. */
    @Test
    fun fixedMapsDressTheSeats() = shelf { s ->
        val races = "HDUBMOEWKFAVPLRG".map { Race("$it", "$it", "h", emptyList()) }
        val c = Catalog(File("nada"), races, listOf(GameMap("A.SCN", "A", 2, 64, 64)), shelf = s)
        val m = s.import("x", fakeMap("Cerco", listOf(listOf(5, 0, 4, 2), listOf(13, 1, 1, 7), listOf(2, 1, 0, 0)), owner = 1).inputStream())
        val b = Battle("A.SCN").on(m, c)
        assertEquals(listOf("O:0:2000", "L:1:250", "U:1:100"), b.seats.filter { it.open }.map { "${it.race}:${it.team}:${it.resources}" })
        assertEquals(listOf(Level.NORMAL, Level.HARD, Level.EASY), b.seats.take(3).map { it.level })
        val ini = IniFile(File(s.dir, "match.ini"))
        b.write(ini, c, Random(1))
        assertEquals(listOf("@Cerco.SCN", "", "march", "still", ""), listOf("map", "p0.mind", "p1.mind", "p2.mind", "p3.mind").map(ini::string))
        val plain = s.import("x", fakeMap("Campo").inputStream())
        val before = Battle("A.SCN", seats = Battle().seats.map { it.copy(race = "E") })
        assertEquals(listOf("E", "E"), before.on(plain, c).seats.filter { it.open }.map { it.race })
        // Sozinho, só num mapa que diz como se vence.
        val alone = s.import("x", fakeMap("Só", listOf(listOf(0, 0, 2, 2)), ending = true).inputStream())
        before.on(alone, c).let { assertTrue(it.seats.count { s -> s.open } == 1 && !it.valid && it.ready(alone)) }
        assertFalse(before.copy(seats = before.seats.map { it.copy(team = 0) }).ready(plain))
        assertEquals(b, Battle.decode(b.encode()))
    }

    /** Os mapas de verdade: o que o motor contou no catálogo tem de bater. */
    @Test
    fun realMaps() {
        val game = System.getProperty("etheria.game").orEmpty()
        val catalog = Catalog.load(File(System.getProperty("etheria.catalog").orEmpty()))
        assumeTrue(game.isNotEmpty() && catalog != null)
        val files = File(game).walkTopDown().filter { it.extension.equals("scn", true) }.associateBy { it.name.uppercase() }
        var seen = 0
        for (m in catalog!!.maps) {
            val f = files[m.file.uppercase()] ?: continue
            val data = f.readBytes()
            val r = assertNotNull(MapFile.read(data), m.file)
            assertEquals(listOf(m.name, m.width, m.height), listOf(r.name, r.width, r.height), m.file)
            // Os da campanha contam no cabeçalho lados que não começam no mapa; o motor manda a lista dos que começam.
            if (m.campaign) assertEquals(m.seats, r.seats, m.file) else assertEquals(m.players, r.seats.size, m.file)
            seen++
        }
        println("mapas do jogo lidos: $seen")
        assertTrue(seen > 50)
    }
}
