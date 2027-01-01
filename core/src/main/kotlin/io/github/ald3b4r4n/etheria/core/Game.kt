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
    private val skippedFolders = setOf("__redist", "directx", "redist", "customai", "customunitai")
    private val skippedFiles = setOf("exe", "dll", "asi", "m3d", "flt", "pdf", "msi", "lnk", "url", "ico", "tmp", "bin")

    /** Vale a pena copiar? Os programas do Windows ficam de fora. */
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
        if (file.isFile) read(file.readText())
    }

    /** Soma o que está escrito em [text]. */
    fun read(text: String) = text.lines().forEach { line ->
        val i = line.indexOf('=')
        if (i > 0 && !line.startsWith("#") && !line.startsWith(";")) values[line.substring(0, i).trim()] = line.substring(i + 1).trim()
    }

    fun text() = values.entries.joinToString("\n", postfix = "\n") { "${it.key}=${it.value}" }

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
        temp.writeText(text())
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

/** [mark] muda se o arquivo do mapa mudar: na partida em rede ele tem de ser o mesmo para todos. Os do jogador ([MapShelf]) têm nome começado por "@". */
data class GameMap(
    val file: String, val name: String, val players: Int, val width: Int, val height: Int, val seats: List<MapSeat> = emptyList(), val mark: String = "",
    /** O arquivo de um mapa do jogador; nulo nos da cópia do jogo e no que só tem rascunho. */
    val own: File? = null,
    /** Cada lado tem o seu lugar, a sua raça e o seu time; nos outros mapas a partida sorteia os lugares. */
    val fixed: Boolean = false,
    /** Um acontecimento dá a vitória: dá para jogar até sozinho. */
    val story: Boolean = false,
    /** Há mudanças que o editor ainda não gravou. */
    val draft: Boolean = false,
) {
    val mine get() = file.startsWith("@")

    /** Os cenários da campanha ("C_...") servem para batalhas, mas ficam depois dos mapas próprios para isso. */
    val campaign get() = !mine && name.startsWith("C_")

    /** O nome no idioma atual; [battles] dá o das batalhas da campanha ([CampaignData.battleNames]). */
    fun title(battles: Map<String, String> = emptyMap()): String =
        if (campaign) battles[file.substringBeforeLast('.').lowercase()] ?: name.removePrefix("C_").replace(Regex("(?<=[a-z])(?=[A-Z0-9])"), " ") else if (mine) name else gameName(name)

    /** Quantos lados precisam estar na partida. */
    val least: Int get() = if (story) 1 else 2
}

/** Os nomes das classes, das habilidades e das magias, em inglês, na ordem do motor (a habilidade 0 não existe). */
data class HeroNames(val classes: List<String> = emptyList(), val skills: List<String> = emptyList(), val spells: List<String> = emptyList(), val texts: List<String> = emptyList())

/** O que o motor encontrou na cópia do jogador: mapas, raças e imagens. [mark] resume as regras (com os mods): só joga em rede quem tem as mesmas. [shelf]: os mapas que ele mesmo fez. */
data class Catalog(
    val dir: File, val races: List<Race>, val maps: List<GameMap>, val units: List<GameUnit> = emptyList(), private val hero: HeroNames = HeroNames(), val mark: String = "", val shelf: MapShelf? = null,
) {
    private val byCode = units.associateBy { it.code }

    fun className(id: String): String = gameName(hero.classes.getOrNull(HeroBook.classes.indexOf(id)) ?: id)
    fun skillName(skill: Int): String = gameName(hero.skills.getOrNull(skill) ?: "#$skill")

    /** O nome e o que faz a magia, pelo número dela: a escola (de 0 a 12) vezes dez mais a posição. */
    fun spell(n: Int): Pair<String, String> = gameName(hero.spells.getOrNull(n) ?: "#$n") to gameText(hero.texts.getOrNull(n).orEmpty())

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
    fun map(file: String) = if (file.startsWith("@")) shelf?.map(file) else maps.firstOrNull { it.file.equals(file, ignoreCase = true) }

    companion object {
        fun load(dir: File, shelf: MapShelf? = null): Catalog? {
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
                    Json.string(o, "mark").orEmpty(),
                )
            }.sortedWith(compareBy({ it.campaign }, { it.players }, { it.name }))
            val units = Json.objects(Json.array(json, "army").orEmpty()).mapNotNull { o ->
                GameUnit(Json.string(o, "code") ?: return@mapNotNull null, Json.string(o, "name").orEmpty(), Json.string(o, "races").orEmpty().split(',').mapNotNull { it.toIntOrNull() }.toSet(), Json.long(o, "points")?.toInt() ?: 1)
            }
            fun names(key: String) = Json.strings(Json.array(json, key).orEmpty())
            return if (races.isEmpty() || maps.isEmpty()) null else Catalog(dir, races, maps, units, HeroNames(names("classes"), names("skills"), names("spells"), names("spelltexts")), Json.string(json, "mark").orEmpty(), shelf)
        }
    }
}

/** Os seis níveis da máquina, com os nomes do jogo original. A campanha usa os quatro primeiros. */
enum class Level(private val pt: String, private val es: String, private val en: String) {
    EASY("Escudeiro", "Escudero", "Squire"),
    NORMAL("Cavaleiro", "Caballero", "Knight"),
    HARD("Lorde", "Señor", "Lord"),
    BRUTAL("Príncipe", "Príncipe", "Prince"),
    WARLORD("Senhor da Guerra", "Señor de la Guerra", "Warlord"),
    EMPEROR("Imperador", "Emperador", "Emperor");

    val label: String get() = tr(pt, es, en)

    companion object {
        val campaign = entries.take(4)
    }
}

/** Como se vence a batalha avulsa; [id] é o nome que o motor lê (goalOf). */
enum class Victory(val id: String, private val name3: Triple<String, String, String>, private val about: Triple<String, String, String>) {
    STANDARD("", Triple("Padrão", "Estándar", "Standard"), Triple("Destrua as construções de todos os inimigos.", "Destruye las construcciones de todos los enemigos.", "Destroy every enemy's buildings.")),
    ASSASSINS("assassins", Triple("Assassinato", "Asesinato", "Assassination"), Triple("Quem perde o herói está fora.", "Quien pierde a su héroe queda fuera.", "Whoever loses their hero is out.")),
    FORTRESS("fortress", Triple("Fortaleza", "Fortaleza", "Fortress"), Triple("Quem perde o último castelo está fora.", "Quien pierde su último castillo queda fuera.", "Whoever loses their last keep is out.")),
    KING("king of the castle", Triple("Rei do castelo", "Rey del castillo", "King of the castle"), Triple("Vence o primeiro a ter um castelo do nível mais alto.", "Gana el primero que tenga un castillo del nivel más alto.", "The first to own a keep of the highest level wins.")),
    MERCHANTS("merchants", Triple("Mercadores", "Mercaderes", "Merchants"), Triple("Vence o primeiro a juntar a meta de cada recurso.", "Gana el primero que reúna la meta de cada recurso.", "The first to gather the target of every resource wins.")),
    RAZE("raze buildings", Triple("Arrasar tudo", "Arrasarlo todo", "Raze all buildings"), Triple("Depois de 5 minutos, quem ficar sem construções está fora.", "Tras 5 minutos, quien se quede sin construcciones queda fuera.", "After 5 minutes, whoever has no buildings is out.")),
    KILL("kill armies", Triple("Matar todos", "Matarlos a todos", "Kill all units"), Triple("Depois de 5 minutos, quem ficar sem tropas está fora.", "Tras 5 minutos, quien se quede sin tropas queda fuera.", "After 5 minutes, whoever has no troops is out.")),
    RAZE_FEST("razefest", Triple("Festa da demolição", "Fiesta de demolición", "Raze fest"), Triple("Em 30 minutos, vence quem destruir mais construções.", "En 30 minutos, gana quien destruya más construcciones.", "In 30 minutes, whoever razes the most buildings wins.")),
    SLUG_FEST("slugfest", Triple("Festa da pancadaria", "Fiesta de golpes", "Slug fest"), Triple("Em 30 minutos, vence quem matar mais tropas.", "En 30 minutos, gana quien mate más tropas.", "In 30 minutes, whoever kills the most troops wins.")),
    HORDE("against the horde", Triple("Contra a horda", "Contra la horda", "Against the horde"), Triple("Um lado é a horda, com muitas tropas a mais, e todos os outros se unem contra ela.", "Un bando es la horda, con muchas tropas de más, y todos los demás se unen contra ella.", "One side is the horde, with many extra troops, and everyone else unites against it.")),
    TITANS("battle of the titans", Triple("Batalha dos titãs", "Batalla de los titanes", "Battle of the titans"), Triple("Cada lado começa com um titã, e os heróis inimigos estão no nível máximo.", "Cada bando empieza con un titán, y los héroes enemigos están al nivel máximo.", "Each side starts with a titan, and the enemy heroes are at the top level.")),
    PITCHED("pitched battle", Triple("Batalha campal", "Batalla campal", "Pitched battle"), Triple("Sem castelos nem construções: 50 pontos de tropas para cada lado.", "Sin castillos ni construcciones: 50 puntos de tropas por bando.", "No keeps, no building: 50 points of troops for each side.")),
    FLAGS("capture the flag", Triple("Capturar a bandeira", "Capturar la bandera", "Capture the flag"), Triple("Cada lado tem uma bandeira. O herói ou o general encosta nela e a converte; vence o time que tiver todas.", "Cada bando tiene una bandera. El héroe o el general se acerca y la convierte; gana el equipo que las tenga todas.", "Each side has a flag. A hero or general walks up to it and converts it; the team holding them all wins."));

    val label: String get() = name3.let { (pt, es, en) -> tr(pt, es, en) }
    val hint: String get() = about.let { (pt, es, en) -> tr(pt, es, en) }

    /** As que não fazem sentido sem castelos nem construções. */
    val needsKeep: Boolean get() = this in setOf(FORTRESS, KING, MERCHANTS, RAZE, RAZE_FEST)
}

/** O que as regras da batalha proíbem; a ordem é a dos bits do motor (Ban). */
enum class Ban(private val pt: String, private val es: String, private val en: String) {
    DRAGONS("Dragões", "Dragones", "Dragons"),
    EYRIES("Ninhos de dragão", "Nidos de dragón", "Eyries"),
    TITANS("Titãs", "Titanes", "Titans"),
    TOWERS("Torres", "Torres", "Towers"),
    WALLS("Muros", "Muros", "Walls");

    val label: String get() = tr(pt, es, en)
}

/** As opções da batalha avulsa (Options, no motor). */
data class Rules(
    val victory: Victory = Victory.STANDARD,
    val fog: Boolean = true,
    val quests: Boolean = true,
    val chests: Boolean = true,
    val weather: Boolean = false,
    val aiQuits: Boolean = true,
    /** O nível mais alto que um castelo alcança, de 1 a 5; 0 é uma batalha sem castelos. */
    val maxKeep: Int = 5,
    val toughTowers: Boolean = false,
    val bans: Set<Ban> = emptySet(),
    /** Mercadores: quanto juntar de cada recurso. */
    val target: Int = 2500,
    /** Pontos de tropas com que cada lado começa. */
    val points: Int = 0,
    /** Nível do herói só desta partida; 0 = o herói do jogador. */
    val guest: Int = 0,
    /** "Eu sou o maior": tudo no mais difícil, com experiência a mais na vitória. */
    val greatest: Boolean = false,
    /** Contra a horda: o jogador é a horda, ou um dos que se unem contra ela. */
    val horde: Boolean = true,
) {
    /** As que valem de verdade, com o desafio e a batalha campal por cima das escolhidas. */
    fun effective(): Rules = (if (greatest) copy(fog = true, quests = false, points = 5, maxKeep = 5, bans = bans + Ban.WALLS) else this)
        .let {
            when {
                it.victory == Victory.PITCHED -> it.copy(points = 50)
                it.victory == Victory.KING -> it.copy(maxKeep = maxOf(2, it.maxKeep)) // todo castelo começa no nível 1
                it.victory.needsKeep -> it.copy(maxKeep = maxOf(1, it.maxKeep))
                it.maxKeep == 0 -> it.copy(points = maxOf(FEW, it.points)) // sem castelo ninguém treina tropas
                else -> it
            }
        }

    fun encode() = listOf(victory.ordinal, fog.n, quests.n, chests.n, weather.n, aiQuits.n, maxKeep, toughTowers.n, bans.sumOf { 1 shl it.ordinal }, target, points, guest, greatest.n, horde.n).joinToString(",")

    companion object {
        const val PRIZE = 30

        /** O mínimo de pontos de tropas quando não há castelos. */
        const val FEW = 10
        val GUESTS = 4..Hero.MAX_LEVEL
        val TARGETS = listOf(1000, 2500, 5000, 10000)
        private val Boolean.n get() = if (this) 1 else 0

        fun decode(text: String): Rules {
            val v = text.split(',').mapNotNull { it.toIntOrNull() }
            if (v.size < 13) return Rules()
            return Rules(
                Victory.entries.getOrElse(v[0]) { Victory.STANDARD }, v[1] != 0, v[2] != 0, v[3] != 0, v[4] != 0, v[5] != 0, v[6].coerceIn(0, 5), v[7] != 0,
                Ban.entries.filter { v[8] shr it.ordinal and 1 != 0 }.toSet(), v[9].coerceIn(100, 20000), v[10].coerceIn(0, 50), if (v[11] in GUESTS) v[11] else 0, v[12] != 0, v.getOrElse(13) { 1 } != 0,
            )
        }
    }
}

/** O mapa montado na hora; [ANY] deixa a sorte escolher a cada batalha. */
data class RandomMap(
    val size: Int = 1, val terrain: Int = ANY, val temples: Int = 1, val animals: Int = 2, val resources: Int = 1,
    /** Santuários, mausoléus, lojas e covis: de nenhum a muitos. */
    val places: Int = 2,
    val towers: Boolean = false, val toughStart: Boolean = false,
) {
    /** A receita que o motor lê (RandomMap::parse). */
    fun file(players: Int, random: Random): String {
        fun pick(v: Int, most: Int) = if (v == ANY) random.nextInt(most + 1) else v.coerceIn(0, most)
        return "random:${pick(size, 3)},${pick(terrain, TERRAINS - 1)},${pick(temples, 4)},${pick(animals, 3)},${pick(resources, 2)},$players,${random.nextInt(1, Int.MAX_VALUE)},${pick(places, 3)}"
    }

    fun encode() = listOf(size, terrain, temples, animals, resources, places, if (towers) 1 else 0, if (toughStart) 1 else 0).joinToString(",")

    companion object {
        const val ANY = -1
        const val TERRAINS = 10
        const val PLAYERS = 6

        /** O lugar do mapa em [Battle.map]. */
        const val MAP = "random"

        fun decode(text: String): RandomMap = text.split(',').mapNotNull { it.toIntOrNull() }.let { v ->
            if (v.size < 8) RandomMap() else RandomMap(v[0].coerceIn(ANY, 3), v[1].coerceIn(ANY, TERRAINS - 1), v[2].coerceIn(ANY, 4), v[3].coerceIn(ANY, 3), v[4].coerceIn(ANY, 2), v[5].coerceIn(ANY, 3), v[6] != 0, v[7] != 0)
        }

        fun title() = tr("Mapa sorteado", "Mapa al azar", "Random map")
    }
}

/** Um lugar na partida; o primeiro é sempre o jogador. Raça vazia = sorteada; recursos -1 = os da batalha. */
data class Seat(val race: String = "", val team: Int = 0, val color: Int = 0, val level: Level = Level.NORMAL, val open: Boolean = true, val resources: Int = -1)

/** Um jogador da partida em rede e o herói que ele trouxe. */
data class Player(val name: String, val hero: Hero)

/** Quem joga em cada lugar. Com a compensação ligada, quem enfrenta um herói mais forte começa com tropas a mais. */
internal class Party(val players: Map<Int, Player>, val handicap: Boolean) {
    fun bonus(side: Int, seats: List<Seat>): Int {
        val mine = players[side]?.hero?.level ?: return 0
        val best = players.filter { (i, _) -> seats[i].team != seats[side].team }.maxOfOrNull { it.value.hero.level } ?: return 0
        return (best - mine).coerceIn(0, MOST)
    }

    private companion object {
        const val MOST = 20
    }
}

data class Battle(
    val map: String = "",
    val seats: List<Seat> = List(8) { Seat(race = if (it == 0) "H" else "", team = it, color = it, open = it < 2) },
    val resources: Int = 500,
    val heroes: Boolean = true,
    val explored: Boolean = false,
    val rules: Rules = Rules(),
    val random: RandomMap = RandomMap(),
) {
    val isRandom: Boolean get() = map == RandomMap.MAP

    /** Só os lugares que cabem no mapa, com pelo menos um adversário ([least] = 1: o mapa que se joga sozinho). */
    fun fit(players: Int, least: Int = 2): Battle {
        val limited = seats.mapIndexed { i, s -> if (i >= players && s.open) s.copy(open = false) else s }
        return copy(seats = if (limited.count { it.open } < least) limited.mapIndexed { i, s -> if (i < least) s.copy(open = true) else s } else limited)
    }

    /** O mapa escolhido, com os lugares que cabem nele. O que já traz os lados prontos entra com as raças, os times e os recursos dele. */
    fun on(map: GameMap?, catalog: Catalog): Battle {
        if (map?.fixed == true) return copy(map = map.file).dressed(map, catalog).let { b -> b.copy(seats = b.seats.mapIndexed { i, s -> s.copy(open = i < map.players) }) }
        val free = if (catalog.map(this.map)?.fixed == true) undressed() else this
        return free.copy(map = map?.file ?: RandomMap.MAP).fit(map?.players ?: RandomMap.PLAYERS, map?.least ?: 2)
    }

    /** Os lugares sem o que o mapa de antes mandava. */
    fun undressed(): Battle = copy(seats = seats.mapIndexed { i, s -> s.copy(team = i, resources = -1) })

    /** Os lugares de um mapa de lados certos, como ele manda; a cor é de quem joga. */
    fun dressed(map: GameMap, catalog: Catalog): Battle = copy(seats = seats.mapIndexed { i, s ->
        val m = map.seats.getOrNull(i)?.takeIf { map.fixed } ?: return@mapIndexed s
        s.copy(race = catalog.races.getOrNull(m.race)?.id.orEmpty(), team = m.team.coerceIn(0, 7), resources = MONEY[m.resources.coerceIn(0, 4)], level = Level.entries[if (m.ai == MARCH) 2 else (m.ai - 1).coerceIn(0, 5)])
    })

    /** Contra a horda os times saem do objetivo; nas outras é preciso ter dois. */
    val twoTeams: Boolean get() = if (rules.victory == Victory.HORDE) seats.count { it.open } > 1 else seats.filter { it.open }.map { it.team }.distinct().size > 1
    val valid: Boolean get() = map.isNotEmpty() && seats.first().open && twoTeams

    /** O mapa que decide a vitória por um acontecimento não precisa de adversário. */
    fun ready(map: GameMap?): Boolean = valid || map?.story == true && seats.first().open

    fun write(ini: IniFile, catalog: Catalog, random: Random = Random.Default, title: String = "", hero: Hero = Hero()) {
        fill(ini, catalog, random, title, hero, null)
        ini.save()
    }

    /** [party]: quem joga em cada lugar de uma partida em rede; nulo é a batalha de um jogador só, no primeiro. */
    internal fun fill(ini: IniFile, catalog: Catalog, random: Random, title: String, hero: Hero, party: Party?) {
        val r = (if (party != null) rules.copy(greatest = false) else rules).effective()
        ini.values.clear()
        ini.set("map", if (isRandom) this.random.file(seats.count { it.open }, random) else map)
        if (isRandom) ini.set("title", RandomMap.title()) else if (title.isNotEmpty()) ini.set("title", title)
        ini.set("resources", resources)
        ini.set("heroes", heroes || r.victory == Victory.ASSASSINS)
        ini.set("explored", explored && !r.greatest)
        ini.set("seed", random.nextInt(1, Int.MAX_VALUE / 2))
        ini.set("victory", r.victory.id)
        ini.set("fog", r.fog)
        ini.set("quests", r.quests)
        ini.set("chests", r.chests)
        ini.set("weather", r.weather)
        ini.set("aiquits", r.aiQuits)
        ini.set("maxkeep", maxOf(0, r.maxKeep - 1))
        ini.set("toughtowers", r.toughTowers)
        ini.set("bans", r.bans.sumOf { 1 shl it.ordinal } + if (r.maxKeep == 0) NO_KEEPS else 0)
        ini.set("target", r.target)
        ini.set("castles", r.victory != Victory.PITCHED && r.maxKeep > 0)
        if (isRandom) {
            ini.set("starttowers", this.random.towers)
            ini.set("toughstart", this.random.towers && this.random.toughStart)
        }
        if (r.greatest) ini.set("prize", Rules.PRIZE)
        if (r.guest > 0) {
            ini.set("guest", true)
            if (party == null) Hero.guest(hero, seats.first().race.ifEmpty { "H" }, r.guest).write(ini, "hero.")
        }
        val names = HashMap<String, Int>()
        val sides = catalog.map(map)?.takeIf { it.fixed }?.seats.orEmpty()
        // A horda é sempre o primeiro lado: quem luta contra ela troca de lugar com o primeiro adversário. Em rede, é quem estiver nele.
        val order = seats.indices.toMutableList()
        if (party == null && r.victory == Victory.HORDE && !r.horde) seats.indices.firstOrNull { it > 0 && seats[it].open }?.let { order[0] = it; order[it] = 0 }
        order.forEachIndexed { i, from ->
            val s = seats[from]
            if (!s.open) return@forEachIndexed
            val race = catalog.race(s.race) ?: catalog.races[random.nextInt(catalog.races.size)]
            val player = party?.players?.get(from)
            val n = if (player == null) names.merge(race.title, 1, Int::plus)!! else 1
            ini.set("p$i.ctl", if (player != null || party == null && from == 0) "human" else "ai")
            ini.set("p$i.race", race.id)
            ini.set("p$i.team", s.team)
            ini.set("p$i.color", s.color)
            ini.set("p$i.level", (if (r.greatest) Level.EMPEROR else s.level).ordinal)
            ini.set("p$i.name", player?.name ?: if (n > 1) "${race.title} $n" else race.title)
            ini.set("p$i.points", r.points + if (party?.handicap == true && r.guest == 0) party.bonus(from, seats) else 0)
            if (player != null) (if (r.guest > 0) Hero.guest(player.hero, race.id, r.guest) else player.hero).write(ini, "p$i.hero.")
            if (s.resources >= 0) ini.set("p$i.resources", s.resources)
            sides.getOrNull(i)?.let { m ->
                if (m.noHero) ini.set("p$i.nohero", true)
                if (m.ai == STILL || m.ai == MARCH) ini.set("p$i.mind", if (m.ai == STILL) "still" else "march")
            }
            if (r.greatest && from > 0) ini.set("p$i.hero", Hero.MAX_LEVEL)
        }
    }

    fun encode(): String = listOf(
        map, resources, if (heroes) 1 else 0, if (explored) 1 else 0,
        seats.joinToString(",") { "${it.race}:${it.team}:${it.color}:${it.level.ordinal}:${if (it.open) 1 else 0}:${it.resources}" },
        rules.encode(), random.encode(),
    ).joinToString("|")

    companion object {
        /** O bit do motor que proíbe erguer castelos (banKeeps). */
        private const val NO_KEEPS = 32

        /** Os recursos com que o mapa faz um lado começar, e as duas formas de jogar da máquina que não são um nível. */
        private val MONEY = listOf(100, 250, 500, 1000, 2000)
        const val STILL = 0
        const val MARCH = 7

        fun decode(text: String): Battle? = runCatching {
            val p = text.split('|')
            val seats = p[4].split(',').map {
                val f = it.split(':')
                Seat(f[0], f[1].toInt(), f[2].toInt(), Level.entries[f[3].toInt()], f[4] == "1", f.getOrNull(5)?.toIntOrNull() ?: -1)
            }
            // Até a 0.13 não havia regras nem mapa sorteado.
            Battle(p[0], seats, p[1].toInt(), p[2] == "1", p[3] == "1", Rules.decode(p.getOrElse(5) { "" }), RandomMap.decode(p.getOrElse(6) { "" })).takeIf { seats.size == 8 }
        }.getOrNull()
    }
}

/** O mapa do tutorial do jogo original, com um herói emprestado: nada do que acontece nele conta depois. */
object Tutorial {
    const val MAP = "Tutorial.SCN"

    /** O começo do nome dos jogos salvos dentro dele, e a marca no result.ini. */
    const val SLOT = "tutorial"

    fun write(ini: IniFile, hero: String) {
        ini.values.clear()
        ini.set("map", MAP)
        ini.set("campaign", SLOT)
        ini.set("slot", SLOT)
        ini.set("title", title())
        ini.set("resources", 1000)
        ini.set("scripted", true)
        ini.set("castles", false)
        ini.set("heroes", true)
        ini.set("quests", false)
        ini.set("chests", false)
        for ((i, race) in listOf("D", "R").withIndex()) {
            ini.set("p$i.ctl", if (i == 0) "human" else "ai")
            ini.set("p$i.race", race)
            ini.set("p$i.team", i)
            ini.set("p$i.color", i)
        }
        ini.set("p1.mind", "still")
        ini.set("p1.nohero", true)
        Hero.create(hero, "D", HeroBook.FIRST).write(ini, "hero.")
        ini.save()
    }

    fun title() = tr("Tutorial", "Tutorial", "Tutorial")
}

/** O que o herói carrega, como o motor grava: os 11 espaços vestidos, a mochila e as poções de vida e de mana. */
data class Pack(val worn: List<Int> = emptyList(), val bag: List<Int> = emptyList(), val potions: List<Int> = emptyList()) {
    /** Com quantas poções de vida e de mana ele entra na próxima batalha: as de vida gastas voltam até [POTIONS]. */
    val ready: Pair<Int, Int> get() = maxOf(POTIONS, potions.getOrElse(0) { 0 }) to potions.getOrElse(1) { 0 }

    fun write(ini: IniFile, prefix: String = "") {
        ini.set("${prefix}worn", worn.joinToString(","))
        ini.set("${prefix}bag", bag.joinToString(","))
        if (potions.isNotEmpty()) ini.set("${prefix}potions", potions.joinToString(","))
    }

    companion object {
        /** Espaços vestidos e da mochila, no motor (kWorn e kBag). */
        const val WORN = 11
        const val BAG = 12
        const val POTIONS = 4

        fun read(ini: IniFile, prefix: String = ""): Pack {
            fun list(key: String) = ini.string(prefix + key).split(',').mapNotNull { it.trim().toIntOrNull() }
            return Pack(list("worn").take(WORN), list("bag").take(BAG), list("potions").take(2))
        }
    }
}

data class SavedGame(val slot: String, val map: String, val race: String, val raceName: String, val time: String, val stamp: Long, val size: Long) {
    /** O nome da posição, como o motor o mostra: "Rápido", "Automático 2", "Campanha 1 · Posição 3". */
    val title: String
        get() {
            val (from, base, copy) = SLOT.matchEntire(slot)?.destructured ?: return slot
            val number = from.removePrefix("camp")
            return listOf(
                when (from) {
                    "" -> ""
                    Tutorial.SLOT -> Tutorial.title()
                    else -> tr("Campanha $number", "Campaña $number", "Campaign $number")
                },
                when (base) {
                    "auto" -> tr("Automático", "Automático", "Automatic")
                    "rapido" -> tr("Rápido", "Rápido", "Quick")
                    else -> tr("Posição $base", "Ranura $base", "Slot $base")
                } + if (copy.isEmpty()) "" else " $copy",
            ).filter { it.isNotEmpty() }.joinToString(" · ")
        }

    private companion object {
        /** De onde é (campanha, tutorial ou, sem nada, batalha avulsa), a posição e a cópia, quando outra partida já ocupava a mesma. */
        val SLOT = Regex("(?:(camp\\d+|tutorial)-)?(auto|rapido|\\d+)(?:~(\\d+))?")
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
        File(dir, "${s.slot}.scn").delete() // o mapa, quando era do jogador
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
    val maps = MapShelf(File(user, "maps"))

    /** Onde fica cada uma das campanhas (docs/REGRAS.md). */
    fun campaign(slot: Int) = File(user, "campaign/$slot.ini")

    fun writeLoad(slot: String) = IniFile(match).run {
        values.clear()
        set("load", slot)
        save()
    }

    /** Abre o editor no mapa [file] ("@PRAIA.SCN"). Se ele ainda não existe, nasce de [from]: um mapa do jogo ou a receita de um sorteado; sem isso, um campo liso. */
    fun writeEdit(file: String, title: String = "", from: String = "", size: Int = 1, ground: Char = 'G') = IniFile(match).run {
        values.clear()
        set("edit", file)
        if (title.isNotEmpty()) set("edit.title", title)
        if (from.isNotEmpty()) set("edit.from", from)
        set("edit.size", size)
        set("edit.ground", ground)
        save()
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

    /** Mostrar o logotipo e a abertura do jogo original ao abrir. */
    var opening: Boolean
        get() = bool("opening", true)
        set(v) = set("opening", v)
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
