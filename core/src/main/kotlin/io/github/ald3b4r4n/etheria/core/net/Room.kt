package io.github.ald3b4r4n.etheria.core.net

import io.github.ald3b4r4n.etheria.core.Battle
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.GameMap
import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.HeroBook
import io.github.ald3b4r4n.etheria.core.IniFile
import io.github.ald3b4r4n.etheria.core.Pack
import io.github.ald3b4r4n.etheria.core.Seat
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.DataInputStream
import java.io.DataOutputStream
import java.io.File
import java.security.MessageDigest
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

/** O que há em cada lugar da mesa. [FREE] espera um jogador; [AI] é a máquina. */
enum class Place { CLOSED, FREE, AI, PERSON }

/** Quem está sentado, como os outros o veem. */
data class Person(
    val name: String, val level: Int = 1, val heroRace: String = "", val cls: String = "", val portrait: Int = -1,
    val ready: Boolean = false, val host: Boolean = false,
    /** Ligado à sala agora; falso é quem caiu no meio da partida. */
    val linked: Boolean = true,
    /** Milissegundos de ida e volta até o anfitrião. */
    val ping: Int = 0,
    /** Tem na cópia dele o mesmo mapa. */
    val hasMap: Boolean = true,
)

/** O que ainda impede o começo da partida. */
enum class Block { ALONE, ONE_TEAM, NO_MAP, NOT_READY }

/** A sala como cada um a vê. [me] é o lugar de quem olha, e [mapMark], a marca do mapa no aparelho do anfitrião. */
data class Room(
    val title: String, val battle: Battle, val capacity: Int, val places: List<Place>, val people: Map<Int, Person>,
    val mapName: String = "", val mapMark: String = "", val handicap: Boolean = true, val playing: Boolean = false, val me: Int = 0,
    /** Um acontecimento do mapa dá a vitória: todos podem estar do mesmo lado. */
    val story: Boolean = false,
) {
    /** Por que o anfitrião não pode começar; nulo quando pode. */
    val block: Block?
        get() = when {
            places.count { it == Place.AI || it == Place.PERSON } < 2 -> Block.ALONE
            !battle.twoTeams && !story -> Block.ONE_TEAM
            people.values.any { !it.hasMap } -> Block.NO_MAP
            people.values.any { !it.host && !it.ready } -> Block.NOT_READY
            else -> null
        }

    fun color(seat: Int): Int = battle.seats[seat].color

    /** As cores que ninguém está usando. */
    val freeColors: List<Int> get() = battle.seats.filterIndexed { i, _ -> places[i] == Place.AI || places[i] == Place.PERSON }.map { it.color }.let { used -> (0 until Hub.SIDES).filter { it !in used } }

    /** O mapa foi feito pelo anfitrião: quem não tem recebe dele. */
    val homemade: Boolean get() = battle.map.startsWith("@")

    /** O mapa da mesa neste aparelho; nulo se é sorteado, se falta ou se é outra versão dele. */
    fun map(catalog: Catalog): GameMap? = (if (battle.isRandom) null else if (homemade) catalog.shelf?.arrived(mapMark) else catalog.map(battle.map))?.takeIf { it.mark == mapMark }
    fun mapIn(catalog: Catalog): Boolean = battle.isRandom || map(catalog) != null

    internal fun write(out: DataOutputStream) = with(out) {
        writeUTF(title)
        writeUTF(battle.encode())
        writeByte(capacity)
        places.forEach { writeByte(it.ordinal) }
        writeUTF(mapName)
        writeUTF(mapMark)
        writeBoolean(handicap)
        writeBoolean(playing)
        writeBoolean(story)
        writeByte(me)
        writeByte(people.size)
        for ((seat, p) in people) {
            writeByte(seat)
            writeUTF(p.name)
            writeByte(p.level)
            writeUTF(p.heroRace)
            writeUTF(p.cls)
            writeByte(p.portrait)
            writeByte((if (p.ready) 1 else 0) or (if (p.host) 2 else 0) or (if (p.linked) 4 else 0) or (if (p.hasMap) 8 else 0))
            writeShort(p.ping)
        }
    }

    internal companion object {
        fun read(from: DataInputStream): Room = with(from) {
            val title = clean(readUTF(), 60)
            val battle = requireNotNull(Battle.decode(readUTF())) { "batalha" }
            val capacity = readUnsignedByte()
            val places = List(Hub.SIDES) { Place.entries[readUnsignedByte()] }
            val mapName = clean(readUTF(), 80)
            val mark = clean(readUTF(), 40)
            val handicap = readBoolean()
            val playing = readBoolean()
            val story = readBoolean()
            val me = readUnsignedByte()
            val people = LinkedHashMap<Int, Person>()
            repeat(readUnsignedByte()) {
                val seat = readUnsignedByte()
                val name = clean(readUTF(), NAME)
                val level = readUnsignedByte()
                val race = clean(readUTF(), 2)
                val cls = readUTF().takeIf { it in HeroBook.classes }.orEmpty()
                val portrait = readByte().toInt()
                val flags = readUnsignedByte()
                people[seat] = Person(name, level, race, cls, portrait, flags and 1 != 0, flags and 2 != 0, flags and 4 != 0, readUnsignedShort(), flags and 8 != 0)
            }
            require(me < Hub.SIDES && people.keys.all { it < Hub.SIDES }) { "lugar" }
            Room(title, battle, capacity, places, people, mapName, mark, handicap, playing, me, story)
        }
    }
}

/** Uma linha da conversa da sala; o que não é [SAID] é aviso, e cada tela o escreve na sua língua. */
data class Talk(val kind: Kind, val name: String, val text: String = "", val seat: Int = -1) {
    enum class Kind { SAID, JOINED, LEFT, KICKED }
}

/** Por que a sala não deixou entrar, ou acabou. */
enum class Refusal { NO_ANSWER, VERSION, RULES, PASSWORD, FULL, PLAYING, KICKED, CLOSED, BROKEN }

/** Como está a ligação com a sala. [detail]: na [Refusal.VERSION], a versão do anfitrião. */
sealed interface Tie {
    data object Joining : Tie
    data object In : Tie
    data object Retrying : Tie
    data class Out(val why: Refusal, val detail: String = "") : Tie
}

/** Quem joga neste aparelho: o nome na sala, o herói, o segredo que o reconhece se a ligação cair e a raça com que costuma jogar (vazia = sorteada). */
data class Profile(val name: String, val hero: Hero, val secret: String, val race: String = "")

/** A sala vista daqui, seja o anfitrião ou um convidado. As telas só conhecem isto. */
abstract class Lobby {
    protected val rooms = MutableStateFlow<Room?>(null)
    val room: StateFlow<Room?> = rooms.asStateFlow()

    protected val ties = MutableStateFlow<Tie>(Tie.Joining)
    val tie: StateFlow<Tie> = ties.asStateFlow()

    private val lines = MutableStateFlow<List<Talk>>(emptyList())
    val talk: StateFlow<List<Talk>> = lines.asStateFlow()

    /** A partida segue sem o motor deste aparelho: dá para voltar ou desistir. */
    protected val outside = MutableStateFlow(false)
    val away: StateFlow<Boolean> = outside.asStateFlow()

    /** Hora de abrir o motor, com o que vai no match.ini. Chega de outra linha de execução. */
    @Volatile var onStart: (Map<String, String>) -> Unit = {}

    abstract val hosting: Boolean

    /** Muda o próprio lugar: raça, time, cor e recursos. */
    abstract fun change(f: (Seat) -> Seat)
    abstract fun move(to: Int)
    abstract fun hero(h: Hero)
    abstract fun say(text: String)

    /** Reabre o motor na partida que está correndo. */
    abstract fun back()

    /** Desiste dela, sem sair da sala. */
    abstract fun giveUp()

    /** O motor deste aparelho fechou, ou nem chegou a abrir. */
    abstract fun returned()
    abstract fun close()

    protected fun note(t: Talk) {
        lines.value = (lines.value + t).takeLast(100)
    }

    /** O que só este aparelho sabe da partida: a porta do motor, a senha da vez e o lado. */
    internal fun local(common: Map<String, String>, door: EngineDoor, side: Int) = common + mapOf("net.port" to "${door.port}", "net.token" to door.token, "net.me" to "$side")

    companion object {
        /** A porta do anfitrião, e a da busca na rede local. */
        const val PORT = 47330
        const val SEEK = 47331
    }
}

// ---- recados entre os aparelhos

internal const val MAGIC = "ETHR"
internal const val PROTOCOL = 2
internal const val NAME = 24
internal const val LINE = 200

/** Do convidado para o anfitrião. */
internal object Ask {
    const val HELLO = 1
    const val SEAT = 2
    const val HERO = 3
    const val MOVE = 4
    const val TALK = 5
    const val GAME = 6
    const val ENGINE = 7
    const val LEAVE = 8
    const val PING = 9
    const val MAP = 10
}

/** Do anfitrião para o convidado. */
internal object Tell {
    const val WHO = 1
    const val WELCOME = 2
    const val REFUSED = 3
    const val ROOM = 4
    const val TALK = 5
    const val START = 6
    const val GAME = 7
    const val PONG = 8
    const val MAP = 9
}

/** Como está o motor do convidado ([Ask.ENGINE]). */
internal object Motor {
    const val GONE = 0
    const val OPENING = 1
    const val READY = 2
}

internal inline fun frame(write: DataOutputStream.() -> Unit): ByteArray = ByteArrayOutputStream().also { DataOutputStream(it).write() }.toByteArray()

internal fun ByteArray.open() = DataInputStream(ByteArrayInputStream(this))

/** Um texto que veio da rede: sem quebras, controles nem marcas invisíveis, e curto. */
internal fun clean(s: String, most: Int): String = s.filter {
    when (Character.getType(it).toByte()) {
        Character.CONTROL, Character.FORMAT, Character.PRIVATE_USE, Character.LINE_SEPARATOR, Character.PARAGRAPH_SEPARATOR, Character.UNASSIGNED -> false
        else -> true
    }
}.trim().take(most)

internal fun hex(b: ByteArray) = b.joinToString("") { "%02x".format(it) }
internal fun digest(vararg parts: ByteArray): ByteArray = MessageDigest.getInstance("SHA-256").run { parts.forEach(::update); digest() }

/** O herói como viaja: o mesmo texto do hero.ini. */
internal fun heroText(h: Hero): String = IniFile(File("")).also { h.copy(omni = false).write(it); it.set("portrait", h.portrait) }.text()

/** O herói que outro aparelho mandou, com tudo dentro dos limites do jogo. */
internal fun heroFrom(text: String): Hero {
    val ini = IniFile(File("")).apply { read(text.take(8192)) }
    val h = Hero(clean(ini.string("name"), NAME), portrait = ini.int("portrait", -1).coerceIn(-1, 99), pack = Pack.read(ini)).reread(ini)
    return h.copy(
        level = h.level.coerceIn(1, Hero.MAX_LEVEL), xp = maxOf(0, h.xp), points = h.points.coerceIn(0, Hero.MAX_POINTS), attributes = h.attributes.map { it.coerceIn(1, Hero.MAX_ATTRIBUTE) },
        race = h.race.take(1).filter { it.isLetterOrDigit() }, skillPoints = h.skillPoints.coerceIn(0, 9999), skills = h.skills.entries.take(64).associate { it.key to it.value },
        pack = Pack(h.pack.worn.map(::item), h.pack.bag.map(::item), h.pack.potions.map { it.coerceIn(0, 99) }),
    )
}

private fun item(n: Int) = n.coerceIn(0, 9999)

/** O que um convidado aceita no match.ini que o anfitrião manda: nada que saia da partida, como pastas, saves ou a campanha. */
internal object Script {
    private val keys = Regex("map|title|resources|heroes|explored|seed|victory|fog|quests|chests|weather|aiquits|maxkeep|toughtowers|bans|target|castles|starttowers|toughstart|guest|p[0-7]\\.[a-z0-9.]{1,24}")

    fun write(ini: IniFile): String = ini.text()

    fun read(text: String): Map<String, String> = IniFile(File("")).apply { read(text) }.values.filterKeys(keys::matches).mapValues { clean(it.value, 400) }
}
