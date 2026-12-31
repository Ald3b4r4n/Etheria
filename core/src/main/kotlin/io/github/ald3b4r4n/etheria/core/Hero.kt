package io.github.ald3b4r4n.etheria.core

import java.io.File

/** Uma habilidade do herói: o nível em que ela abre e os pontos que tem. */
data class SkillSlot(val skill: Int, val opens: Int, val points: Int)

/** Os quatro grupos em que o jogo original reparte as classes. */
enum class Calling(private val pt: String, private val es: String, private val en: String) {
    WARRIOR("Guerreiros", "Guerreros", "Warriors"),
    ROGUE("Ladinos", "Pícaros", "Rogues"),
    PRIEST("Sacerdotes", "Sacerdotes", "Priests"),
    WIZARD("Magos", "Magos", "Wizards");

    val label: String get() = tr(pt, es, en)
}

/** Raças, classes, habilidades e magias: shared/heroes.txt, o mesmo arquivo que o motor lê (HeroBook em engine/src/data/heroes.cpp). */
object HeroBook {
    private class Kind(val attributes: List<Int>, val skills: List<SkillSlot>)
    private class Info(val per: Int, val base: Int, val pt: String, val es: String, val en: String)

    /** As habilidades que são escolas de magia, e quantas magias cada uma tem. */
    val SCHOOLS = 10..22
    const val SPELLS = 10
    const val MAX_POINTS = 99
    const val FIRST = "warrior"
    private const val SLOTS = 10

    private val races = HashMap<String, Kind>()
    private val kinds = LinkedHashMap<String, Kind>()
    private val infos = HashMap<Int, Info>()
    private val costs = HashMap<Int, List<Int>>()

    init {
        val from = checkNotNull(HeroBook::class.java.getResourceAsStream("/heroes.txt")) { "heroes.txt" }
        from.bufferedReader(Charsets.UTF_8).forEachLine { raw ->
            val line = raw.substringBefore("  # ").trim()
            if (line.isEmpty() || line[0] == '#') return@forEachLine
            val f = line.split(Regex("\\s+"))
            when (f[0]) {
                "race" -> races[f[1]] = Kind(f.subList(2, 6).map { it.toInt() }, f.drop(6).map(::slot))
                "class" -> kinds[f[1]] = Kind(f.subList(2, 6).map { it.toInt() }, f.drop(10).map(::slot))
                "school" -> costs[f[1].toInt()] = f.drop(2).map { it.toInt() }
                "skill" -> line.split(Regex("\\s+"), 5)[4].split('|').let { (pt, es, en) -> infos[f[1].toInt()] = Info(f[2].toInt(), f[3].toInt(), pt, es, en) }
            }
        }
    }

    private fun slot(text: String) = text.split(':').map { it.toInt() }.let { (id, opens, points) -> SkillSlot(id, opens, points) }

    /** Os nomes das classes no arquivo, na ordem do jogo original. */
    val classes: List<String> = kinds.keys.toList()

    fun calling(cls: String): Calling = when (classes.indexOf(cls)) {
        in 0..5, 12 -> Calling.WARRIOR
        in 6..9, 11 -> Calling.ROGUE
        10, in 13..18 -> Calling.PRIEST
        else -> Calling.WIZARD
    }

    private fun race(id: String) = races[id] ?: races.getValue("?") // as raças dos mods

    fun attributes(race: String, cls: String): List<Int> = List(4) { maxOf(1, 5 + race(race).attributes[it] + (kinds[cls]?.attributes?.get(it) ?: 0)) }

    /** O que a raça ou a classe soma a cada atributo. */
    fun shifts(cls: String): List<Int> = kinds[cls]?.attributes ?: List(4) { 0 }

    /** Até dez, das que abrem primeiro às que abrem por último. A mesma na raça e na classe abre no nível mais baixo, com os pontos de ambas e mais dois. */
    fun skillsOf(race: String, cls: String): List<SkillSlot> {
        val all = race(race).skills.toMutableList()
        for (s in kinds[cls]?.skills.orEmpty()) {
            val i = all.indexOfFirst { it.skill == s.skill }
            if (i < 0) all += s else all[i] = SkillSlot(s.skill, minOf(all[i].opens, s.opens), all[i].points + s.points + 2)
        }
        return all.sortedBy { it.opens }.take(SLOTS)
    }

    /** O que a habilidade faz com esses pontos; sem nenhum, o que faria com o primeiro. */
    fun text(skill: Int, points: Int): String {
        if (skill in SCHOOLS) return tr("cada ponto abre a próxima das dez magias; depois, fortalece todas", "cada punto abre el siguiente de los diez hechizos; después, los fortalece", "each point opens the next of the ten spells, then strengthens them")
        val i = infos[skill] ?: return ""
        return tr(i.pt, i.es, i.en).replace("#", "${i.per * maxOf(1, points) + i.base}")
    }

    fun mana(school: Int, spell: Int): Int = costs[school]?.getOrNull(spell) ?: 0
}

/** O herói do jogador, que evolui de uma partida para a outra (hero.ini, escrito também pelo motor). */
data class Hero(
    val name: String = "",
    val level: Int = 1,
    val xp: Int = 0,
    val points: Int = 0,
    val attributes: List<Int> = List(4) { OLD_ATTRIBUTE },
    val wins: Int = 0,
    val losses: Int = 0,
    /** Um dos retratos do jogo; -1 é o da raça. */
    val portrait: Int = -1,
    /** A letra da raça. A classe vem de [HeroBook.classes] e fica vazia num herói de antes da 0.15, até o jogador escolher. */
    val race: String = "",
    val cls: String = "",
    /** Os pontos de cada habilidade, pelo número dela. */
    val skills: Map<Int, Int> = emptyMap(),
    /** Pontos de habilidade por gastar. Num herói de antes da 0.15, as magias que ele tinha aprendido. */
    val skillPoints: Int = 0,
    /** Trapaça: sabe todas as magias. */
    val omni: Boolean = false,
    val pack: Pack = Pack(),
) {
    val nextXp: Int get() = 15 * level * (level + 1)
    val lastXp: Int get() = if (level > 1) 15 * (level - 1) * level else 0
    val progress: Float get() = if (nextXp > lastXp) ((xp - lastXp).toFloat() / (nextXp - lastXp)).coerceIn(0f, 1f) else 1f

    /** As habilidades da raça e da classe, com os pontos de agora. */
    val slots: List<SkillSlot> get() = if (cls.isEmpty()) emptyList() else HeroBook.skillsOf(race, cls).map { it.copy(points = skills[it.skill] ?: it.points) }

    fun spend(i: Int): Hero = if (points <= 0 || attributes[i] >= MAX_ATTRIBUTE) this else
        copy(points = points - 1, attributes = attributes.mapIndexed { k, v -> if (k == i) v + 1 else v })

    fun canLearn(s: SkillSlot) = skillPoints > 0 && s.opens <= level && s.points < HeroBook.MAX_POINTS

    fun learn(skill: Int): Hero {
        val s = slots.firstOrNull { it.skill == skill } ?: return this
        return if (!canLearn(s)) this else copy(skillPoints = skillPoints - 1, skills = skills + (skill to s.points + 1))
    }

    /** Mais experiência, com os níveis e os pontos que ela traz: um de atributo e um de habilidade por nível, como no motor. */
    fun gain(more: Int): Hero {
        var h = copy(xp = xp + more)
        while (h.level < MAX_LEVEL && h.xp >= h.nextXp) h = h.copy(level = h.level + 1, points = minOf(MAX_POINTS, h.points + 1), skillPoints = h.skillPoints + 1)
        return h
    }

    /** Trapaça: vai direto a outro nível. Subir dá os pontos de cada um; descer os tira. */
    fun atLevel(n: Int): Hero {
        val h = copy(level = n.coerceIn(1, MAX_LEVEL))
        val by = h.level - level
        return if (by == 0) this else h.copy(xp = h.lastXp, points = (points + by).coerceIn(0, MAX_POINTS), skillPoints = maxOf(0, skillPoints + by))
    }

    /** Falso antes da primeira partida e depois de apagar o herói. */
    val exists: Boolean get() = name.isNotBlank()

    /**
     * Recomeça com esta raça e esta classe, no mesmo nível: tudo o que ele gastou volta como pontos. Um herói
     * de antes da 0.15 ganhava dois pontos por nível, sobre atributos que começavam em três.
     */
    fun recast(race: String, cls: String): Hero {
        val old = this.cls.isEmpty()
        val spent = attributes.sum() + points
        val fresh = HeroBook.skillsOf(race, cls)
        val free = if (old) maxOf(level, (spent - 4 * OLD_ATTRIBUTE) / 2) else spent - HeroBook.attributes(this.race, this.cls).sum()
        val learned = if (old) level + skillPoints else skillPoints + slots.sumOf { it.points } - HeroBook.skillsOf(this.race, this.cls).sumOf { it.points }
        return copy(
            race = race, cls = cls, attributes = HeroBook.attributes(race, cls), points = free.coerceIn(0, MAX_POINTS),
            skills = fresh.associate { it.skill to it.points }, skillPoints = maxOf(0, learned),
        )
    }

    fun save(file: File) {
        val ini = IniFile(file)
        write(ini)
        ini.set("wins", wins)
        ini.set("losses", losses)
        ini.set("portrait", portrait)
        ini.save()
    }

    /** O que o motor lê de um herói, em hero.ini ou, com [prefix], no match.ini. */
    fun write(ini: IniFile, prefix: String = "") {
        ini.set("${prefix}name", name)
        ini.set("${prefix}level", level)
        ini.set("${prefix}xp", xp)
        ini.set("${prefix}points", points)
        attributes.forEachIndexed { i, v -> ini.set("${prefix}attr$i", v) }
        ini.set("${prefix}race", race)
        ini.set("${prefix}class", cls)
        ini.set("${prefix}skills", skills.entries.joinToString(",") { "${it.key}:${it.value}" })
        ini.set("${prefix}skillpoints", skillPoints)
        ini.set("${prefix}omni", omni)
        pack.write(ini, prefix)
    }

    /** O mesmo herói com o que o motor gravou dele. O que o arquivo não diz fica como estava. */
    fun reread(ini: IniFile, prefix: String = ""): Hero {
        fun has(key: String) = prefix + key in ini.values
        val cls = ini.string("${prefix}class").takeIf { it in HeroBook.classes }
        return copy(
            level = ini.int("${prefix}level", level).coerceIn(1, MAX_LEVEL), xp = ini.string("${prefix}xp").toLongOrNull()?.toInt() ?: xp, points = ini.int("${prefix}points", points),
            attributes = List(4) { ini.int("${prefix}attr$it", attributes[it]) },
            race = if (has("race")) ini.string("${prefix}race") else race, cls = cls ?: this.cls,
            skills = if (has("skills")) decodeSkills(ini.string("${prefix}skills")) else skills,
            skillPoints = if (has("skillpoints")) ini.int("${prefix}skillpoints") else if (has("spells")) ini.string("${prefix}spells").split(',').count { it.isNotBlank() } else skillPoints,
        )
    }

    companion object {
        const val MAX_LEVEL = 50
        const val MAX_POINTS = 250
        const val MAX_ATTRIBUTE = 99
        private const val OLD_ATTRIBUTE = 3

        /** "10:3,7:1": habilidade e pontos (writeSkills no motor). */
        fun decodeSkills(text: String): Map<Int, Int> = text.split(',').mapNotNull { s ->
            s.split(':').mapNotNull { it.toIntOrNull() }.takeIf { it.size == 2 && it[0] > 0 }?.let { it[0] to it[1].coerceIn(0, HeroBook.MAX_POINTS) }
        }.toMap()

        /** Um herói que acaba de nascer, com um ponto de atributo e um de habilidade para gastar. */
        fun create(name: String, race: String, cls: String, portrait: Int = -1): Hero = Hero(name, portrait = portrait).recast(race, cls)

        /** Um herói de uma partida só, com os pontos do nível para gastar na hora. */
        fun guest(own: Hero, race: String, level: Int): Hero = create(own.name, own.race.ifEmpty { race }, own.cls.ifEmpty { HeroBook.FIRST }).atLevel(level)

        fun load(file: File): Hero {
            val i = IniFile(file)
            return Hero(i.string("name"), wins = i.int("wins"), losses = i.int("losses"), portrait = i.int("portrait", -1), omni = i.bool("omni"), pack = Pack.read(i)).reread(i)
        }
    }
}
