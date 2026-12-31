package io.github.ald3b4r4n.etheria.core

import java.io.File
import java.io.IOException
import java.io.InputStream
import java.util.Locale
import java.util.Properties
import java.util.zip.ZipInputStream
import kotlin.random.Random

object Format {
    fun bytes(n: Long): String = when {
        n >= 1L shl 30 -> String.format(Locale.getDefault(), "%.2f GB", n / 1073741824.0)
        n >= 1L shl 20 -> String.format(Locale.getDefault(), "%.0f MB", n / 1048576.0)
        else -> String.format(Locale.getDefault(), "%.0f KB", n / 1024.0)
    }

    fun percent(p: Float): String = "${(p * 100).toInt()}%"
}

/** O que o motor precisa da pasta do jogo instalado. */
object GameFolder {
    private val required = listOf("assets", "english", "scenario")
    private val skippedFolders = setOf("video", "__redist", "directx", "redist", "customai", "customunitai")
    private val skippedFiles = setOf("exe", "dll", "asi", "m3d", "flt", "bik", "pdf", "msi", "lnk", "url", "ico", "tmp", "bin")

    /** Vale a pena copiar? Vídeos e programas do Windows ficam de fora. */
    fun wanted(path: String): Boolean {
        val parts = path.replace('\\', '/').lowercase().split('/').filter { it.isNotEmpty() }
        if (parts.isEmpty() || parts.any { it == ".." }) return false
        if (parts.dropLast(1).any { it in skippedFolders }) return false
        return parts.last().substringAfterLast('.', "") !in skippedFiles
    }

    fun missing(dir: File): List<String> {
        val names = dir.listFiles().orEmpty().filter { it.isDirectory }.map { it.name.lowercase() }
        return required.filter { it !in names }
    }

    fun isGame(dir: File) = missing(dir).isEmpty()

    /** A pasta do jogo dentro da escolhida, até dois níveis abaixo (quem escolhe a pasta de cima também acerta). */
    fun find(dir: File, depth: Int = 2): File? {
        if (isGame(dir)) return dir
        if (depth == 0) return null
        return dir.listFiles().orEmpty().filter { it.isDirectory }.firstNotNullOfOrNull { find(it, depth - 1) }
    }

    /** A música da abertura; nula se a pasta Music não veio na cópia. */
    fun theme(game: File): File? = game.listFiles().orEmpty().filter { it.isDirectory && it.name.equals("Music", true) }
        .firstNotNullOfOrNull { dir -> dir.listFiles().orEmpty().firstOrNull { it.name.equals("WBC3_Theme.mp3", true) } }

    fun size(dir: File): Long = dir.walkTopDown().filter { it.isFile }.sumOf { it.length() }

    /** O prefixo que leva à pasta do jogo numa lista de caminhos ("Jogo/Assets/x.xcr" -> "Jogo/"). */
    fun prefixOf(paths: Collection<String>): String? {
        val clean = paths.map { it.replace('\\', '/') }
        val candidates = clean.mapNotNull { p ->
            val i = "/${p.lowercase()}".indexOf("/assets/")
            if (i < 0) null else p.substring(0, i)
        }.toSet()
        return candidates.sortedBy { it.length }.firstOrNull { prefix ->
            required.all { need -> clean.any { it.startsWith(prefix) && it.substring(prefix.length).lowercase().startsWith("$need/") } }
        }
    }

    /** Extrai de um .zip o que interessa. [total] é o tamanho do zip, para o progresso. */
    fun extractZip(input: InputStream, target: File, total: Long, cancelled: () -> Boolean, progress: (Float, String) -> Unit) {
        val counting = CountingStream(input)
        val root = target.canonicalPath + File.separator
        val temp = File(target, ".zip").apply { mkdirs() }
        ZipInputStream(counting).use { zip ->
            val buffer = ByteArray(256 * 1024)
            while (true) {
                val e = zip.nextEntry ?: break
                if (cancelled()) throw InterruptedException()
                if (e.isDirectory || !wanted(e.name)) continue
                val out = File(temp, e.name.replace('\\', '/'))
                if (!out.canonicalPath.startsWith(root)) throw IOException("Caminho inválido no zip: ${e.name}")
                out.parentFile?.mkdirs()
                out.outputStream().use { o ->
                    while (true) {
                        val n = zip.read(buffer)
                        if (n < 0) break
                        o.write(buffer, 0, n)
                        if (cancelled()) throw InterruptedException()
                    }
                }
                progress(if (total > 0) (counting.count.toFloat() / total).coerceIn(0f, 1f) else 0f, e.name.substringAfterLast('/'))
            }
        }
        val game = find(temp, 3) ?: throw IOException(notTheGame())
        game.listFiles().orEmpty().forEach { f ->
            val to = File(target, f.name)
            to.deleteRecursively()
            if (!f.renameTo(to)) f.copyRecursively(to, overwrite = true)
        }
        temp.deleteRecursively()
    }

    fun notTheGame() = tr(
        "Esta não parece ser a pasta do jogo instalado: ela precisa ter Assets, English e Scenario.",
        "Esta no parece ser la carpeta del juego instalado: debe tener Assets, English y Scenario.",
        "This doesn't look like the installed game folder: it must contain Assets, English and Scenario.",
    )

    private class CountingStream(private val inner: InputStream) : InputStream() {
        var count = 0L
        override fun read(): Int = inner.read().also { if (it >= 0) count++ }
        override fun read(b: ByteArray, off: Int, len: Int): Int = inner.read(b, off, len).also { if (it > 0) count += it }
        override fun close() = inner.close()
    }
}

/** Arquivo "chave=valor", o mesmo formato que o motor lê. */
class IniFile(val file: File) {
    val values: MutableMap<String, String> = sortedMapOf()

    init {
        reload()
    }

    fun reload() {
        values.clear()
        if (!file.isFile) return
        file.readLines().forEach { line ->
            val i = line.indexOf('=')
            if (i > 0 && !line.startsWith("#") && !line.startsWith(";")) values[line.substring(0, i).trim()] = line.substring(i + 1).trim()
        }
    }

    fun string(key: String, default: String = "") = values[key] ?: default
    fun int(key: String, default: Int = 0) = values[key]?.toFloatOrNull()?.toInt() ?: default
    fun float(key: String, default: Float = 0f) = values[key]?.toFloatOrNull() ?: default
    fun bool(key: String, default: Boolean = false) = values[key]?.let { it != "0" && it.isNotEmpty() } ?: default

    fun set(key: String, value: Any) {
        // Uma linha por valor: quebras de linha viram espaço.
        values[key] = when (value) {
            is Boolean -> if (value) "1" else "0"
            is Float -> String.format(Locale.ROOT, "%.3f", value)
            else -> value.toString().replace(Regex("[\\r\\n]+"), " ")
        }
    }

    fun save() {
        file.parentFile?.mkdirs()
        val temp = File(file.path + ".tmp")
        temp.writeText(values.entries.joinToString("\n", postfix = "\n") { "${it.key}=${it.value}" })
        if (!temp.renameTo(file)) {
            file.delete()
            if (!temp.renameTo(file)) throw IOException("Não foi possível gravar ${file.name}")
        }
    }
}

data class Race(val id: String, val name: String, val hero: String, val units: List<String>) {
    val title: String get() = raceTitle(id, name)
}

/** Nome da raça no idioma atual; as criadas por mods ficam com o nome que têm. */
fun raceTitle(id: String, name: String): String = when (id) {
    "H" -> tr("Cavaleiros", "Caballeros", "Knights")
    "D" -> tr("Anões", "Enanos", "Dwarves")
    "U" -> tr("Mortos-vivos", "No muertos", "Undead")
    "B" -> tr("Bárbaros", "Bárbaros", "Barbarians")
    "M" -> tr("Minotauros", "Minotauros", "Minotaurs")
    "O" -> tr("Orcs", "Orcos", "Orcs")
    "E" -> tr("Altos Elfos", "Altos Elfos", "High Elves")
    "W" -> tr("Elfos da Floresta", "Elfos del Bosque", "Wood Elves")
    "K" -> tr("Elfos Negros", "Elfos Oscuros", "Dark Elves")
    "F" -> tr("Fadas", "Hadas", "Fey")
    "A" -> tr("Anões Negros", "Enanos Oscuros", "Dark Dwarves")
    "V" -> tr("Demônios", "Demonios", "Daemons")
    "P" -> tr("Império", "El Imperio", "The Empire")
    "L" -> "Ssrathi"
    "R" -> tr("Enxame", "El Enjambre", "The Swarm")
    "G" -> tr("Senhores da Peste", "Señores de la Plaga", "Plaguelords")
    "X" -> if (name == "Demon Hunters") tr("Caçadores de Demônios", "Cazadores de Demonios", name) else name
    else -> name
}

/** O que o cenário da campanha manda para um lado; a escaramuça ignora. */
data class MapSeat(
    val id: Int, val race: Int = 16, val team: Int = 0, val resources: Int = 2, val ai: Int = 2,
    val noHero: Boolean = false, val noRetinue: Boolean = false,
)

/** Uma tropa das regras do jogo: [races] são as que podem levá-la no exército da campanha, e [points], quanto ela custa ali. */
data class GameUnit(val code: String, val name: String, val races: Set<Int>, val points: Int)

data class GameMap(val file: String, val name: String, val players: Int, val width: Int, val height: Int, val seats: List<MapSeat> = emptyList()) {
    /** Os cenários da campanha ("C_...") servem para batalhas, mas ficam depois dos mapas próprios para isso. */
    val campaign get() = name.startsWith("C_")

    /** O nome no idioma atual; [battles] dá o das batalhas da campanha ([CampaignData.battleNames]). */
    fun title(battles: Map<String, String> = emptyMap()): String =
        if (campaign) battles[file.substringBeforeLast('.').lowercase()] ?: name.removePrefix("C_").replace(Regex("(?<=[a-z])(?=[A-Z0-9])"), " ") else gameName(name)
}

/** O que o motor encontrou na cópia do jogador: mapas, raças e imagens. */
data class Catalog(val dir: File, val races: List<Race>, val maps: List<GameMap>, val units: List<GameUnit> = emptyList()) {
    private val byCode = units.associateBy { it.code }

    fun mapImage(m: GameMap) = File(dir, "maps/${m.file}.png")
    fun raceImage(id: String) = File(dir, "races/$id.png")
    fun keepImage(id: String) = File(dir, "races/${id}_keep.png")
    fun unitImage(code: String) = File(dir, "units/$code.png")
    fun art(name: String) = File(dir, "art/$name.png")
    fun campaignArt(name: String) = File(dir, "campaign/$name.png")
    fun portrait(n: Int) = File(dir, "portraits/${"$n".padStart(2, '0')}.png")
    fun sound(name: String) = File(dir, "sounds/$name.wav")

    /** O herói da raça andando: 8 passos por 8 direções, com os pés a 85% da altura. Sem a versão pedida, serve a outra. */
    fun walk(id: String, remade: Boolean): File? = listOf("campaign/walk_${id}_new.png", "campaign/walk_$id.png").let { if (remade) it else it.reversed() }.map { File(dir, it) }.firstOrNull { it.isFile }

    /** Os retratos de herói que o jogo traz, pelo número. */
    val portraits: List<Int> by lazy { File(dir, "portraits").list().orEmpty().mapNotNull { it.removeSuffix(".png").toIntOrNull() }.sorted() }
    fun unit(code: String) = byCode[code]
    fun race(id: String) = races.firstOrNull { it.id == id }
    fun map(file: String) = maps.firstOrNull { it.file.equals(file, ignoreCase = true) }

    companion object {
        fun load(dir: File): Catalog? {
            val file = File(dir, "catalog.json").takeIf { it.isFile } ?: return null
            val json = file.readText()
            val races = Json.objects(Json.array(json, "races") ?: return null).mapNotNull { o ->
                Race(Json.string(o, "id") ?: return@mapNotNull null, Json.string(o, "name").orEmpty(), Json.string(o, "hero").orEmpty(), Json.strings(Json.array(o, "units").orEmpty()))
            }
            val maps = Json.objects(Json.array(json, "maps") ?: return null).mapNotNull { o ->
                GameMap(
                    Json.string(o, "file") ?: return@mapNotNull null, Json.string(o, "name").orEmpty(),
                    Json.long(o, "players")?.toInt() ?: 2, Json.long(o, "w")?.toInt() ?: 0, Json.long(o, "h")?.toInt() ?: 0,
                    Json.string(o, "seats").orEmpty().split('|').mapNotNull { seat ->
                        val f = seat.split(',').mapNotNull { it.toIntOrNull() }
                        if (f.size == 7) MapSeat(f[0], f[1], f[2], f[3], f[4], f[5] != 0, f[6] != 0) else null
                    },
                )
            }.sortedWith(compareBy({ it.campaign }, { it.players }, { it.name }))
            val units = Json.objects(Json.array(json, "army").orEmpty()).mapNotNull { o ->
                GameUnit(Json.string(o, "code") ?: return@mapNotNull null, Json.string(o, "name").orEmpty(), Json.string(o, "races").orEmpty().split(',').mapNotNull { it.toIntOrNull() }.toSet(), Json.long(o, "points")?.toInt() ?: 1)
            }
            return if (races.isEmpty() || maps.isEmpty()) null else Catalog(dir, races, maps, units)
        }
    }
}

enum class Level(private val pt: String, private val es: String, private val en: String) {
    EASY("Fácil", "Fácil", "Easy"),
    NORMAL("Normal", "Normal", "Normal"),
    HARD("Difícil", "Difícil", "Hard"),
    BRUTAL("Brutal", "Brutal", "Brutal");

    val label: String get() = tr(pt, es, en)
}

/** Um lugar na partida; o primeiro é sempre o jogador. Raça vazia = sorteada. */
data class Seat(val race: String = "", val team: Int = 0, val color: Int = 0, val level: Level = Level.NORMAL, val open: Boolean = true)

data class Battle(
    val map: String = "",
    val seats: List<Seat> = List(8) { Seat(race = if (it == 0) "H" else "", team = it, color = it, open = it < 2) },
    val resources: Int = 500,
    val heroes: Boolean = true,
    val explored: Boolean = false,
) {
    /** Só os lugares que cabem no mapa, com pelo menos um adversário. */
    fun fit(players: Int): Battle {
        val limited = seats.mapIndexed { i, s -> if (i >= players && s.open) s.copy(open = false) else s }
        return copy(seats = if (limited.count { it.open } < 2) limited.mapIndexed { i, s -> if (i < 2) s.copy(open = true) else s } else limited)
    }

    val valid: Boolean get() = map.isNotEmpty() && seats.first().open && seats.filter { it.open }.map { it.team }.distinct().size > 1

    fun write(ini: IniFile, catalog: Catalog, random: Random = Random.Default, title: String = "") {
        ini.values.clear()
        ini.set("map", map)
        if (title.isNotEmpty()) ini.set("title", title)
        ini.set("resources", resources)
        ini.set("heroes", heroes)
        ini.set("explored", explored)
        ini.set("seed", random.nextInt(1, Int.MAX_VALUE / 2))
        val names = HashMap<String, Int>()
        seats.forEachIndexed { i, s ->
            if (!s.open) return@forEachIndexed
            val race = catalog.race(s.race) ?: catalog.races[random.nextInt(catalog.races.size)]
            val n = names.merge(race.title, 1, Int::plus)!!
            ini.set("p$i.ctl", if (i == 0) "human" else "ai")
            ini.set("p$i.race", race.id)
            ini.set("p$i.team", s.team)
            ini.set("p$i.color", s.color)
            ini.set("p$i.level", s.level.ordinal)
            ini.set("p$i.name", if (n > 1) "${race.title} $n" else race.title)
        }
        ini.save()
    }

    fun encode(): String = listOf(
        map, resources, if (heroes) 1 else 0, if (explored) 1 else 0,
        seats.joinToString(",") { "${it.race}:${it.team}:${it.color}:${it.level.ordinal}:${if (it.open) 1 else 0}" },
    ).joinToString("|")

    companion object {
        fun decode(text: String): Battle? = runCatching {
            val p = text.split('|')
            val seats = p[4].split(',').map {
                val f = it.split(':')
                Seat(f[0], f[1].toInt(), f[2].toInt(), Level.entries[f[3].toInt()], f[4] == "1")
            }
            Battle(p[0], seats, p[1].toInt(), p[2] == "1", p[3] == "1").takeIf { seats.size == 8 }
        }.getOrNull()
    }
}

/** O herói do jogador, que evolui de uma partida para a outra (hero.ini, escrito também pelo motor). */
data class Hero(
    val name: String = "",
    val level: Int = 1,
    val xp: Int = 0,
    val points: Int = 0,
    val attributes: List<Int> = listOf(3, 3, 3, 3),
    val wins: Int = 0,
    val losses: Int = 0,
    /** Um dos retratos do jogo; -1 é o da raça. */
    val portrait: Int = -1,
    /** As que aprendeu, além das que todo herói sabe. */
    val spells: Set<Magic> = emptySet(),
) {
    val nextXp: Int get() = 15 * level * (level + 1)
    val lastXp: Int get() = if (level > 1) 15 * (level - 1) * level else 0
    val progress: Float get() = if (nextXp > lastXp) ((xp - lastXp).toFloat() / (nextXp - lastXp)).coerceIn(0f, 1f) else 1f

    fun spend(i: Int): Hero = if (points <= 0 || attributes[i] >= MAX_ATTRIBUTE) this else
        copy(points = points - 1, attributes = attributes.mapIndexed { k, v -> if (k == i) v + 1 else v })

    /** Mais experiência, com os níveis e os pontos que ela traz (as contas do motor). */
    fun gain(more: Int): Hero {
        var h = copy(xp = xp + more)
        while (h.level < MAX_LEVEL && h.xp >= h.nextXp) h = h.copy(level = h.level + 1, points = minOf(MAX_POINTS, h.points + 2))
        return h
    }

    /** Trapaça: vai direto a outro nível. Subir dá os pontos de cada um; descer os tira. */
    fun atLevel(n: Int): Hero {
        val h = copy(level = n.coerceIn(1, MAX_LEVEL))
        return if (h.level == level) this else h.copy(xp = h.lastXp, points = (points + 2 * (h.level - level)).coerceIn(0, MAX_POINTS))
    }

    /** O mana na batalha, sem os itens (setHeroStats no motor). */
    val mana: Int get() = 30 + 10 * attributes[2] + 2 * level

    /** Falso antes da primeira partida e depois de apagar o herói. */
    val exists: Boolean get() = name.isNotBlank()

    fun save(file: File) {
        val ini = IniFile(file)
        ini.set("name", name)
        ini.set("level", level)
        ini.set("xp", xp)
        ini.set("points", points)
        attributes.forEachIndexed { i, v -> ini.set("attr$i", v) }
        ini.set("wins", wins)
        ini.set("losses", losses)
        ini.set("portrait", portrait)
        ini.set("spells", Magic.encode(spells))
        ini.save()
    }

    companion object {
        const val MAX_LEVEL = 50
        const val MAX_POINTS = 250
        const val MAX_ATTRIBUTE = 99

        /** Pontos de atributo com que um herói começa, como na campanha. */
        const val START_POINTS = 2

        fun load(file: File): Hero {
            val i = IniFile(file)
            return Hero(
                i.string("name"), i.int("level", 1).coerceIn(1, MAX_LEVEL), i.int("xp"), i.int("points"),
                List(4) { a -> i.int("attr$a", 3) }, i.int("wins"), i.int("losses"), i.int("portrait", -1), Magic.decode(i.string("spells")),
            )
        }
    }
}

data class SavedGame(val slot: String, val map: String, val race: String, val raceName: String, val time: String, val stamp: Long, val size: Long) {
    val title: String
        get() = when (slot) {
            "auto" -> tr("Automático", "Automático", "Automatic")
            "rapido" -> tr("Rápido", "Rápido", "Quick")
            else -> tr("Posição $slot", "Ranura $slot", "Slot $slot")
        }
}

class Saves(private val dir: File) {
    /** Os saves das partidas avulsas; os das batalhas da campanha ficam com ela. */
    fun list(): List<SavedGame> = all().filter { !CAMPAIGN.matches(it.slot) }

    /** Os das batalhas da campanha, com o número dela. */
    fun campaign(): List<Pair<Int, SavedGame>> = all().filter { CAMPAIGN.matches(it.slot) }.map { it.slot.drop(4).substringBefore('-').toInt() to it }

    /** O save mais novo de uma batalha interrompida da campanha ("camp1"). */
    fun latest(prefix: String): SavedGame? = all().firstOrNull { it.slot.startsWith("$prefix-") }

    fun clear(prefix: String) = dir.listFiles().orEmpty().filter { it.name.startsWith("$prefix-") }.forEach { it.delete() }

    private fun all(): List<SavedGame> = dir.listFiles().orEmpty().filter { it.extension == "sav" }.mapNotNull { f ->
        val meta = File(dir, f.nameWithoutExtension + ".ini").takeIf { it.isFile }?.let(::IniFile) ?: return@mapNotNull null
        SavedGame(f.nameWithoutExtension, gameName(meta.string("map")), meta.string("race"), raceTitle(meta.string("race"), meta.string("raceName")), meta.string("time"),
            meta.string("stamp").toLongOrNull()?.times(1000) ?: f.lastModified(), f.length())
    }.sortedByDescending { it.stamp }

    fun delete(s: SavedGame) {
        File(dir, "${s.slot}.sav").delete()
        File(dir, "${s.slot}.ini").delete()
    }

    private companion object {
        val CAMPAIGN = Regex("camp\\d+-.*")
    }
}

data class Mod(val dir: File, val name: String, val description: String, val enabled: Boolean)

/** Pastas em mods/: raças, tropas, prédios e imagens que valem no lugar das originais. */
class Mods(private val dir: File) {
    fun list(): List<Mod> = dir.listFiles().orEmpty().filter { it.isDirectory }.sortedBy { it.name }.map { d ->
        val info = IniFile(File(d, "mod.ini"))
        Mod(d, info.string("name", d.name), info.string("description"), !File(d, OFF).exists())
    }

    fun setEnabled(m: Mod, on: Boolean) {
        val off = File(m.dir, OFF)
        if (on) off.delete() else off.createNewFile()
    }

    fun remove(m: Mod) {
        if (m.dir.parentFile == dir) m.dir.deleteRecursively()
    }

    fun install(name: String, zip: InputStream) {
        val id = name.substringBeforeLast('.').replace(Regex("[^A-Za-z0-9 _-]"), "").trim().ifEmpty { "mod" }
        val target = File(dir, id)
        target.deleteRecursively()
        target.mkdirs()
        val root = target.canonicalPath + File.separator
        ZipInputStream(zip).use { z ->
            while (true) {
                val e = z.nextEntry ?: break
                if (e.isDirectory) continue
                val out = File(target, e.name.replace('\\', '/'))
                if (!out.canonicalPath.startsWith(root)) throw IOException("Caminho inválido no zip: ${e.name}")
                out.parentFile?.mkdirs()
                out.outputStream().use { z.copyTo(it) }
            }
        }
        // Um zip com uma única pasta dentro: sobe o conteúdo dela.
        val inside = target.listFiles().orEmpty()
        if (inside.size == 1 && inside[0].isDirectory) {
            inside[0].listFiles().orEmpty().forEach { it.renameTo(File(target, it.name)) }
            inside[0].deleteRecursively()
        }
        if (target.walkTopDown().none { it.isFile }) {
            target.deleteRecursively()
            throw IOException(tr("O zip está vazio", "El zip está vacío", "The zip is empty"))
        }
    }

    /** Muda quando os mods ligados mudam: o catálogo precisa ser refeito. */
    fun stamp(): String = list().filter { it.enabled }.joinToString(";") { "${it.dir.name}:${it.dir.walkTopDown().maxOfOrNull { f -> f.lastModified() }}" }

    private companion object {
        const val OFF = "desligado"
    }
}

/** As pastas de trabalho do motor. */
class Workspace(val user: File) {
    val log = File(user, "log.txt")
    val config = File(user, "config.ini")
    val match = File(user, "match.ini")
    val hero = File(user, "hero.ini")
    val result = File(user, "result.ini")
    val saves = Saves(File(user, "saves"))
    val modsDir = File(user, "mods")
    val mods = Mods(modsDir)

    /** Onde fica cada uma das campanhas (docs/REGRAS.md). */
    fun campaign(slot: Int) = File(user, "campaign/$slot.ini")

    fun writeLoad(slot: String) {
        val ini = IniFile(match)
        ini.values.clear()
        ini.set("load", slot)
        ini.save()
    }
}

/** Preferências do aplicativo (as do jogo ficam no config.ini, que o motor também escreve). */
class Settings(private val file: File) {
    private val props = Properties().apply { if (file.isFile) file.inputStream().use { load(it) } }

    init {
        I18n.language = language
    }

    fun string(key: String, default: String): String = props.getProperty(key) ?: default
    fun bool(key: String, default: Boolean) = props.getProperty(key)?.toBooleanStrictOrNull() ?: default

    fun set(key: String, value: Any) {
        props.setProperty(key, value.toString())
        file.parentFile?.mkdirs()
        file.outputStream().use { props.store(it, "Etheria") }
    }

    var battle: Battle
        get() = Battle.decode(string("battle", "")) ?: Battle()
        set(v) = set("battle", v.encode())

    var darkTheme: Boolean
        get() = bool("dark", true)
        set(v) = set("dark", v)

    /** Idioma do aplicativo; sem escolha salva, o do sistema. */
    var language: Language
        get() = Language.fromCode(props.getProperty("language")) ?: Language.system()
        set(v) {
            I18n.language = v
            set("language", v.code)
        }

    var autoUpdate: Boolean
        get() = bool("autoUpdate", true)
        set(v) = set("autoUpdate", v)
}

/** Estilos de imagem prontos: conjuntos de valores do config.ini. */
enum class ImagePreset(private val pt: String, private val es: String, private val en: String, private val about: Triple<String, String, String>, val values: Map<String, Any>) {
    CRISP(
        "Nítido", "Nítido", "Crisp",
        Triple("FSR com nitidez, luz suave e cores fiéis.", "FSR con nitidez, luz suave y colores fieles.", "FSR with sharpening, soft light and true colours."),
        preset("fsr", 0, 0.6f, 0.35f, 0.12f, 1.03f, 0f, 0.12f, 1f, 0f),
    ),
    VIVID(
        "Vivo", "Vivo", "Vivid",
        Triple("Contornos suaves, cores fortes e mais brilho nas magias.", "Contornos suaves, colores fuertes y más brillo en los hechizos.", "Smooth outlines, strong colours and brighter spells."),
        preset("fsr", 1, 0.8f, 0.6f, 0.32f, 1.07f, 0f, 0.18f, 1f, 0.08f),
    ),
    SOFT(
        "Pintura", "Pintura", "Painted",
        Triple("Tudo suavizado, como uma ilustração.", "Todo suavizado, como una ilustración.", "Everything softened, like an illustration."),
        preset("bicubic", 1, 0.25f, 0.45f, 0.18f, 1.02f, 0f, 0.2f, 1f, 0.15f),
    ),
    TUBE(
        "Monitor antigo", "Monitor antiguo", "Old monitor",
        Triple("Pixels nítidos com as linhas de uma tela de tubo.", "Píxeles nítidos con las líneas de una pantalla de tubo.", "Sharp pixels with the scanlines of a tube screen."),
        preset("sharp", 0, 0f, 0.5f, 0.15f, 1.05f, 0.55f, 0.3f, 1f, 0.05f),
    ),
    ORIGINAL(
        "Original", "Original", "Original",
        Triple("Os pixels de 2004, sem nenhum tratamento. É também o mais leve.", "Los píxeles de 2004, sin ningún tratamiento. También es el más ligero.", "The pixels of 2004, untouched. Also the lightest."),
        preset("nearest", 0, 0f, 0f, 0f, 1f, 0f, 0f, 0f, 0f),
    );

    val label: String get() = tr(pt, es, en)
    val hint: String get() = tr(about.first, about.second, about.third)

    companion object {
        /** O estilo que os valores atuais formam, ou nulo se o jogador mexeu em algum. */
        fun of(config: Map<String, String>): ImagePreset? = entries.firstOrNull { p ->
            p.values.all { (k, v) ->
                val now = config[k] ?: CRISP.values.getValue(k).toString()
                if (v is String) now == v else kotlin.math.abs((now.toFloatOrNull() ?: return@all false) - v.toString().toFloat()) < 0.006f
            }
        }
    }
}

private fun preset(upscale: String, smooth: Int, sharpness: Float, glow: Float, vibrance: Float, contrast: Float, crt: Float, vignette: Float, deband: Float, warmth: Float): Map<String, Any> = mapOf(
    "video.upscale" to upscale, "video.smooth" to smooth, "video.sharpness" to sharpness, "video.glow" to glow, "video.vibrance" to vibrance,
    "video.contrast" to contrast, "video.crt" to crt, "video.vignette" to vignette, "video.deband" to deband, "video.warmth" to warmth,
)
