package io.github.ald3b4r4n.etheria.core

import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.File
import java.nio.file.Files
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream
import kotlin.random.Random
import kotlin.test.assertEquals
import kotlin.test.assertFailsWith
import kotlin.test.assertFalse
import io.github.ald3b4r4n.etheria.core.RandomMap.Companion.ANY
import kotlin.test.assertNotNull
import kotlin.test.assertNull
import kotlin.test.assertTrue
import org.junit.Test

class CoreTest {
    /** A marca tem de ser a mesma do motor e de scripts/gametext.py. */
    @Test
    fun gameTexts() {
        val before = I18n.language
        try {
            assertEquals(GameText.mark("MINOTAUR  Shaman!"), GameText.mark("minotaur shaman"))
            assertEquals(-0x340d631b7bdddcdbL, GameText.mark("?!"))
            assertTrue(GameText.mark("+5 armor") != GameText.mark("-5 armor") && GameText.mark("+5 armor") == GameText.mark("+15 Armor"))
            I18n.language = Language.PT_BR
            assertEquals("Xamã minotauro", gameName("MINOTAUR SHAMAN"))
            I18n.language = Language.ES
            assertEquals("nothing like this", gameName("nothing like this"))
            I18n.language = Language.EN
            assertEquals("Hall of Plague", gameName("HALL OF PLAGUE"))
        } finally {
            I18n.language = before
        }
    }

    /** Todo povo tem história nas três línguas, e nenhuma ficou por traduzir. */
    @Test
    fun lore() {
        val before = I18n.language
        try {
            assertEquals("ABDEFGHKLMOPRUVWX".toList(), Lore.tales.map { it.race.single() }.sorted())
            val seen = HashSet<String>()
            for (l in Language.entries) {
                I18n.language = l
                for (t in Lore.tales) for (text in t.paragraphs + t.motto) {
                    assertTrue(text.isNotBlank() && text.trim() == text, "${t.race} $l")
                    assertTrue(seen.add(text), "${t.race} $l: $text")
                }
                assertTrue(Lore.tales.all { it.paragraphs.size >= 2 })
            }
        } finally {
            I18n.language = before
        }
    }

    private fun temp(block: (File) -> Unit) {
        val dir = Files.createTempDirectory("etheria").toFile()
        try {
            block(dir)
        } finally {
            dir.deleteRecursively()
        }
    }

    private fun zip(vararg entries: Pair<String, String>): ByteArray = ByteArrayOutputStream().also { out ->
        ZipOutputStream(out).use { z -> entries.forEach { (n, t) -> z.putNextEntry(ZipEntry(n)); z.write(t.toByteArray()); z.closeEntry() } }
    }.toByteArray()

    private val catalog = Catalog(File("."), listOf(Race("H", "Knights", "Lord", listOf("Knight")), Race("U", "Undead", "Lich", emptyList())), listOf(GameMap("A.SCN", "A", 3, 100, 80)))

    @Test
    fun versionsCompare() {
        assertTrue(SemVer.parse("v1.10.0")!! > SemVer.parse("1.9.9")!!)
        assertEquals("1.2.0", SemVer.parse("1.2")!!.toString())
        assertEquals(null, SemVer.parse("abc"))
    }

    @Test
    fun releaseIsParsed() {
        val json = """{"tag_name":"v1.2.3","html_url":"https://x","body":"notas \"novas\"","assets":[{"name":"SHA256SUMS.txt","browser_download_url":"https://s","size":10},{"name":"Etheria-v1.2.3-android-arm64.apk","browser_download_url":"https://a","size":5}]}"""
        val r = ReleaseClient("a/b", "t").parse(json)!!
        assertEquals(SemVer(1, 2, 3), r.version)
        assertEquals("notas \"novas\"", r.notes)
        assertEquals("https://a", r.asset { it.endsWith(".apk") }!!.url)
    }

    @Test
    fun gameFolderFilters() {
        assertTrue(GameFolder.wanted("Assets/Units.xcr"))
        assertTrue(GameFolder.wanted("Music\\Ambient1.mp3"))
        assertFalse(GameFolder.wanted("Battlecry III.exe"))
        assertTrue(GameFolder.wanted("Video/intro.bik"))
        assertFalse(GameFolder.wanted("../fora.xcr"))
        assertEquals("Jogo/", GameFolder.prefixOf(listOf("Jogo/Assets/a.xcr", "Jogo/English/b.xcr", "Jogo/Scenario/c.scn", "leia.txt")))
        assertEquals("", GameFolder.prefixOf(listOf("Assets/a.xcr", "English/b.xcr", "Scenario/c.scn")))
        assertEquals(null, GameFolder.prefixOf(listOf("Assets/a.xcr")))
    }

    @Test
    fun zipIsExtracted() = temp { dir ->
        val data = zip("Jogo/Assets/a.xcr" to "a", "Jogo/English/b.xcr" to "b", "Jogo/Scenario/c.scn" to "c", "Jogo/Battlecry III.exe" to "x")
        GameFolder.extractZip(ByteArrayInputStream(data), dir, data.size.toLong(), { false }) { _, _ -> }
        assertTrue(GameFolder.isGame(dir))
        assertEquals("a", File(dir, "Assets/a.xcr").readText())
        assertFalse(File(dir, "Battlecry III.exe").exists())
        assertFalse(File(dir, ".zip").exists())
        assertFailsWith<java.io.IOException> { GameFolder.extractZip(ByteArrayInputStream(zip("x/leia.txt" to "a")), File(dir, "outro"), 1, { false }) { _, _ -> } }
    }

    @Test
    fun themeIsFoundInAnyCase() = temp { dir ->
        assertEquals(null, GameFolder.theme(dir))
        val song = File(dir, "music/wbc3_theme.MP3").apply { parentFile.mkdirs(); writeText("x") }
        assertEquals(song.canonicalFile, GameFolder.theme(dir)?.canonicalFile)
    }

    @Test
    fun zipCannotEscape() = temp { dir ->
        assertFailsWith<java.io.IOException> { Mods(File(dir, "mods")).install("mau.zip", ByteArrayInputStream(zip("../../fora.txt" to "x"))) }
        assertFalse(File(dir.parentFile, "fora.txt").exists())
    }

    @Test
    fun iniRoundTrip() = temp { dir ->
        val f = File(dir, "a.ini")
        IniFile(f).apply { set("video.sharpness", 0.75f); set("ui.touch", true); set("nome", "a\nb"); save() }
        val i = IniFile(f)
        assertEquals(0.75f, i.float("video.sharpness"))
        assertTrue(i.bool("ui.touch"))
        assertEquals("a b", i.string("nome"))
    }

    @Test
    fun battleIsWritten() = temp { dir ->
        val b = Battle(map = "A.SCN").fit(3)
        assertTrue(b.valid)
        assertEquals(b, Battle.decode(b.encode()))
        val ini = IniFile(File(dir, "match.ini"))
        b.write(ini, catalog, Random(1))
        val back = IniFile(ini.file)
        assertEquals("human", back.string("p0.ctl"))
        assertEquals("H", back.string("p0.race"))
        assertEquals("ai", back.string("p1.ctl"))
        assertTrue(back.string("p1.race") in listOf("H", "U"))
        assertEquals("", back.string("p2.ctl"))
        assertFalse(b.copy(seats = b.seats.map { it.copy(team = 0) }).valid)
        assertEquals(2, Battle(map = "A.SCN", seats = List(8) { Seat(team = it, open = true) }).fit(2).seats.count { it.open })
    }

    /** Cada opção chega ao match.ini, sobrevive a fechar o aplicativo e o que foi guardado pela 0.13 ainda abre. */
    @Test
    fun battleRulesAreWritten() = temp { dir ->
        val catalog = Catalog(dir, listOf(Race("H", "Knights", "Lord", emptyList()), Race("D", "Dwarves", "Thane", emptyList())), listOf(GameMap("A.SCN", "A", 3, 64, 64)))
        val ini = IniFile(File(dir, "match.ini"))
        fun written(b: Battle) = ini.also { b.write(it, catalog, Random(1), hero = Hero.create("Ana", "E", "healer")); it.reload() }
        val plain = Battle(map = "A.SCN").fit(3)
        assertEquals(plain, Battle.decode("A.SCN|500|1|0|" + plain.seats.joinToString(",") { "${it.race}:${it.team}:${it.color}:${it.level.ordinal}:${if (it.open) 1 else 0}" }))
        assertNull(Battle.decode("A.SCN|500"))
        written(plain).let { i ->
            assertEquals(listOf("", "1", "1", "1", "0", "4", "0"), listOf("victory", "fog", "quests", "chests", "weather", "maxkeep", "bans").map(i::string))
            assertFalse("prize" in i.values || "guest" in i.values || "p0.resources" in i.values)
        }

        val b = plain.copy(
            rules = Rules(Victory.MERCHANTS, fog = false, quests = false, chests = false, weather = true, aiQuits = false, maxKeep = 3, toughTowers = true, bans = setOf(Ban.EYRIES, Ban.WALLS), target = 5000, points = 12, guest = 20),
            random = RandomMap(3, 4, 0, 1, 2, 3, towers = true, toughStart = true),
            seats = plain.seats.mapIndexed { i, s -> if (i == 1) s.copy(resources = 3000, level = Level.EMPEROR) else s },
        )
        assertEquals(b, Battle.decode(b.encode()))
        written(b).let { i ->
            assertEquals(listOf("merchants", "0", "0", "0", "1", "0", "2", "1", "18", "5000"), listOf("victory", "fog", "quests", "chests", "weather", "aiquits", "maxkeep", "toughtowers", "bans", "target").map(i::string))
            assertEquals(listOf("12", "3000", "5"), listOf("p1.points", "p1.resources", "p1.level").map(i::string))
            assertEquals(listOf("1", "Ana", "20"), listOf("guest", "hero.name", "hero.level").map(i::string))
            assertFalse("starttowers" in i.values) // só no mapa sorteado
        }

        // "Eu sou o maior" passa por cima do que facilita.
        written(b.copy(explored = true, rules = b.rules.copy(greatest = true))).let { i ->
            assertEquals(listOf("1", "0", "0", "4", "5", "5", "50", "30"), listOf("fog", "quests", "explored", "maxkeep", "p1.points", "p1.level", "p1.hero", "prize").map(i::string))
            assertTrue("p0.hero" !in i.values)
        }
        // A batalha campal não tem castelos; no assassinato todo lado precisa do herói.
        written(plain.copy(rules = Rules(Victory.PITCHED))).let { assertEquals(listOf("0", "50"), listOf(it.string("castles"), it.string("p0.points"))) }
        written(plain.copy(heroes = false, rules = Rules(Victory.ASSASSINS))).let { assertEquals("1", it.string("heroes")) }
        // Sem castelo cada lado leva pelo menos algumas tropas; mas não há como ser rei de um castelo que não existe.
        written(plain.copy(rules = Rules(maxKeep = 0))).let { assertEquals(listOf("0", "10"), listOf(it.string("castles"), it.string("p1.points"))) }
        written(plain.copy(rules = Rules(Victory.KING, maxKeep = 0))).let { assertEquals(listOf("1", "1"), listOf(it.string("castles"), it.string("maxkeep"))) }
        // A horda é o primeiro lado, seja o jogador ou não.
        written(plain.copy(rules = Rules(Victory.HORDE))).let { assertEquals(listOf("human", "ai"), listOf(it.string("p0.ctl"), it.string("p1.ctl"))) }
        written(plain.copy(rules = Rules(Victory.HORDE, horde = false))).let { assertEquals(listOf("ai", "human", "H"), listOf(it.string("p0.ctl"), it.string("p1.ctl"), it.string("p1.race"))) }
        // Contra a horda os times não contam.
        val same = plain.copy(seats = plain.seats.map { it.copy(team = 0) })
        assertEquals(listOf(false, true), listOf(same.valid, same.copy(rules = Rules(Victory.HORDE)).valid))
    }

    @Test
    fun randomMapsAreRecipes() = temp { dir ->
        assertEquals(6, Regex("random:3,4,0,1,2,(\\d),[1-9]\\d*,3").matchEntire(RandomMap(3, 4, 0, 1, 2, 3).file(6, Random(1)))!!.groupValues[1].toInt())
        val any = RandomMap(ANY, ANY, ANY, ANY, ANY, ANY)
        val seen = List(400) { n -> any.file(2, Random(n)).removePrefix("random:").split(',').map { it.toInt() } }
        assertEquals(listOf(3, 9, 4, 3, 2, 2, 3), listOf(0, 1, 2, 3, 4, 5, 7).map { i -> seen.maxOf { it[i] } })
        assertEquals(any, RandomMap.decode(any.encode()))
        assertEquals(RandomMap(), RandomMap.decode("x"))
        val b = Battle(map = RandomMap.MAP).fit(RandomMap.PLAYERS)
        assertTrue(b.isRandom && b.valid)
        val ini = IniFile(File(dir, "match.ini"))
        b.write(ini, Catalog(dir, listOf(Race("H", "Knights", "Lord", emptyList())), emptyList()), Random(1))
        assertTrue(ini.string("map").startsWith("random:1,") && ini.string("title").isNotEmpty() && "starttowers" in ini.values)
    }

    /** O tutorial tem herói próprio e a marca que separa os saves e o resultado dele. */
    @Test
    fun tutorialIsWritten() = temp { dir ->
        val ini = IniFile(File(dir, "match.ini"))
        ini.set("prize", 30)
        Tutorial.write(ini, "Ana")
        ini.reload()
        assertEquals(listOf("Tutorial.SCN", "tutorial", "tutorial", "1", "0", "D", "R", "still", "Ana", "1"), listOf("map", "campaign", "slot", "scripted", "castles", "p0.race", "p1.race", "p1.mind", "hero.name", "hero.level").map(ini::string))
        assertFalse("prize" in ini.values)
    }

    @Test
    fun heroRoundTrip() = temp { dir ->
        val f = File(dir, "hero.ini")
        Hero("Ana", 3, 150, 2, listOf(5, 4, 3, 3), 1, 0).spend(1).save(f)
        val h = Hero.load(f)
        assertEquals(5, h.attributes[1])
        assertEquals(1, h.points)
        assertEquals("Ana", h.name)
        assertEquals(h, h.copy(points = 0).spend(0).copy(points = 1))
        assertEquals(-1, h.portrait) // sem escolha, vale o retrato da raça
        h.copy(portrait = 57).save(f)
        assertEquals(57, Hero.load(f).portrait)
        val wizard = Hero.create("Ana", "E", "healer").copy(omni = true)
        wizard.save(f)
        assertEquals(listOf("E", "healer", "1"), listOf("race", "class", "skillpoints").map(IniFile(f)::string))
        assertEquals(wizard, Hero.load(f))
        val packed = wizard.copy(pack = Pack(List(Pack.WORN) { it }, listOf(7, 9), listOf(4, 0)))
        packed.save(f)
        assertEquals(packed, Hero.load(f))
        assertEquals(mapOf(10 to 3, 7 to 99), Hero.decodeSkills("10:3, ,7:400,x:1,0:5"))
    }

    /** A tabela dos heróis é a do motor; a mesma habilidade na raça e na classe junta os pontos. */
    @Test
    fun heroBook() {
        assertEquals(28, HeroBook.classes.size)
        assertEquals(listOf(7, 5, 7, 9), Calling.entries.map { c -> HeroBook.classes.count { HeroBook.calling(it) == c } })
        assertEquals(listOf(1, 4, 7, 8), HeroBook.attributes("E", "healer"))
        val healer = HeroBook.skillsOf("E", "healer")
        assertEquals(SkillSlot(10, 1, 5), healer.single { it.skill == 10 }) // 0 da raça, 3 da classe e mais 2
        assertEquals(healer, healer.sortedBy { it.opens })
        assertEquals("+20 de vida", HeroBook.text(2, 2))
        assertEquals("+10 de vida", HeroBook.text(2, 0))
        assertEquals(100, HeroBook.mana(22, 9))
        for (race in "HDUBMOEWKFAVPLRGXZ") for (cls in HeroBook.classes) assertTrue(HeroBook.skillsOf("$race", cls).let { s -> s.size in 6..10 && s.map { it.skill }.distinct().size == s.size && s.any { it.opens == 1 } }, "$race $cls")
    }

    /** Trocar de raça ou de classe devolve o que foi gasto; um herói antigo troca as magias por pontos de habilidade. */
    @Test
    fun heroIsRecast() = temp { dir ->
        val fresh = Hero.create("Ana", "E", "healer")
        assertEquals(1 to 1, fresh.points to fresh.skillPoints)
        val grown = fresh.atLevel(6).spend(2).spend(2).learn(10).learn(10).learn(10)
        assertEquals(listOf(4, 3, 8), listOf(grown.points, grown.skillPoints, grown.slots.single { it.skill == 10 }.points))
        assertEquals(grown, grown.learn(3)) // só abre no nível 25
        assertEquals(fresh.atLevel(6), grown.recast("E", "healer"))
        val orc = grown.recast("O", "warrior")
        assertEquals(listOf(6, 6, 6), listOf(orc.level, orc.points, orc.skillPoints))
        assertEquals(HeroBook.attributes("O", "warrior"), orc.attributes)

        val f = File(dir, "hero.ini")
        f.writeText("name=Bia\nlevel=5\nxp=400\npoints=2\nattr0=9\nattr1=3\nattr2=5\nattr3=3\nspells=8,15,17\nwins=4\n")
        val old = Hero.load(f)
        assertEquals(listOf("", 3, 9), listOf(old.cls, old.skillPoints, old.attributes[0]))
        assertTrue(old.slots.isEmpty())
        old.save(f)
        val now = Hero.load(f).recast("H", "archmage")
        assertEquals(listOf(5, 5, 8, 400, 4), listOf(now.level, now.points, now.skillPoints, now.xp, now.wins))
    }

    /** Subir por trapaça dá no mesmo que ganhar a experiência. */
    @Test
    fun heroLevelIsSet() {
        val h = Hero.create("Ana", "H", "warrior")
        val up = h.atLevel(10)
        assertEquals(h.gain(up.xp), up)
        assertEquals(0f, up.progress)
        assertEquals(h, up.atLevel(1))
        assertEquals(up, up.atLevel(10))
        assertEquals(Hero.MAX_LEVEL, h.atLevel(400).level)
        assertEquals(1, h.atLevel(-3).level)
        assertEquals(0, h.atLevel(9).copy(points = 1).atLevel(1).points)
        assertEquals(10 to 10, up.points to up.skillPoints) // um de cada por nível, como no motor
    }

    /** As folhas do herói andando e os retratos podem faltar: vêm da cópia do jogador. */
    @Test
    fun heroArt() = temp { dir ->
        val c = Catalog(dir, emptyList(), emptyList())
        assertEquals(null, c.walk("D", true))
        assertEquals(emptyList(), c.portraits)
        for (n in listOf("campaign/walk_D.png", "campaign/walk_H.png", "campaign/walk_H_new.png", "portraits/00.png", "portraits/57.png")) File(dir, n).apply { parentFile.mkdirs() }.writeText("x")
        assertEquals("walk_H_new.png", c.walk("H", true)?.name)
        assertEquals("walk_H.png", c.walk("H", false)?.name)
        assertEquals("walk_D.png", c.walk("D", true)?.name)
        assertEquals(listOf(0, 57), Catalog(dir, emptyList(), emptyList()).portraits)
        assertEquals(File(dir, "portraits/07.png"), c.portrait(7))
    }

    @Test
    fun modsAndSaves() = temp { dir ->
        val w = Workspace(dir)
        w.mods.install("Raça nova.zip", ByteArrayInputStream(zip("pasta/mod.ini" to "name=Elfos do Mar\n", "pasta/mar.race" to "letter=1\n")))
        val m = w.mods.list().single()
        assertEquals("Elfos do Mar", m.name)
        assertTrue(File(m.dir, "mar.race").isFile)
        w.mods.setEnabled(m, false)
        assertFalse(w.mods.list().single().enabled)
        File(dir, "saves").mkdirs()
        File(dir, "saves/1.sav").writeText("x")
        IniFile(File(dir, "saves/1.ini")).apply { set("map", "Vale"); set("stamp", 10); save() }
        assertEquals("Vale", w.saves.list().single().map)
        w.saves.delete(w.saves.list().single())
        assertTrue(w.saves.list().isEmpty())
    }

    /** As partidas de todas as sessões aparecem, cada uma com o nome que a distingue. */
    @Test
    fun savesOfEverySession() = temp { dir ->
        val before = I18n.language
        try {
            I18n.language = Language.PT_BR
            val w = Workspace(dir)
            File(dir, "saves").mkdirs()
            for ((i, slot) in listOf("auto", "auto~2", "3", "tutorial-rapido", "camp2-auto", "camp2-5", "camp1-rapido~3").withIndex()) {
                File(dir, "saves/$slot.sav").writeText("x")
                IniFile(File(dir, "saves/$slot.ini")).apply { set("map", "Vale"); set("stamp", 10 + i); save() }
            }
            assertEquals(listOf("Tutorial · Rápido", "Posição 3", "Automático 2", "Automático"), w.saves.list().map { it.title })
            assertEquals(listOf(1 to "Campanha 1 · Rápido 3", 2 to "Campanha 2 · Posição 5", 2 to "Campanha 2 · Automático"), w.saves.campaign().map { it.first to it.second.title })
            assertEquals("camp2-5", w.saves.latest("camp2")?.slot)
            w.saves.clear("camp2")
            assertEquals(listOf(1), w.saves.campaign().map { it.first })
            assertEquals(4, w.saves.list().size)
        } finally {
            I18n.language = before
        }
    }

    @Test
    fun catalogIsRead() = temp { dir ->
        File(dir, "catalog.json").writeText("""{"version": 1, "races": [{"id": "H", "name": "Knights", "hero": "Lord", "units": ["Knight", "Archer \"x\""]}], "army": [{"code": "AHKX", "name": "SWORDSMAN", "races": "0,12", "points": 1}, {"code": "AADR", "name": "FIRE DRAGON", "races": "", "points": 12}], "maps": [{"file": "B.SCN", "name": "B", "players": 4, "w": 10, "h": 20}, {"file": "A.SCN", "name": "A", "players": 2, "w": 1, "h": 2}]}""")
        val c = assertNotNull(Catalog.load(dir))
        assertEquals(listOf("Knight", "Archer \"x\""), c.races.single().units)
        assertEquals(listOf(setOf(0, 12), emptySet()), c.units.map { it.races })
        assertEquals("A.SCN", c.maps.first().file)
        assertEquals(20, c.map("b.scn")!!.height)
    }
}
