package io.github.ald3b4r4n.etheria.core.campaign

import io.github.ald3b4r4n.etheria.core.gameText
import java.io.File
import java.io.IOException

/** Uma condição (`check`, `diplomacy`) ou o que muda ao vencer ou perder (`victory`, `defeat`). */
data class Rule(val kind: String, val id: String, val op: String, val value: Int, val side: Int)

/** Recompensa: coroas, experiência, item, bênção ou o episódio que a vitória revela. */
data class Prize(val kind: String, val amount: Int, val short: String, val text: String, val episode: String)

/** Mudança na relação com uma raça; [choice] só vale para as escolhas. */
data class Shift(val side: Int, val by: Int, val max: Int?, val min: Int?, val choice: Int?)

data class Note(val kind: String, val important: Boolean, val paragraphs: List<String>)

data class Road(val to: String, val days: Int, val sea: Boolean, val text: String)

data class Place(
    val code: String, val name: String, val description: List<String>, val owner: Int,
    val x: Int, val y: Int, val textX: Int, val textY: Int,
    val deeds: List<String>, val variables: Map<String, Int>, val roads: List<Road>,
    val entering: List<String>, val leaving: List<String>, val rules: List<Rule>,
)

enum class DeedKind { MESSAGE, BATTLE, MERCENARY, RETINUE, ITEM, CHOICE, XP }

data class Recruit(val code: String, val level: Int, val name: String, val nameSet: Int)
data class Offer(val random: Boolean, val side: Int, val index: Int, val min: Int, val max: Int, val chance: Int)

/** Uma ação de um lugar, ou uma emboscada na estrada. */
data class Deed(
    val code: String, val kind: DeedKind, val name: String, val help: String, val heading: String, val text: String, val replayable: Boolean,
    val entry: Int, val prizes: List<Prize>, val shifts: List<Shift>, val notes: List<Note>, val rules: List<Rule>,
    val map: String, val options: List<Pair<Int, String>>, val recruit: Recruit?, val cost: Int, val image: Int,
    val sellRate: Int, val buyRate: Int, val offers: List<Offer>,
    /** Só nas emboscadas: a chance (%) por relação com o dono do lugar, de aliado a inimigo. */
    val chances: List<Int>,
)

data class MapHero(val level: Int?, val relative: Int?, val name: String)
data class MapSide(
    val id: Int, val race: Int?, val resources: Int?, val team: Int?, val ai: Int?, val relativeAi: Int?,
    val noHero: Boolean, val noRetinue: Boolean, val hero: MapHero?,
)

data class BattleMap(
    val code: String, val file: String, val size: Int, val terrain: Int, val temples: Int, val animals: Int, val resources: Int,
    val victory: String, val points: Int, val hidden: Boolean, val fog: Boolean, val castles: Boolean, val sides: List<MapSide>,
) {
    val random get() = file.equals("random", ignoreCase = true)
}

data class Power(val kind: String, val data: Int, val level: Int, val chance: Int)
data class Item(val id: Int, val name: String, val description: String, val row: Int, val column: Int, val value: Int, val quality: Int, val rarity: Int, val powers: List<Power>)
data class ItemSet(val name: String, val items: List<Int>, val powers: List<Power>)
data class Blessing(val index: Int, val name: String, val description: String, val power: Power)
data class BandUnit(val code: String, val number: Int, val level: Int, val name: String, val text: String)
data class Band(val id: Int, val name: String, val cost: Int, val rarity: Int, val race: Int, val quality: Int, val units: List<BandUnit>)
data class Hint(val texts: List<String>, val rules: List<Rule>)

/** Cena de texto com narração: cada trecho e quantos milissegundos ele fica. */
data class Episode(val voice: File?, val delay: Int, val lines: List<Pair<String, Int>>)

/** A campanha como está na cópia do jogador. Nada disto acompanha o Etheria. */
class CampaignData private constructor(private val dir: File) {
    val places = LinkedHashMap<String, Place>()
    val deeds = HashMap<String, Deed>()
    val ambushes = HashMap<String, Deed>()
    val maps = HashMap<String, BattleMap>()
    val globals = LinkedHashMap<String, Int>()
    val items = LinkedHashMap<Int, Item>()
    val sets = ArrayList<ItemSet>()
    val blessings = LinkedHashMap<Int, Blessing>()
    val bands = LinkedHashMap<Int, Band>()
    val hints = ArrayList<Hint>()

    /** Arquivos com os objetivos das batalhas ("c_x.txt"), em minúsculas. */
    val briefings = HashSet<String>()
    var prologue: Pair<String, List<String>> = "" to emptyList()
        private set
    private val roads = HashMap<String, List<Road>>()

    /** O nome da batalha de cada cenário ("c_x", em minúsculas), para a lista de mapas da escaramuça. */
    val battleNames: Map<String, String> by lazy {
        (ambushes.values + deeds.values.sortedByDescending { it.code }).mapNotNull { d -> maps[d.map]?.takeIf { !it.random }?.let { it.file.lowercase() to d.name } }.toMap()
    }

    fun deed(code: String): Deed? = deeds[code] ?: ambushes[code]

    /** As estradas de um lugar, nos dois sentidos: muitas só aparecem no arquivo de uma das pontas. */
    fun roads(place: String): List<Road> = roads.getOrPut(place) {
        val own = places[place]?.roads.orEmpty().filter { it.to in places }
        own + places.values.filter { p -> p.code != place && own.none { it.to == p.code } }
            .mapNotNull { p -> p.roads.firstOrNull { it.to == place }?.let { Road(p.code, it.days, it.sea, "") } }
    }

    fun episode(name: String): Episode? = episode(dir, name)

    /** Os verbetes da história de Etheria (History.xml): título e parágrafos. */
    fun history(): List<Pair<String, List<String>>> =
        find(dir, "English/History.xml")?.let { LooseXml.parse(it.readText(GAME_TEXT)).all("Entry") }.orEmpty()
            .map { e -> e.textOf("Title") to e.all("Paragraph").map { it.text }.filter { it.isNotEmpty() } }.filter { it.first.isNotEmpty() && it.second.isNotEmpty() }

    /** Um nome sorteado das regras de nomes do jogo (NamingSets/, na ordem do programa original). */
    fun name(set: Int, pick: (Int) -> Int): String? {
        val file = find(dir, "NamingSets/${NAMES.getOrNull(set) ?: return null}.nam") ?: return null
        val lists = HashMap<String, ArrayList<String>>()
        var now = ""
        file.readLines(GAME_TEXT).forEach { raw ->
            val line = raw.trimEnd('\r', '\n')
            val head = line.trim()
            // "[RULES]" abre uma lista; "[TITLE] [SYL1]" já é uma regra.
            if (head.startsWith("[") && head.indexOf(']') == head.length - 1) now = head else if (head.isNotEmpty() && !head.startsWith("//")) lists.getOrPut(now) { ArrayList() } += line
        }
        val rules = lists["[RULES]"]?.mapNotNull { r -> r.trim().split(Regex("\\s+"), 2).takeIf { it.size == 2 }?.let { (it[0].toIntOrNull() ?: 100) to it[1] } }.orEmpty()
        if (rules.isEmpty()) return null
        val roll = pick(100) + 1
        val rule = (rules.firstOrNull { roll <= it.first } ?: rules.last()).second
        return Regex("\\[[^]]+]").findAll(rule).joinToString("") { m -> lists[m.value]?.let { it[pick(it.size)].trim('\t') }.orEmpty() }.trim().ifEmpty { null }
    }

    companion object {
        const val START = "LOC_SUNDEREDISLE"
        private val NAMES = listOf(
            "Standard", "GenericEvil", "KnightlyMale", "KnightlyFemale", "HumanMale", "HumanFemale", "ElvenMale", "ElvenFemale", "DwarvenMale", "DwarvenFemale",
            "WizardMale", "WizardFemale", "BarbarianMale", "BarbarianFemale", "Draconic", "Fey",
        )
        private val QUALITY = listOf("cursed", "minor", "lesser", "greater", "artifact", "set")

        /** A cena [name] desta cópia do jogo ("Intro", "Episode1"…): as falas com seus tempos e a narração. */
        fun episode(dir: File, name: String): Episode? {
            val file = find(dir, "English/Campaign/${name.substringBeforeLast('.')}.xml") ?: return null
            val scene = LooseXml.parse(file.readText(GAME_TEXT)).first("CutScene") ?: return null
            val lines = scene.all("Text").map { it.text to it.int("time", 4000) }.filter { it.first.isNotEmpty() }
            return if (lines.isEmpty()) null else Episode(find(dir, scene.string("voice")), scene.int("voicedelay"), lines)
        }

        /** O arquivo, sem depender de maiúsculas (a cópia pode ter vindo de qualquer lugar). */
        internal fun find(dir: File, path: String): File? = path.replace('\\', '/').split('/').filter { it.isNotEmpty() }.fold(dir as File?) { at, part ->
            at?.let { d -> File(d, part).takeIf { it.exists() } ?: d.listFiles().orEmpty().firstOrNull { it.name.equals(part, ignoreCase = true) } }
        }

        fun load(game: File): CampaignData {
            val file = find(game, "English/Campaign.xcr") ?: throw IOException("English/Campaign.xcr")
            val data = CampaignData(game)
            val xcr = Xcr(file)
            for (n in xcr.names) when (n.substringAfterLast('.').lowercase()) {
                "loc" -> xcr.parse(n)?.first("Location")?.let(::place)?.let { data.places[it.code] = it }
                "act" -> xcr.parse(n)?.first("Action")?.let { deed(it, false) }?.let { data.deeds[it.code] = it }
                "amb" -> xcr.parse(n)?.first("Ambush")?.let { deed(it, true) }?.let { data.ambushes[it.code] = it }
                "map" -> xcr.parse(n)?.first("Map")?.let(::map)?.let { data.maps[it.code] = it }
                "txt" -> data.briefings += n.lowercase()
            }
            xcr.parse("Global.var")?.all("Variable")?.forEach { data.globals[it.string("id").lowercase()] = it.int("value") }
            xcr.parse("Global.hnt")?.all("Hint")?.forEach { h -> data.hints += Hint(h.all("Text").map { it.text }, rules(h)) }
            xcr.parse("Global.bon")?.all("Bonus")?.forEach { b ->
                val d = b.first("Data") ?: return@forEach
                data.blessings[b.int("index")] = Blessing(b.int("index"), b.textOf("Name"), b.textOf("Description"), power(d))
            }
            find(game, "English/Items.xcr")?.let(::Xcr)?.parse("Items.xml")?.let { x ->
                x.all("Set").forEach { s -> data.sets += ItemSet(s.textOf("Name"), s.all("Item").map { it.int("id") }, s.all("Power").map(::power)) }
                x.all("Item").filter { it.first("Name") != null }.forEach { i ->
                    val image = i.first("Image")
                    val d = i.first("Data")
                    data.items[i.int("id")] = Item(
                        i.int("id"), i.textOf("Name"), i.textOf("Description"), image?.int("iconrow") ?: 10, image?.int("iconcol") ?: 0,
                        d?.int("value") ?: 0, QUALITY.indexOf(d?.string("level")).coerceAtLeast(0), d?.int("rarity") ?: 1, i.all("Power").map(::power),
                    )
                }
            }
            find(game, "English/Mercenaries.xcr")?.let(::Xcr)?.parse("Mercenaries.xml")?.all("Mercenary")?.forEach { m ->
                data.bands[m.int("id")] = Band(m.int("id"), m.textOf("Name"), m.int("cost"), m.int("rarity", 1), m.int("race"), m.int("quality"),
                    m.all("Unit").map { BandUnit(it.string("id").uppercase(), it.int("number", 1), it.int("level"), gameText(it.string("name")), it.text) })
            }
            find(game, "English/Journal.xml")?.let { LooseXml.parse(it.readText(GAME_TEXT)).first("Entry") }?.let { e ->
                data.prologue = e.textOf("Heading") to e.all("Paragraph").map { it.text }
            }
            if (START !in data.places || data.maps.isEmpty()) throw IOException("${file.name}: $START")
            return data
        }

        private fun Xcr.parse(name: String): Node? = text(name)?.let(LooseXml::parse)

        private fun power(n: Node) = Power(n.string("type").lowercase(), n.int("data"), n.int("level", 1), n.int("chance"))

        private fun rules(n: Node) = n.all("Condition").map { Rule(it.string("type").lowercase(), it.string("id").lowercase(), it.string("action").lowercase(), if (it.has("rating")) it.int("rating") else it.int("value"), it.int("side", -1)) }

        /**
         * Duas batalhas das Terras Devastadas trazem "victory" onde o sentido é "check": o episódio exigido.
         * Lido ao pé da letra, vencer fora de ordem voltava a história a um ponto sem saída.
         */
        private fun mended(all: List<Rule>) = all.mapIndexed { i, r ->
            if (r.kind == "victory" && r.op != "add" && all.drop(i + 1).any { it.kind == "victory" && it.id == r.id }) r.copy(kind = "check", op = "eq") else r
        }

        private fun place(n: Node): Place {
            val at = n.first("Position")
            val label = n.first("Text") ?: at
            return Place(
                n.string("code").uppercase(), n.textOf("Name"), n.first("Description")?.all("Paragraph")?.map { it.text }.orEmpty(), n.first("Diplomacy")?.int("owner") ?: 0,
                at?.int("x") ?: 0, at?.int("y") ?: 0, label?.int("x") ?: 0, label?.int("y") ?: 0,
                n.all("Action").map { it.string("code").uppercase() }, n.all("Variable").associate { it.string("id").lowercase() to it.int("value") },
                n.all("Link").map { Road(it.string("code").uppercase(), it.int("traveltime", 1), it.string("type").equals("Sea", true), it.text) },
                n.all("Ambush").filter { it.string("type") == "enter" }.map { it.string("code").uppercase() },
                n.all("Ambush").filter { it.string("type") == "leave" }.map { it.string("code").uppercase() },
                rules(n),
            )
        }

        private fun deed(n: Node, ambush: Boolean): Deed? {
            val kind = if (ambush) DeedKind.BATTLE else DeedKind.entries.firstOrNull { it.name.equals(n.string("type"), true) } ?: return null
            val unit = n.first("Unit")
            val goods = n.all("Item") + n.all("Mercenary")
            val chances = n.first("Chances")
            return Deed(
                n.string("code").uppercase(), kind, n.textOf("Name"), n.textOf("Help"), n.textOf("Heading"), n.textOf("Description").ifEmpty { n.textOf("Message") }, n.int("replayable") == 1,
                n.first("Cost")?.int("data") ?: 0,
                n.all("Reward").map { r -> Prize(r.string("type").lowercase(), r.int("data"), gameText(r.string("shorttext")), r.text, if (r.string("type").equals("video", true)) r.string("data") else "") } +
                    n.all("Video").map { Prize("video", 0, "", "", it.string("data")) },
                n.all("Diplomacy").map { d -> Shift(d.int("side"), d.int("modification"), if (d.has("max")) d.int("max") else null, if (d.has("min")) d.int("min") else null, if (d.has("choice")) d.int("choice") else null) },
                n.all("Journal").map { j -> Note(if (j.has("choice")) "choice${j.int("choice")}" else j.string("type").lowercase(), j.string("important").equals("yes", true), j.all("Paragraph").map { it.text }) },
                mended(rules(n)), n.first("Map")?.string("code")?.uppercase().orEmpty(), n.all("Option").map { it.int("choice") to it.text },
                unit?.let { Recruit(it.string("code").uppercase(), it.int("level", 1), it.text, if (it.string("name") == "random") it.int("nameset") else -1) },
                n.first("Data")?.int("cost") ?: 0, n.first("Data")?.int("image") ?: 0, n.first("Sell")?.int("price") ?: 0, n.first("Items")?.int("price") ?: 100,
                goods.map { Offer(it.string("type") != "fixed", it.int("side", -1), it.int("index"), it.int("minquality"), it.int("maxquality"), it.int("chance", 100)) },
                chances?.let { listOf(it.int("ally"), it.int("friend"), it.int("neutral"), it.int("enemy")) }.orEmpty(),
            )
        }

        private fun map(n: Node): BattleMap {
            val r = n.first("RandomData")
            val b = n.first("Battle")
            val heroes = n.all("Hero").associateBy({ it.int("id") }) { MapHero(if (it.has("level")) it.int("level") else null, if (it.has("relativelevel")) it.int("relativelevel") else null, it.text) }
            fun Node.maybe(key: String) = if (has(key)) int(key) else null
            return BattleMap(
                n.string("code").uppercase(), n.first("Name")?.string("file").orEmpty(), r?.int("size") ?: 1, r?.int("terrain") ?: 0, r?.int("temples") ?: 0, r?.int("animals") ?: 0, r?.int("resources") ?: 1,
                b?.string("victory").orEmpty().ifEmpty { "standard" }, b?.int("points") ?: 0, b?.int("hidden") == 1, b?.int("fog") == 1, b?.int("level", 5) != 0,
                n.all("Side").map { s -> MapSide(s.int("id"), s.maybe("race"), s.maybe("resources"), s.maybe("team"), s.maybe("ai"), s.maybe("relativeai"), s.int("nohero") == 1, s.int("noretinue") == 1, heroes[s.int("id")]) },
            )
        }
    }
}
