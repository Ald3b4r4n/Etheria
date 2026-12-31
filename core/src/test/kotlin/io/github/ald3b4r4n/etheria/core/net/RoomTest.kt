package io.github.ald3b4r4n.etheria.core.net

import io.github.ald3b4r4n.etheria.core.Battle
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.GameMap
import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.IniFile
import io.github.ald3b4r4n.etheria.core.Pack
import io.github.ald3b4r4n.etheria.core.Race
import io.github.ald3b4r4n.etheria.core.RandomMap
import io.github.ald3b4r4n.etheria.core.Rules
import java.io.DataInputStream
import java.io.File
import java.net.Socket
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread
import kotlin.test.assertEquals
import kotlin.test.assertFalse
import kotlin.test.assertNotNull
import kotlin.test.assertNull
import kotlin.test.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test

/** A sala com soquetes de verdade, todos neste computador. */
class RoomTest {
    private val catalog = Catalog(
        File("nada"), listOf("H", "D", "U").map { Race(it, "R$it", "h", emptyList()) },
        listOf(GameMap("Quatro.scn", "Quatro", 4, 64, 64, mark = "m4"), GameMap("Dois.scn", "Dois", 2, 64, 64, mark = "m2")), mark = "regras",
    )
    private val open = CopyOnWriteArrayList<Lobby>()

    private fun wait(what: String, seconds: Int = 10, test: () -> Boolean) {
        val end = System.nanoTime() + TimeUnit.SECONDS.toNanos(seconds.toLong())
        while (!test()) {
            assertTrue(System.nanoTime() < end, "demorou: $what")
            Thread.sleep(10)
        }
    }

    private fun hero(name: String, level: Int = 1) = Hero.create(name, "H", "warrior").atLevel(level)
    private fun host(battle: Battle = Battle("Quatro.scn"), password: String = "", catalog: Catalog = this.catalog, name: String = "Ana") =
        RoomHost(Profile(name, hero(name, 12), "s0"), catalog, "1.0", Opening("Sala da $name", battle, password, port = 0)).also(open::add)

    private fun guest(h: RoomHost, name: String, password: String = "", catalog: Catalog = this.catalog, version: String = "1.0", secret: String = name) =
        RoomGuest("127.0.0.1", h.port, Profile(name, hero(name, 5), secret, "U"), catalog, version, password).also(open::add)

    private fun RoomGuest.sits() = apply { wait("entrar") { tie.value == Tie.In && room.value != null } }
    private fun RoomGuest.why(): Refusal {
        wait("recusa") { tie.value is Tie.Out }
        return (tie.value as Tie.Out).why
    }

    private fun clean(block: () -> Unit) = try {
        block()
    } finally {
        open.forEach { it.close() }
    }

    @Test
    fun sitting() = clean {
        val h = host()
        assertEquals(listOf(Place.PERSON, Place.FREE, Place.FREE, Place.FREE, Place.CLOSED), h.room.value!!.places.take(5))
        val a = guest(h, "Bia").sits()
        val b = guest(h, "Bia").sits() // o segredo é o mesmo: toma o lugar da primeira
        wait("um lugar só") { h.room.value!!.people.size == 2 }
        assertEquals(1, b.room.value!!.me)
        a.close()
        val c = guest(h, "Bia", secret = "outra").sits()
        wait("três") { h.room.value!!.people.size == 3 }
        assertEquals("Bia 2", h.room.value!!.people.getValue(2).name)
        assertEquals(5, h.room.value!!.people.getValue(2).level)
        assertEquals("U", h.room.value!!.battle.seats[2].race) // a raça com que ele costuma jogar

        // Cor ocupada não troca; raça e time, sim.
        val color = h.room.value!!.battle.seats[0].color
        c.change { it.copy(race = "D", team = 0, color = color) }
        wait("raça") { b.room.value!!.battle.seats[2].race == "D" }
        assertEquals(0, h.room.value!!.battle.seats[2].team)
        assertTrue(h.room.value!!.battle.seats[2].color != color)
        c.move(3)
        wait("mudou de lugar") { c.room.value!!.me == 3 }
        assertEquals("D", h.room.value!!.battle.seats[3].race)
        assertEquals(Place.FREE, h.room.value!!.places[2])
        c.move(0) // ocupado
        c.hero(hero("Bia", 30))
        wait("herói") { h.room.value!!.people[3]?.level == 30 }

        // Prontos, até o anfitrião mudar alguma coisa.
        assertEquals(Block.NOT_READY, h.room.value!!.block)
        b.setReady(true)
        c.setReady(true)
        wait("prontos") { h.room.value!!.block == null }
        assertTrue(h.setPlace(2, Place.AI))
        assertEquals(Block.NOT_READY, h.room.value!!.block)
        assertTrue(h.setSeat(2) { it.copy(race = "U") })
        assertFalse(h.setSeat(1) { it.copy(race = "U") })
        assertFalse(h.setBattle { it.copy(map = "Dois.scn") }) // são três
        c.say("  olá\ngente  ")
        wait("conversa") { h.talk.value.last().text == "olágente" && b.talk.value.last() == h.talk.value.last() }
        assertTrue(h.kick(3))
        assertEquals(Refusal.KICKED, c.why())
        assertEquals(Refusal.KICKED, guest(h, "Bia", secret = "outra").why())
        assertTrue(h.setBattle { it.copy(map = "Dois.scn") })
        wait("mapa") { b.room.value!!.battle.map == "Dois.scn" && b.room.value!!.capacity == 2 }
        h.close()
        assertEquals(Refusal.CLOSED, b.why())
    }

    @Test
    fun refusals() = clean {
        val h = host(Battle("Dois.scn"), password = "abre")
        assertEquals(Refusal.VERSION, guest(h, "Bia", "abre", version = "0.9").why())
        assertEquals(Refusal.PASSWORD, guest(h, "Bia", "fecha").why())
        assertEquals(Refusal.RULES, guest(h, "Bia", "abre", catalog.copy(mark = "outras")).why())
        val b = guest(h, "Bia", "abre", catalog.copy(maps = listOf(catalog.maps[1].copy(mark = "diferente")))).sits()
        wait("sem o mapa") { h.room.value!!.block == Block.NO_MAP }
        b.setReady(true)
        Thread.sleep(100)
        assertFalse(h.room.value!!.people.getValue(1).ready)
        assertEquals(Refusal.FULL, guest(h, "Cal", "abre").why())
        // Quem não fala a língua da sala é posto para fora e não atrapalha.
        Socket("127.0.0.1", h.port).use { s ->
            s.getOutputStream().write("GET / HTTP/1.1\r\n\r\n".toByteArray())
            s.soTimeout = 3000
            assertTrue(runCatching { s.getInputStream().readAllBytes() }.isSuccess)
        }
        h.close()
        val port = h.port
        assertEquals(Refusal.NO_ANSWER, RoomGuest("127.0.0.1", port, Profile("X", Hero(), "x"), catalog, "1.0").also(open::add).why())
    }

    @Test
    fun search() = clean {
        val h = host(password = "x")
        var found = emptyList<Found>()
        val f = Finder { found = it }
        try {
            wait("achar a sala") { found.any { it.port == h.port } }
            val one = found.single { it.port == h.port }
            assertEquals(listOf("Sala da Ana", "Quatro", 1, 4, "1.0", true, false), listOf(one.title, one.map, one.people, one.capacity, one.version, one.locked, one.playing))
        } finally {
            f.close()
        }
        h.close()
    }

    /** Um motor que só conversa com a porta da partida e soma os turnos. */
    private class Fake(val ini: Map<String, String>) {
        val socket = Socket("127.0.0.1", ini.getValue("net.port").toInt())
        val pipe = Pipe(socket, "falso", packs = false).apply { limit = Pipe.LARGE }
        val turns = CopyOnWriteArrayList<Int>()
        val types = CopyOnWriteArrayList<Int>()
        @Volatile var alone = false

        init {
            pipe.start({ type, body ->
                types += type
                if (type == Down.TURN) turns += body.word()
                if (type == Down.LOAD) turns += body.word()
                if (type == Down.ASK) pipe.send(Up.STATE, words(turns.lastOrNull() ?: 0, 1))
                if (type == Down.TURN && body.word() % 10 == 0) pipe.send(Up.DONE, words(body.word(), 1))
            }) { alone = true }
            pipe.send(Up.HELLO, ini.getValue("net.token").toByteArray())
            pipe.send(Up.READY, words(1))
        }
    }

    @Test
    fun match() = clean {
        val h = host(Battle("Quatro.scn", rules = Rules(points = 3)))
        val b = guest(h, "Bia").sits()
        val inis = java.util.concurrent.ConcurrentHashMap<String, Map<String, String>>()
        h.onStart = { inis["a"] = it }
        b.onStart = { inis["b"] = it }
        h.setPlace(2, Place.AI)
        assertFalse(h.start())
        b.setReady(true)
        wait("pronta") { h.room.value!!.block == null }
        assertTrue(h.start())
        wait("começo") { inis.size == 2 }
        val (ia, ib) = inis.getValue("a") to inis.getValue("b")
        assertEquals(ia.filterKeys { !it.startsWith("net.") }, ib.filterKeys { !it.startsWith("net.") })
        assertEquals(listOf("0", "1"), listOf(ia["net.me"], ib["net.me"]))
        assertEquals(listOf("human", "human", "ai", null), (0..3).map { ia["p$it.ctl"] })
        assertEquals(listOf("Ana", "Bia", "12", "5"), listOf(ia["p0.name"], ia["p1.name"], ia["p0.hero.level"], ia["p1.hero.level"]))
        assertEquals(listOf("3", "10", "3"), (0..2).map { ia["p$it.points"] }) // sete níveis abaixo: sete pontos a mais
        assertFalse(h.setPlace(3, Place.AI)) // em partida, a mesa não muda
        assertEquals(Refusal.PLAYING, guest(h, "Cal").why())

        // Um intruso sem a senha não entra pela porta do motor.
        val thief = Fake(ia + ("net.token" to "0".repeat(32)))
        wait("intruso") { thief.alone }
        val (ea, eb) = Fake(ia) to Fake(ib)
        wait("turnos") { ea.turns.size > 20 && eb.turns.size > 20 }
        assertEquals((1..20).toList(), eb.turns.take(20))
        assertTrue(b.room.value!!.playing && !b.away.value)

        // O motor de um convidado morre: ele pode voltar para a partida.
        eb.socket.close()
        wait("fora") { b.away.value }
        inis.clear()
        b.back()
        wait("de volta") { inis.containsKey("b") }
        val again = Fake(inis.getValue("b"))
        wait("cópia") { Down.LOAD in again.types && again.turns.size > 10 }
        assertFalse(b.away.value)

        // O aplicativo dele inteiro morre e abre de novo.
        inis.clear()
        val c = guest(h, "Bia").also { it.onStart = { i -> inis["c"] = i } }.sits()
        wait("a escolha é dele") { c.away.value }
        assertTrue(inis.isEmpty())
        c.back()
        wait("abriu") { inis.containsKey("c") }
        val third = Fake(inis.getValue("c"))
        wait("cópia de novo") { Down.LOAD in third.types && third.turns.size > 10 }

        // Todos saem: a sala volta a ser uma sala.
        third.pipe.send(Up.BYE)
        third.pipe.finish()
        Thread.sleep(200)
        assertTrue(h.room.value!!.playing)
        ea.pipe.send(Up.BYE)
        ea.pipe.finish()
        wait("fim") { !h.room.value!!.playing && !c.room.value!!.playing }
        assertEquals(setOf("Ana", "Bia"), h.room.value!!.people.values.map { it.name }.toSet())
        assertEquals(Block.NOT_READY, h.room.value!!.block)
    }

    @Test
    fun strangersTexts() {
        assertEquals("ab c", clean(" a\u0000b\u202E c\n", 10))
        val h = heroFrom("name=Zé\u0007\nlevel=900\nxp=-5\npoints=99999\nattr0=-3\nclass=nada\nrace=../\nskills=10:3,7:500\nworn=1,99999999\npotions=500,2\nportrait=1000\nomni=1\nnet.port=1")
        assertEquals(listOf("Zé", 50, 0, Hero.MAX_POINTS, 1, "", "", 99, false), listOf(h.name, h.level, h.xp, h.points, h.attributes[0], h.cls, h.race, h.portrait, h.omni))
        assertEquals(mapOf(10 to 3, 7 to 99), h.skills)
        assertEquals(Pack(listOf(1, 9999), emptyList(), listOf(99, 2)), h.pack)
        val own = Hero.create("Eva", "D", "warrior", 7).atLevel(9)
        assertEquals(own, heroFrom(heroText(own)))
        val s = Script.read("map=A.scn\nload=auto\nnet.port=5\nscripted=1\np1.ctl=human\np9.ctl=ai\ncampaign=x\np0.hero.name=Bo\nportrait=3\np0.troops=a|b")
        assertEquals(setOf("map", "p1.ctl", "p0.hero.name", "p0.troops"), s.keys)
    }

    /** Com -Petheria.game, -Petheria.catalog e -Petheria.bot=<net_bot.exe>[;<outro>]: motores de verdade, sem tela. */
    @Test
    fun realEngines() = clean {
        val game = System.getProperty("etheria.game")
        val bots = System.getProperty("etheria.bot")?.split(';').orEmpty()
        assumeTrue(game != null && bots.isNotEmpty())
        val real = assertNotNull(Catalog.load(File(System.getProperty("etheria.catalog"))))
        val dir = java.nio.file.Files.createTempDirectory("sala").toFile()
        class Run(val name: String, val n: Int, spoil: Int = 0) {
            val sums = java.util.concurrent.ConcurrentHashMap<Int, String>()
            val words = CopyOnWriteArrayList<String>()
            lateinit var p: Process
            val open: (Map<String, String>) -> Unit = { ini ->
                val f = File(dir, "$name-${System.nanoTime()}.ini")
                IniFile(f).apply { ini.forEach(::set) }.save()
                p = ProcessBuilder(bots[n % bots.size], game, f.path, "120", "$n", "$spoil").redirectErrorStream(true).start()
                val mine = p
                thread(isDaemon = true) {
                    mine.inputStream.bufferedReader().forEachLine { l ->
                        val (a, b) = "$l ".split(' ')
                        a.toIntOrNull()?.let { t -> sums.merge(t, b) { x, y -> if (x == y) x else "$x/$y" } } ?: words.add(l)
                    }
                }
            }
        }
        try {
            val h = host(Battle(RandomMap.MAP, random = RandomMap(size = 1), rules = Rules(points = 20, chests = true, weather = true)), catalog = real)
            val b = guest(h, "Bia", catalog = real).sits()
            val c = guest(h, "Cal", catalog = real).sits()
            val runs = listOf(Run("ana", 0), Run("bia", 1, spoil = 105), Run("cal", 2))
            listOf(h, b, c).zip(runs).forEach { (l, r) -> l.onStart = r.open }
            h.setPlace(3, Place.AI)
            b.setReady(true)
            c.setReady(true)
            wait("prontos") { h.room.value!!.block == null }
            assertTrue(h.start())
            fun reach(turn: Int, who: List<Run> = runs) = wait("turno $turn: ${runs.map { it.sums.keys.maxOrNull() to it.words }}", 60) { who.all { (it.sums.keys.maxOrNull() ?: 0) >= turn } }
            reach(160) // a conta do segundo erra no turno 105 e é acertada pela cópia de outro
            assertTrue(runs[1].words.any { it.startsWith("carregou") }, "${runs[1].words}")
            runs[2].p.destroyForcibly() // o terceiro cai, a máquina assume, e ele volta
            wait("caiu") { c.away.value }
            reach(280, runs.take(2))
            c.back()
            reach(380)
            assertNull(runs.flatMap { it.words }.firstOrNull { "ruim" in it || "mapa" in it || "sozinho" in it })
            var same = 0
            for (t in 140..380 step 20) {
                val all = runs.mapNotNull { it.sums[t] }.distinct()
                assertEquals(1, all.size, "turno $t: ${runs.map { it.sums[t] }}")
                same++
            }
            println("turnos conferidos: $same, ${runs.map { it.words }}")
            runs.forEach { it.p.destroyForcibly() }
        } finally {
            dir.deleteRecursively()
        }
    }
}
