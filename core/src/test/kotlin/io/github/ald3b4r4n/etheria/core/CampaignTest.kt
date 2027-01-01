package io.github.ald3b4r4n.etheria.core

import io.github.ald3b4r4n.etheria.core.campaign.Attitude
import io.github.ald3b4r4n.etheria.core.campaign.Bonus
import io.github.ald3b4r4n.etheria.core.campaign.Campaign
import io.github.ald3b4r4n.etheria.core.campaign.CampaignData
import io.github.ald3b4r4n.etheria.core.campaign.CampaignState
import io.github.ald3b4r4n.etheria.core.campaign.DeedKind
import io.github.ald3b4r4n.etheria.core.campaign.Gear
import io.github.ald3b4r4n.etheria.core.campaign.LooseXml
import io.github.ald3b4r4n.etheria.core.campaign.Replay
import io.github.ald3b4r4n.etheria.core.campaign.Shift
import io.github.ald3b4r4n.etheria.core.campaign.Soldier
import io.github.ald3b4r4n.etheria.core.campaign.Xcr
import io.github.ald3b4r4n.etheria.core.campaign.attitude
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.file.Files
import kotlin.test.assertEquals
import kotlin.test.assertFalse
import kotlin.test.assertNotNull
import kotlin.test.assertNull
import kotlin.test.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test

/** Uma campanha inventada, com as mesmas manias dos arquivos do jogo; e, se houver uma cópia por perto, a de verdade. */
class CampaignTest {
    private fun temp(block: (File) -> Unit) {
        val dir = Files.createTempDirectory("etheria").toFile()
        try {
            block(dir)
        } finally {
            dir.deleteRecursively()
        }
    }

    private val files = mapOf(
        "LOC_Isle.loc" to """<Location code="LOC_SUNDEREDISLE"><Name>Isle</Name><Description><Paragraph>Um</Paragraph><Paragraph>Dois &apos;x&apos;</Paragraph></Description>
            <Diplomacy owner="6" hate="0"/><Position x="10" y="20"/><Text x="10" y="5"/>
            <Actions><Action code="ACT_Fight"><Action code="ACT_Shop"/><Action code="ACT_Ask"/></Actions>
            <Variables><Variable index="0" id="fight_done" value="0"/></Variables>
            <Links><Link code="LOC_TOWN" traveltime="5" type="Sea">Sail</Link><Link code="LOC_FAR" traveltime="3" type="Land">Walk</Link></Links></Location>""",
        "LOC_Town.loc" to """<Location code="LOC_TOWN"><Name>Town</Name><Diplomacy owner="1" hate="0"/><Position x="50" y="60"/><Actions><Action code="ACT_Tavern"/><Action code="ACT_Train"/><Action code="ACT_Hire"/></Actions>
            <Variables><Variable index="0" id="ambush_done" value="0"/></Variables><Links></Links><Ambushes><Ambush type="enter" code="AMB_Road"/></Ambushes></Location>""",
        "LOC_Far.loc" to """<Location code="LOC_FAR"><Name>Far</Name><Diplomacy owner="2" hate="0"/><Position x="90" y="60"/><Actions></Actions><Conditions><Condition type="check" id="global_episode" action="gt" value="0"/></Conditions></Location>""",
        "ACT_Fight.act" to """<Action code="ACT_FIGHT" type="battle"><Name>Fight</Name><Description>Go</Description><Reward type="crowns" data="50" shorttext="50">x</Reward><Reward type="xp" data="100"/><Reward type="item" data="2"/><Reward type="bonus" data="0"/>
            <Diplomacy side="13" modification="-3" min="-1000"/><Diplomacy side="12" modification="+10" max="15"/><Map code="MAP_FIGHT"/>
            <Conditions><Condition type="check" id="fight_done" action="eq" value="0"/><Condition type="victory" id="fight_done" action="assign" value="1"/><Condition type="victory" id="global_episode" action="add" value="1"/></Conditions>
            <Journal type="victory" important="yes"><Paragraph>Won</Paragraph></Journal><Journal type="defeat" important="no"><Paragraph>Lost</Paragraph></Journal></ Action >""",
        "ACT_Shop.act" to """<Action code="ACT_SHOP" type="item"><Name>Shop</Name><Sell price="50"/><Items price="120"><Item type="random" chance="100" minquality="0" maxquality="1"/><Item type="fixed" chance="100" minquality="0" maxquality="0" index="3"/></Items></Action>""",
        "ACT_Ask.act" to """<Action code="ACT_ASK" type="choice"><Name>Ask</Name><Message>?</Message><Option choice="0">No</Option><Option choice="1">Yes</Option><Journal choice="1" important="no"><Paragraph>Yes!</Paragraph></Journal><Diplomacy choice="0" side="1" modification="-20" min="-1000"/></Action>""",
        "ACT_Tavern.act" to """<Action code="ACT_TAVERN" type="mercenary"><Name>Tavern</Name><Mercenaries><Mercenary type="fixed" side="0" index="1" chance="100"/><Mercenary type="random" side="-1" index="0" minquality="1" maxquality="1" chance="100"/></Mercenaries ></Action>""",
        "ACT_Train.act" to """<Action code="ACT_TRAIN" type="xp"><Name>Train</Name><Data cost="18" image="0"/></Action>""",
        "ACT_Hire.act" to """<Action code="ACT_HIRE" type="retinue"><Name>Hire</Name><Unit name="fixed" level="6" code="AADW">Ragnar</Unit><Data cost="10" race="17"/></Action>""",
        "AMB_Road.amb" to """<Ambush code="AMB_ROAD"><Name>Trap</Name><Chances ally="0" friend="0" neutral="100" enemy="100"/><Map code="MAP_RANDOM"/><Conditions><Condition type="check" id="ambush_done" action="eq" value="0"/><Condition type="victory" id="ambush_done" action="assign" value="1"/></Conditions></Ambush>""",
        "MAP_Fight.map" to """<Map code="MAP_FIGHT"><Name file="C_Fight"/><Battle victory="standard" points="20" hidden="1" fog="1" level="5"/><Side id="1" race="13" team="0" relativeai="1"/><Side id="2" race="16" team="0" ai="0" nohero="1"/><Hero id="1" race="13" relativelevel="4" class="1">Chief</Hero></Map>""",
        "MAP_Random.map" to """<Map code="MAP_RANDOM"><Name file="random"/><RandomData size="0" terrain="9" temples="0" animals="0" resources="0"/><Battle victory="pitched battle" points="14" hidden="0" fog="0" level="0"/><Side id="0" team="0"/><Side id="1" race="4" team="0" ai="0"/></Map>""",
        "C_Fight.txt" to "objetivos",
        "Global.var" to """<Globals><Variable index="0" id="global_episode" value="0"/></Globals>""",
        "Global.bon" to """<Bonuses><Bonus index="0"><Name>Eye</Name><Data type="vision" data="2"/></Bonus></Bonuses>""",
        "Global.hnt" to """<Hints><Hint levels="1"><Text>Go</Text><Condition type="check" id="global_episode" action="eq" value="0"/></Hint></Hints>""",
    )
    private val items = """<Items><Item id="1"><Name>Staff</Name><Power id="0" type="crushing" data="5"/><Image iconrow="1" iconcol="1"/><Data value="10" level="minor" rarity="10"/></Item>
        <Item id="2"><Name>Sword</Name><Power id="0" type="slashing" data="9"/><Power id="1" type="fire resistance" data="20"/><Image iconrow="0" iconcol="1"/><Data value="100" level="greater" rarity="1"/></Item>
        <Item id="3"><Name>Boots</Name><Power id="0" type="speed" data="2"/><Image iconrow="9" iconcol="0"/><Data value="50" level="artifact" rarity="1"/></Item>
        <Sets><Set id="0"><Name>Both</Name><Power type="morale" data="5"/><Item id="2"/><Item id="3"/></Set></Sets></Items>"""
    private val mercenaries = """<Mercenaries><Mercenary id="1" cost="50" rarity="5" race="0" quality="1"><Name>Band</Name><Unit id="AHEX" number="1" level="6" name="Rupert">Rupert</Unit><Unit id="AHDX" number="4" level="2">4</Unit></Mercenary>
        <Mercenary id="2" cost="60" rarity="4" race="1" quality="1"><Name>Other</Name><Unit id="ADGX" number="2" level="5">2</Unit></Mercenary></Mercenaries>"""

    /** Escreve um XCR cifrado, com a mesma tabela que o leitor desfaz. */
    private fun xcr(file: File, entries: Map<String, String>) {
        val coded = ArrayList<Int>()
        var state = 0x2D8
        while (coded.size < 256) {
            state = (state * 0x6255 + 0x3619) and 0xFFFF
            minOf(255, (state shl 8) / 65535).let { if (it !in coded) coded += it }
        }
        val bodies = entries.values.map { t -> t.toByteArray(Charsets.ISO_8859_1).map { coded[it.toInt() and 255].toByte() }.toByteArray() }
        var at = 28 + 532 * entries.size
        val b = ByteBuffer.allocate(at + bodies.sumOf { it.size }).order(ByteOrder.LITTLE_ENDIAN)
        b.put("xcr File 1.00".toByteArray()).position(20)
        b.putInt(entries.size).putInt(b.capacity())
        entries.keys.zip(bodies).forEachIndexed { i, (name, body) ->
            b.position(28 + 532 * i)
            b.put(name.toByteArray()).put(0)
            b.position(28 + 532 * i + 512)
            b.putInt(at).putInt(body.size).putInt(0).putInt(0).putInt(1)
            at += body.size
        }
        b.position(28 + 532 * entries.size)
        bodies.forEach { b.put(it) }
        file.parentFile.mkdirs()
        file.writeBytes(b.array())
    }

    private fun game(dir: File, files: Map<String, String> = this.files): Campaign {
        xcr(File(dir, "English/Campaign.xcr"), files)
        xcr(File(dir, "English/Items.xcr"), mapOf("Items.xml" to items))
        xcr(File(dir, "English/Mercenaries.xcr"), mapOf("Mercenaries.xml" to mercenaries))
        File(dir, "NamingSets").mkdirs()
        val seats = listOf(MapSeat(0), MapSeat(1, 13, ai = 3), MapSeat(2, 5, ai = 2))
        val units = listOf(GameUnit("AHDX", "KNIGHT", setOf(0, 12), 4), GameUnit("AADW", "DWARF", emptySet(), 6))
        return Campaign(CampaignData.load(dir), Catalog(dir, listOf(Race("H", "Knights", "Lord", emptyList())), listOf(GameMap("C_FIGHT.SCN", "C_Fight", 3, 64, 64, seats)), units))
    }

    @Test
    fun xmlIsForgiving() {
        val n = LooseXml.parse("<?xml?><A x=\"1\"><!-- <B/> --><B>a &amp; b</ B ><C y=\"+4\">\n um\n dois </A>")
        assertEquals("a & b", n.textOf("B"))
        assertEquals("um dois", n.textOf("C"))
        assertEquals(4, n.first("C")!!.int("y"))
        assertEquals(1, n.all("A").size)
    }

    @Test
    fun xcrIsRead() = temp { dir ->
        val f = File(dir, "a.xcr")
        xcr(f, mapOf("Um.txt" to "olá", "dois.txt" to "x"))
        assertEquals("olá", Xcr(f).text("UM.TXT"))
        assertNull(Xcr(f).text("nada"))
    }

    @Test
    fun aBattleChangesTheWorld() = temp { dir ->
        val c = game(dir)
        var s = c.begin("Ana", 0, Level.NORMAL, 7)
        assertEquals(setOf("LOC_SUNDEREDISLE", "LOC_TOWN"), s.known)
        assertEquals(listOf("Um", "Dois 'x'"), c.data.places.getValue(s.place).description)
        assertEquals(listOf("ACT_FIGHT", "ACT_SHOP", "ACT_ASK"), c.deeds(s).map { it.code })
        assertEquals(listOf("Go"), c.hint(s))

        s = s.copy(retinue = listOf(Soldier("AADW", 6, 0, "Ragnar"), Soldier("AADW", 1, 0, "Outro")))
        val d = c.deeds(s).first()
        val plan = c.plan(s, d)!!
        assertEquals("C_FIGHT.SCN", plan.file)
        assertEquals(20 + 4 + 4, plan.points) // 4 do nível normal e 4 pelo herói adversário mais forte
        val foe = plan.foes[0]
        assertEquals(listOf(13, 4, 2, 5), listOf(foe.race, foe.ai, foe.level, foe.heroLevel))
        assertEquals("Chief", foe.heroName)
        assertTrue(plan.foes[1].noHero && plan.foes[1].ai == 0 && plan.foes[1].race in 0..15)
        assertEquals(listOf(0, 1), c.usual(s, plan))

        val ini = IniFile(File(dir, "match.ini"))
        s = c.fight(s, plan, listOf(0), mapOf("AHDX" to 2), 1, ini)
        ini.reload()
        assertEquals("AADW:6:0:1:Ragnar|AHDX:0:0:0:|AHDX:0:0:0:", ini.string("p0.troops"))
        assertEquals("14", ini.string("p0.points"))
        assertEquals("L", ini.string("p1.race"))
        assertEquals("C_Fight.txt", ini.string("text"))
        assertEquals("camp1", ini.string("slot"))
        assertEquals("still", ini.string("p2.mind"))
        assertEquals(Bonus.entries.size, ini.string("hero.bonus").split(',').size)

        // A espera sobrevive a fechar o aplicativo.
        val file = File(dir, "1.ini")
        s = s.copy(hero = s.hero.copy(portrait = 33))
        s.save(file)
        assertEquals(s, CampaignState.load(file))

        val r = IniFile(File(dir, "result.ini"))
        assertNull(c.finish(s, 1, r))
        r.set("campaign", ini.string("campaign"))
        r.set("won", true)
        r.set("hero.level", 2)
        r.set("hero.xp", 40)
        r.set("hero.points", 4)
        (0..3).forEach { r.set("hero.attr$it", 3) }
        r.set("retinue", "AADW:7:60:1:Ragnar")
        r.set("veterans", "AHDX:3:12:0:")
        assertNull(c.finish(s, 2, r))
        val o = c.finish(s, 1, r)!!
        assertEquals(true, o.won)
        assertEquals(listOf(Soldier("AADW", 7, 60, "Ragnar"), Soldier("AADW", 1, 0, "Outro")), o.state.retinue)
        assertEquals(listOf(50, 1, 1), listOf(o.state.crowns, o.state.time, o.state.hero.wins))
        assertEquals(140, o.state.hero.xp)
        assertEquals(3, o.state.hero.level) // 140 de experiência passam dos 90 do nível 2
        assertEquals(2, o.levels)
        assertEquals(listOf(2), o.state.pack)
        assertEquals(listOf(0), o.state.blessings)
        assertEquals(-7, o.state.relation(13)) // -1 - 3 - 3
        assertEquals(15, o.state.relation(12))
        assertTrue("LOC_FAR" in o.state.known) // o episódio abriu o caminho
        assertEquals(listOf("ACT_SHOP", "ACT_ASK"), c.deeds(o.state).map { it.code })
        assertEquals("victory", o.state.journal.last().kind)
        assertEquals(1, c.promote(o.state, 0).let { it.retinue.size - o.state.retinue.size })
    }

    @Test
    fun lossesAndGivingUp() = temp { dir ->
        val c = game(dir)
        val start = c.begin("Ana", 0, Level.EASY, 7).copy(retinue = listOf(Soldier("AADW", 6, 0, "Ragnar")), bands = listOf(1))
        val plan = c.plan(start, c.deeds(start).first())!!
        val ini = IniFile(File(dir, "match.ini"))
        val s = c.fight(start, plan, listOf(0), emptyMap(), 1, ini)
        assertEquals(6, ini.string("p0.troops").split('|').size) // Ragnar e os cinco mercenários
        assertFalse(ini.bool("fog"))
        val r = IniFile(File(dir, "result.ini"))
        r.set("campaign", ini.string("campaign"))
        r.set("won", false)
        val o = c.finish(s, 1, r)!!
        assertEquals(listOf("Ragnar"), o.fallen.map { it.name })
        assertTrue(o.state.retinue.isEmpty() && o.state.bands.isEmpty() && o.state.pack.isEmpty())
        assertEquals(1, o.state.hero.losses)
        assertEquals(1, c.giveUp(s).state.retinue.size)
        assertNull(c.giveUp(s).state.pending)
    }

    /** Os itens em uso vão para a batalha nos espaços do motor; o que o herói achou lá volta para a campanha. */
    @Test
    fun gearGoesToBattleAndBack() = temp { dir ->
        val c = game(dir)
        val start = c.begin("Ana", 0, Level.NORMAL, 7).copy(worn = listOf(3, 2), pack = listOf(1), blessings = listOf(0), crowns = 10)
            .let { it.copy(hero = it.hero.copy(pack = Pack(potions = listOf(2, 1)))) }
        val ini = IniFile(File(dir, "match.ini"))
        val s = c.fight(start, c.plan(start, c.deeds(start).first())!!, emptyList(), emptyMap(), 1, ini)
        assertEquals("2,0,0,0,0,0,0,0,3,0,0", ini.string("hero.worn"))
        assertEquals(listOf("", "2,1"), listOf(ini.string("hero.bag"), ini.string("hero.potions")))
        // O motor soma os itens por conta própria: o bônus leva só as bênçãos.
        assertEquals(Gear.blessings(c.data, s).bonus.joinToString(","), ini.string("hero.bonus"))
        assertEquals(0, ini.string("hero.bonus").split(',')[Bonus.SPEED.ordinal].toInt())
        val file = File(dir, "1.ini")
        s.save(file)
        assertEquals(s, CampaignState.load(file))

        val r = IniFile(File(dir, "result.ini"))
        r.set("campaign", ini.string("campaign"))
        r.set("won", false)
        assertEquals(listOf(listOf(3, 2), listOf(1)), c.finish(s, 1, r)!!.state.let { listOf(it.worn, it.pack) }) // resultado antigo, sem itens
        // Trocou a espada pelo cajado, largou as botas e trouxe a espada, outro cajado e um item que não existe.
        r.set("hero.worn", "1,0,0,0,0,0,0,0,0,0,0")
        r.set("hero.bag", "0,2,1,99")
        r.set("hero.potions", "5,3")
        r.set("hero.skills", "1:7,2:2")
        r.set("hero.skillpoints", 3)
        val o = c.finish(s, 1, r)!!.state
        assertEquals(listOf(listOf(1), listOf(2)), listOf(o.worn, o.pack))
        assertEquals(s.crowns + 5, o.crowns) // o cajado repetido vale metade dos 10 dele
        assertEquals(listOf(listOf(5, 3), mapOf(1 to 7, 2 to 2), 3, "warrior"), listOf(o.hero.pack.potions, o.hero.skills, o.hero.skillPoints, o.hero.cls))
    }

    @Test
    fun ambushesAreFoughtOnTheRoad() = temp { dir ->
        val c = game(dir)
        val start = c.begin("Ana", 6, Level.NORMAL, 3) // os anões não gostam nem desgostam dos altos elfos: chance de 100%
        assertEquals(Attitude.NEUTRAL, attitude(start.relation(1)))
        val o = c.travel(start, "LOC_TOWN")
        val trap = assertNotNull(o.ambush)
        assertEquals(CampaignData.START, o.state.place)
        val plan = c.plan(o.state, o.deed!!, trap.seed)!!
        assertEquals("random:0,9,0,0,0,2,${trap.seed}", plan.file)
        val ini = IniFile(File(dir, "match.ini"))
        val s = c.fight(o.state, plan, emptyList(), emptyMap(), 2, ini, trap)
        assertEquals("march", IniFile(File(dir, "match.ini")).string("p1.mind").replace("still", "march"))
        val r = IniFile(File(dir, "result.ini"))
        r.set("campaign", ini.string("campaign"))
        r.set("won", true)
        val there = c.finish(s, 2, r)!!.state
        assertEquals("LOC_TOWN", there.place)
        assertEquals(5, there.time)
        assertEquals(1, c.variable(there, "ambush_done"))
        // A volta existe mesmo sem estar no arquivo da cidade, e a emboscada não se repete.
        val back = c.travel(there, CampaignData.START)
        assertNull(back.ambush)
        assertEquals(CampaignData.START, back.state.place)
        assertNull(c.travel(back.state, "LOC_TOWN").ambush)
        // Fugir da emboscada deixa no lugar de onde saiu.
        assertEquals(CampaignData.START, c.giveUp(s).state.place)
    }

    @Test
    fun shopsTavernsAndGear() = temp { dir ->
        val c = game(dir)
        var s = c.begin("Ana", 0, Level.NORMAL, 7).copy(crowns = 200, pack = listOf(2))
        val shop = c.data.deeds.getValue("ACT_SHOP")
        assertEquals(listOf(1 to 12, 3 to 60), c.goods(s, shop).map { it.first.id to it.second })
        s = c.buy(s, shop, 3)
        assertEquals(listOf(140, 2), listOf(s.crowns, s.pack.size))
        assertEquals(s, c.buy(s, shop, 3))
        s = c.wear(c.wear(s, 2), 3)
        val b = Gear.total(c.data, s)
        assertEquals(listOf(9, 2, 5, 20), listOf(Bonus.DAMAGE, Bonus.SPEED, Bonus.MORALE, Bonus.GUARD_FIRE).map { b.bonus[it.ordinal] })
        // Espada e cajado ocupam a mesma mão.
        s = c.wear(s.copy(pack = s.pack + 1), 1)
        assertEquals(listOf(3, 1), s.worn)
        s = c.sell(s, shop, 2)
        assertEquals(190, s.crowns)

        val tavern = c.data.deeds.getValue("ACT_TAVERN")
        assertEquals(listOf(1, 2), c.bands(s, tavern).map { it.id })
        s = c.hire(c.hire(s, tavern, 1), tavern, 2)
        assertEquals(listOf(1, 2), s.bands)
        assertEquals(80, s.crowns)
        val t = c.train(s, c.data.deeds.getValue("ACT_TRAIN"), 4)
        assertEquals(listOf(8, 40, 2), listOf(t.state.crowns, t.state.hero.xp, t.state.hero.level))
        assertEquals(s, c.train(s, c.data.deeds.getValue("ACT_TRAIN"), 5).state)
        assertEquals("Ragnar", c.enlist(s, c.data.deeds.getValue("ACT_HIRE")).state.retinue.single().name)
        val no = c.choose(s, c.data.deeds.getValue("ACT_ASK"), 0)
        assertEquals(-30, no.state.relation(1)) // 10 - 20 - 20
        assertNull(no.note)
        assertEquals("choice1", c.choose(s, c.data.deeds.getValue("ACT_ASK"), 1).state.journal.last().kind)
    }

    /** As que ficam abertas vêm marcadas no arquivo; as rodadas de um torneio voltam quando a última acaba. */
    @Test
    fun someBattlesComeBack() = temp { dir ->
        fun battle(code: String, mark: Int, rules: String) = "$code.act" to
            "<Action code=\"$code\" type=\"battle\" replayable=\"$mark\"><Name>$code</Name><Map code=\"MAP_FIGHT\"/><Conditions>$rules</Conditions></Action>"
        fun round(n: Int, next: Int) = battle("ACT_ROUND$n", 0, "<Condition type=\"check\" id=\"round\" action=\"eq\" value=\"$n\"/><Condition type=\"victory\" id=\"round\" action=\"assign\" value=\"$next\"/>")
        val town = files.getValue("LOC_Town.loc").replace("<Action code=\"ACT_Hire\"/>", "<Action code=\"ACT_Duel\"/>" + (0..2).joinToString("") { "<Action code=\"ACT_Round$it\"/>" })
            .replace("<Variables>", "<Variables><Variable index=\"1\" id=\"round\" value=\"0\"/>")
        val more = files + mapOf("LOC_Town.loc" to town, battle("ACT_DUEL", 1, ""), round(0, 1), round(1, 2), round(2, 0))
        val c = game(dir, more)
        val s = c.begin("Ana", 0, Level.NORMAL, 7)
        fun kind(place: String, code: String) = c.replay(place, c.data.deeds.getValue(code))
        assertEquals(listOf(Replay.ALWAYS, Replay.SERIES, Replay.SERIES, Replay.SERIES), listOf("ACT_DUEL", "ACT_ROUND0", "ACT_ROUND1", "ACT_ROUND2").map { kind("LOC_TOWN", it) })
        assertEquals(Replay.ONCE, kind(CampaignData.START, "ACT_FIGHT"))
        assertEquals(emptyList(), c.replays(s)) // a cidade ainda não foi vista
        assertEquals(listOf("LOC_TOWN" to "ACT_DUEL", "LOC_TOWN" to "ACT_ROUND0"), c.replays(s.copy(visited = s.visited + "LOC_TOWN")).map { (p, d) -> p.code to d.code })
    }

    /** As trapaças de fora da partida chegam ao save, às lojas, ao mapa e ao match.ini. */
    @Test
    fun cheats() = temp { dir ->
        val c = game(dir)
        var s = c.begin("Ana", 0, Level.NORMAL, 7)
        s = c.give(c.give(s, 3), 3)
        assertEquals(listOf(3), s.pack)
        assertEquals(s, c.give(s, 99)) // não existe
        val full = s.copy(pack = List(Campaign.PACK) { 1 })
        assertEquals(full, c.give(full, 2))
        s = c.wear(c.give(s, 2), 3)
        assertEquals(s, c.give(s, 3)) // já em uso
        assertEquals(listOf(listOf(2), emptyList()), c.take(s, 3).let { listOf(it.pack, it.worn) })

        s = c.regard(s, (0..15).toList(), Campaign.REGARD)
        assertTrue(s.relations.all { it == Campaign.REGARD && attitude(it) == Attitude.ALLY })
        assertNull(c.travel(s, "LOC_TOWN").ambush) // aliados não armam emboscada
        assertEquals(-Campaign.REGARD, c.regard(s, listOf(4), -500).relation(4))
        assertEquals(Campaign.REGARD, c.regard(s, listOf(4), -500).relation(5))

        val d = c.deeds(s).first()
        val before = c.plan(s, d)!!
        s = s.copy(army = 50, crowns = 700, hero = s.hero.copy(omni = true))
        val plan = c.plan(s, d)!!
        assertEquals(before.points + 50, plan.points)
        assertEquals(before.foes, plan.foes) // os adversários não ganham nada com isso
        val file = File(dir, "1.ini")
        s.save(file)
        assertEquals(s, CampaignState.load(file))
        val ini = IniFile(File(dir, "match.ini"))
        c.fight(s, plan, emptyList(), emptyMap(), 1, ini)
        assertEquals(listOf("1", "warrior", "H"), listOf("hero.omni", "hero.class", "hero.race").map(ini::string))
        val orc = c.reborn(s, 5)
        assertEquals(listOf(5, "O", "warrior"), listOf(orc.race, orc.hero.race, orc.hero.cls))
        assertEquals("${plan.points}", ini.string("p0.points"))

        // Onde o mapa não dá pontos, os da trapaça valem sozinhos; onde a história proíbe o exército, nem eles.
        val poor = Campaign(c.data.apply { maps["MAP_FIGHT"] = maps.getValue("MAP_FIGHT").copy(points = 0) }, Catalog(dir, emptyList(), listOf(GameMap("C_FIGHT.SCN", "C_Fight", 3, 64, 64, listOf(MapSeat(0), MapSeat(1)))), emptyList()))
        assertEquals(50 to true, poor.plan(s, d)!!.let { it.points to it.army })
        assertEquals(0 to false, poor.plan(s.copy(army = 0), d)!!.let { it.points to it.army })
    }

    @Test
    fun relationLimits() = temp { dir ->
        val c = game(dir)
        assertEquals(100, c.shifted(0, Shift(3, 100, 20, null, null)))
        assertEquals(14, c.shifted(0, Shift(3, 10, 14, null, null)))
        assertEquals(17, c.shifted(16, Shift(3, 1, 15, null, null)))
        assertEquals(-10, c.shifted(-4, Shift(3, -5, null, -10, null)))
    }

    /** Roda com -Detheria.game e -Detheria.catalog; sem uma cópia do jogo, fica de fora. */
    @Test
    fun theRealCampaignIsWhole() {
        val dir = System.getProperty("etheria.game")?.let(::File)
        val catalog = System.getProperty("etheria.catalog")?.let(::File)?.let(Catalog::load)
        assumeTrue(dir != null && dir.isDirectory && catalog != null)
        val data = CampaignData.load(dir!!)
        val c = Campaign(data, catalog!!)
        assertEquals(listOf(42, 182, 13, 121), listOf(data.places.size, data.deeds.size, data.ambushes.size, data.maps.size))
        assertEquals(listOf(225, 8, 15, 63), listOf(data.items.size, data.sets.size, data.blessings.size, data.bands.size))
        val bad = ArrayList<String>()
        for (p in data.places.values) {
            if (p.name.isEmpty() || p.owner !in 0..15) bad += "${p.code}: nome ou dono"
            p.roads.filter { it.to !in data.places }.forEach { bad += "${p.code}: estrada para ${it.to}" }
            p.deeds.filter { it !in data.deeds }.forEach { bad += "${p.code}: ação $it" }
            (p.entering + p.leaving).filter { it !in data.ambushes }.forEach { bad += "${p.code}: emboscada $it" }
            val known = data.globals.keys + p.variables.keys
            for (d in p.deeds.mapNotNull { data.deeds[it] } + (p.entering + p.leaving).mapNotNull { data.ambushes[it] })
                d.rules.filter { it.kind != "diplomacy" && it.id !in known }.forEach { bad += "${p.code}/${d.code}: variável ${it.id}" }
        }
        // O que o aplicativo diz sobre repetir batalhas: 26 ficam abertas, e o torneio de Bartonia recomeça.
        val kinds = data.places.values.flatMap { p -> p.deeds.mapNotNull { data.deeds[it] }.filter { it.kind == DeedKind.BATTLE }.map { c.replay(p.code, it) to it } }.groupBy({ it.first }, { it.second })
        assertEquals(listOf(26, 5, 78), Replay.entries.map { kinds[it]?.size })
        assertTrue(kinds.getValue(Replay.SERIES).all { it.code.startsWith("ACT_TOURNEY") })
        assertTrue(kinds.getValue(Replay.ALWAYS).all { d -> d.prizes.isNotEmpty() && d.prizes.all { it.kind == "crowns" || it.kind == "xp" } })
        for (d in data.deeds.values + data.ambushes.values) {
            if (d.name.isEmpty()) bad += "${d.code}: sem nome"
            d.prizes.filter { it.kind == "item" && it.amount !in data.items || it.kind == "bonus" && it.amount !in data.blessings || it.kind == "video" && data.episode(it.episode) == null }.forEach { bad += "${d.code}: prêmio $it" }
            d.recruit?.let { u ->
                if (catalog.unit(u.code) == null) bad += "${d.code}: tropa ${u.code}"
                if (u.nameSet >= 0 && data.name(u.nameSet, kotlin.random.Random(1)::nextInt) == null) bad += "${d.code}: nomes ${u.nameSet}"
            }
            d.offers.filter { !it.random }.forEach { o ->
                if (d.kind == DeedKind.ITEM && o.index !in data.items) bad += "${d.code}: item ${o.index}"
                if (d.kind == DeedKind.MERCENARY && data.bands[o.index]?.race != o.side && o.side >= 0) bad += "${d.code}: bando ${o.index} raça ${data.bands[o.index]?.race} e não ${o.side}"
            }
            if (d.kind == DeedKind.BATTLE) for (level in Level.campaign) {
                val s = c.begin("A", 0, level, 1)
                val plan = c.plan(s, d)
                if (plan == null || plan.foes.isEmpty()) bad += "${d.code}: sem plano (${d.map})"
            }
        }
        data.bands.values.forEach { b -> if (b.units.none { catalog.unit(it.code) != null }) bad += "bando ${b.id}: ninguém" }
        assertEquals(emptyList(), bad)
        println("ações por lugar: " + data.places.values.joinToString { "${it.name}=${it.deeds.size}" })
        println("nomes: " + (0..15).joinToString { "${data.name(it, kotlin.random.Random(it)::nextInt)}" })
    }

    /** Nenhuma frase da campanha pode aparecer em inglês para quem joga em português ou espanhol. */
    @Test
    fun theRealCampaignIsTranslated() {
        val dir = System.getProperty("etheria.game")?.let(::File)
        assumeTrue(dir != null && dir.isDirectory)
        val before = I18n.language
        try {
            I18n.language = Language.EN
            val d = CampaignData.load(dir!!)
            val all = d.places.values.flatMap { p -> p.description + p.name + p.roads.map { it.text } } +
                (d.deeds.values + d.ambushes.values).flatMap { a ->
                    listOf(a.name, a.help, a.heading, a.text) + a.prizes.flatMap { listOf(it.short, it.text) } + a.notes.flatMap { it.paragraphs } + a.options.map { it.second } +
                        a.prizes.filter { it.episode.isNotEmpty() }.flatMap { p -> d.episode(p.episode)?.lines.orEmpty().map { it.first } }
                } + d.items.values.flatMap { listOf(it.name, it.description) } + d.sets.map { it.name } + d.blessings.values.flatMap { listOf(it.name, it.description) } +
                d.bands.values.flatMap { b -> b.units.flatMap { listOf(it.name, it.text) } + b.name } + d.hints.flatMap { it.texts } + d.prologue.first + d.prologue.second +
                d.maps.values.flatMap { m -> m.sides.mapNotNull { it.hero?.name } } + d.episode("Intro")!!.lines.map { it.first } + d.history().flatMap { it.second + it.first }
            assertEquals(emptyList(), all.filter { it.any(Char::isLetter) && !GameText.knows(it) }.distinct())
        } finally {
            I18n.language = before
        }
    }

    /** Um jogador que sempre vence: a história tem de chegar ao fim e abrir o mapa inteiro. */
    @Test
    fun theRealCampaignCanBeFinished() {
        val dir = System.getProperty("etheria.game")?.let(::File)
        val catalog = System.getProperty("etheria.catalog")?.let(::File)?.let(Catalog::load)
        assumeTrue(dir != null && dir.isDirectory && catalog != null)
        val c = Campaign(CampaignData.load(dir!!), catalog!!)
        // Também com as amizades trocadas pelas trapaças: todos aliados ou todos inimigos desde o começo.
        for ((race, mood) in (0..15).map { it to null } + listOf(0 to 20, 0 to -20, 13 to 20, 13 to -20)) temp { t ->
            var s = c.begin("A", race, Level.HARD, 11 + race).let { if (mood == null) it else c.regard(it, (0..15).toList(), mood) }
            val done = HashSet<String>()
            var battles = 0
            fun win(o: CampaignState, deed: io.github.ald3b4r4n.etheria.core.campaign.Deed, trap: io.github.ald3b4r4n.etheria.core.campaign.Pending?): CampaignState {
                val ini = IniFile(File(t, "match.ini"))
                val plan = c.plan(o, deed, trap?.seed ?: 5)!!
                val f = c.fight(o, plan, c.usual(o, plan), emptyMap(), 1, ini, trap)
                val r = IniFile(File(t, "result.ini"))
                r.values.clear()
                r.set("campaign", ini.string("campaign"))
                r.set("won", true)
                r.set("retinue", ini.string("p0.troops"))
                battles++
                val after = c.finish(f, 1, r)!!.state
                // A etiqueta tem de ser verdade: só a que fica sempre aberta continua lá depois da vitória.
                if (trap == null) assertEquals(c.replay(o.place, deed) == Replay.ALWAYS, c.deeds(after, o.place).any { it.code == deed.code }, deed.code)
                return after
            }
            var steps = 0
            // Uma conversa pode ser repetida enquanto mudar a amizade de alguém.
            fun mark(d: io.github.ald3b4r4n.etheria.core.campaign.Deed) = if (d.kind == DeedKind.CHOICE) d.code + s.relations else d.code
            fun todo(place: String) = c.deeds(s, place).firstOrNull { (it.kind == DeedKind.BATTLE || it.kind == DeedKind.CHOICE) && mark(it) !in done }
            while (steps++ < 2000 && c.variable(s, "global_episode") < 8) {
                val next = todo(s.place)
                if (next != null) {
                    done += mark(next)
                    s = if (next.kind == DeedKind.BATTLE) win(s, next, null) else c.choose(s, next, 1).state
                    continue
                }
                // Ao lugar mais perto com algo a fazer, ou que ainda não foi visto.
                val from = HashMap<String, String?>().apply { put(s.place, null) }
                val queue = ArrayDeque(listOf(s.place))
                var goal: String? = null
                while (goal == null && queue.isNotEmpty()) {
                    val at = queue.removeFirst()
                    for (r in c.data.roads(at)) if (r.to in s.known && c.open(s, r.to) && r.to !in from) {
                        from[r.to] = at
                        queue += r.to
                        if (goal == null && (r.to !in s.visited || todo(r.to) != null)) goal = r.to
                    }
                }
                var step = goal ?: break
                while (from[step] != s.place) step = from.getValue(step)!!
                val o = c.travel(s, step)
                s = if (o.ambush != null) win(o.state, o.deed!!, o.ambush) else o.state
            }
            println("raça $race${mood?.let { " com $it" }.orEmpty()}: episódio ${c.variable(s, "global_episode")}, $battles batalhas, ano ${s.year} dia ${s.day}, ${s.visited.size} lugares visitados e ${s.known.size} conhecidos, nível ${s.hero.level}, ${s.crowns} coroas, ${s.blessings.size} bênçãos, ${s.pack.size} itens")
            assertEquals(8, c.variable(s, "global_episode"), "raça $race, amizade $mood")
        }
    }
}
