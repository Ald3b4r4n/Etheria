package io.github.ald3b4r4n.etheria.core.campaign

import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.IniFile
import io.github.ald3b4r4n.etheria.core.Level
import io.github.ald3b4r4n.etheria.core.Magic
import io.github.ald3b4r4n.etheria.core.Pack
import java.io.File

/** Alguém do séquito: vai às batalhas, ganha experiência e, se morrer, não volta. */
data class Soldier(val code: String, val level: Int, val xp: Int, val name: String) {
    companion object {
        /** "CÓDIGO:nível:experiência:marca:nome|...", o formato das tropas no match.ini e no result.ini. */
        fun decode(text: String): List<Pair<Int, Soldier>> = text.split('|').mapNotNull { s ->
            val f = s.split(':', limit = 5)
            if (f.size < 5 || f[0].isEmpty()) null else (f[3].toIntOrNull() ?: 0) to Soldier(f[0], f[1].toIntOrNull() ?: 0, f[2].toIntOrNull() ?: 0, f[4])
        }

        fun encode(all: List<Pair<Int, Soldier>>): String = all.joinToString("|") { (mark, s) -> "${s.code}:${s.level}:${s.xp}:$mark:${s.name.replace(Regex("[|:\\r\\n]"), " ")}" }
    }
}

/** Uma linha do diário: o dia, a ação e qual das anotações dela. O texto vem dos arquivos do jogador. */
data class Entry(val time: Int, val code: String, val kind: String)

/** A batalha que começou e ainda não acabou. [party] são as posições no séquito de quem foi junto. */
data class Pending(val code: String, val from: String, val to: String, val days: Int, val seed: Int, val party: List<Int>)

enum class Attitude { ALLY, FRIEND, NEUTRAL, ENEMY }

fun attitude(relation: Int): Attitude = when {
    relation >= 15 -> Attitude.ALLY
    relation >= 5 -> Attitude.FRIEND
    relation >= -4 -> Attitude.NEUTRAL
    else -> Attitude.ENEMY
}

/** Uma campanha em andamento. Imutável: as regras ([Campaign]) devolvem a próxima. */
data class CampaignState(
    val hero: Hero,
    val race: Int,
    val level: Level,
    val seed: Int,
    val place: String = CampaignData.START,
    val time: Int = 0,
    val crowns: Int = 0,
    /** Sorteios já feitos: recarregar não muda a sorte. */
    val rolls: Int = 0,
    val vars: Map<String, Int> = emptyMap(),
    val known: Set<String> = emptySet(),
    val visited: Set<String> = emptySet(),
    val relations: List<Int> = Relations.START[race],
    val pack: List<Int> = emptyList(),
    val worn: List<Int> = emptyList(),
    val blessings: List<Int> = emptyList(),
    val retinue: List<Soldier> = emptyList(),
    val bands: List<Int> = emptyList(),
    /** Sobreviventes da última vitória que podem entrar no séquito. */
    val veterans: List<Soldier> = emptyList(),
    val journal: List<Entry> = emptyList(),
    val pending: Pending? = null,
    /** Trapaça: pontos de exército a mais em cada batalha. */
    val army: Int = 0,
    val stamp: Long = 0,
) {
    val day get() = time % 365 + 1
    val year get() = 3800 + time / 365

    fun relation(side: Int) = relations.getOrElse(side) { 0 }

    fun save(file: File) {
        val i = IniFile(file)
        i.values.clear()
        i.set("version", 1)
        i.set("hero.name", hero.name)
        i.set("hero.level", hero.level)
        i.set("hero.xp", hero.xp)
        i.set("hero.points", hero.points)
        hero.attributes.forEachIndexed { k, v -> i.set("hero.attr$k", v) }
        i.set("hero.wins", hero.wins)
        i.set("hero.losses", hero.losses)
        i.set("hero.portrait", hero.portrait)
        i.set("hero.spells", Magic.encode(hero.spells))
        i.set("hero.potions", hero.pack.potions.joinToString(","))
        i.set("race", race)
        i.set("level", level.ordinal)
        i.set("seed", seed)
        i.set("place", place)
        i.set("time", time)
        i.set("crowns", crowns)
        i.set("rolls", rolls)
        i.set("vars", vars.entries.joinToString(",") { "${it.key}=${it.value}" })
        i.set("known", known.joinToString(","))
        i.set("visited", visited.joinToString(","))
        i.set("relations", relations.joinToString(","))
        i.set("pack", pack.joinToString(","))
        i.set("worn", worn.joinToString(","))
        i.set("blessings", blessings.joinToString(","))
        i.set("retinue", Soldier.encode(retinue.map { 0 to it }))
        i.set("bands", bands.joinToString(","))
        i.set("veterans", Soldier.encode(veterans.map { 0 to it }))
        i.set("journal", journal.joinToString("|") { "${it.time};${it.code};${it.kind}" })
        pending?.let { i.set("pending", "${it.code};${it.from};${it.to};${it.days};${it.seed};${it.party.joinToString(",")}") }
        i.set("army", army)
        i.set("stamp", stamp)
        i.save()
    }

    companion object {
        fun load(file: File): CampaignState? {
            if (!file.isFile) return null
            val i = IniFile(file)
            val race = i.int("race", -1)
            if (race !in Relations.START.indices || i.string("place").isEmpty()) return null
            fun list(key: String) = i.string(key).split(',').filter { it.isNotEmpty() }
            fun numbers(key: String) = list(key).mapNotNull { it.toIntOrNull() }
            return CampaignState(
                hero = Hero(i.string("hero.name"), i.int("hero.level", 1).coerceIn(1, 50), i.long("hero.xp"), i.int("hero.points"), List(4) { i.int("hero.attr$it", 3) }, i.int("hero.wins"), i.int("hero.losses"), i.int("hero.portrait", -1), Magic.decode(i.string("hero.spells")), Pack(potions = numbers("hero.potions").take(2))),
                race = race, level = Level.campaign[i.int("level", 1).coerceIn(0, 3)], seed = i.long("seed"), place = i.string("place"), time = i.int("time"), crowns = i.int("crowns"), rolls = i.int("rolls"),
                vars = list("vars").associate { it.substringBefore('=') to (it.substringAfter('=').toIntOrNull() ?: 0) },
                known = list("known").toSet(), visited = list("visited").toSet(),
                relations = numbers("relations").takeIf { it.size == 16 } ?: Relations.START[race],
                pack = numbers("pack"), worn = numbers("worn"), blessings = numbers("blessings"),
                retinue = Soldier.decode(i.string("retinue")).map { it.second }, bands = numbers("bands"), veterans = Soldier.decode(i.string("veterans")).map { it.second },
                journal = i.string("journal").split('|').mapNotNull { e -> e.split(';').takeIf { it.size == 3 }?.let { Entry(it[0].toIntOrNull() ?: 0, it[1], it[2]) } },
                pending = i.string("pending").split(';').takeIf { it.size == 6 }?.let { p ->
                    Pending(p[0], p[1], p[2], p[3].toIntOrNull() ?: 0, p[4].toIntOrNull() ?: 0, p[5].split(',').mapNotNull { it.toIntOrNull() })
                },
                army = i.int("army").coerceIn(0, Campaign.ARMY),
                stamp = i.string("stamp").toLongOrNull() ?: 0,
            )
        }

        /** Inteiros grandes não passam pelo Float de [IniFile.int]. */
        private fun IniFile.long(key: String) = string(key).toLongOrNull()?.toInt() ?: 0
    }
}

object Relations {
    /** Como cada raça (coluna) vê o herói no começo, pela raça dele (linha). Valores medidos no jogo original. */
    val START: List<List<Int>> = listOf(
        listOf(20, 10, -10, 0, 0, -1, 7, 4, -5, 0, -1, -5, 4, -1, 0, 0),
        listOf(10, 20, -3, 0, -1, -5, -5, -4, -4, 0, -1, -2, 10, 0, 0, -10),
        listOf(-10, -2, 20, 0, 0, 0, -8, -2, 7, -1, 7, 8, -5, 0, 6, 4),
        listOf(1, 7, 2, 20, 4, 1, -1, 5, -2, -8, -6, 0, 0, 0, -10, 0),
        listOf(0, -5, 3, 5, 20, 7, -2, -1, 0, -5, -5, 1, 0, 3, 0, 4),
        listOf(-3, -8, 0, 4, 3, 20, -6, -4, 8, -2, 5, 0, -9, 0, 0, 4),
        listOf(8, -4, -7, -1, -2, -3, 20, 10, -6, 6, -4, -5, 3, 0, 0, -1),
        listOf(3, -5, -4, -2, -2, -2, 10, 20, -5, 7, 0, 0, 3, 0, -6, 0),
        listOf(-5, 0, 4, 0, 4, 7, -10, -6, 20, -1, 3, 9, 0, 0, 0, 0),
        listOf(0, 0, -3, 0, -1, 0, 7, 5, 0, 20, -2, -6, 0, 0, 0, 0),
        listOf(-3, -6, 7, 0, 7, 5, -5, -3, 6, -1, 20, 0, -4, 0, 0, -10),
        listOf(-6, 0, 4, -2, 2, 3, -6, -4, 0, -7, 6, 20, -2, 0, 7, 6),
        listOf(4, 6, -5, 5, 0, -6, 0, 0, -1, 0, 1, 0, 20, -10, 0, 0),
        listOf(-4, -5, -1, 6, -5, 0, -1, 5, -1, -3, 5, 5, -10, 20, 0, 0),
        listOf(-6, -10, 6, -10, 0, 0, -4, -4, 0, -2, 0, 7, -5, 0, 20, 0),
        listOf(-2, -9, 0, 0, 0, 5, -6, -3, -1, -4, -6, 8, 0, 0, 0, 20),
    )

    /** A letra de cada raça na ordem em que a campanha as numera. */
    const val LETTERS = "HDUBMOEWKFAVPLRG"
}
