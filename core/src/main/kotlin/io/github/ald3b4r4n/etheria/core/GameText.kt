package io.github.ald3b4r4n.etheria.core

/**
 * Os textos que vêm da cópia do jogador, no idioma escolhido. A tabela é i18n/gametext.tsv, a mesma do motor
 * (engine/src/game/gametext.cpp): a marca de cada frase em inglês e as traduções, nunca o original.
 */
object GameText {
    private val table: Map<Long, List<String>> by lazy {
        val from = GameText::class.java.getResourceAsStream("/gametext.tsv") ?: return@lazy emptyMap()
        from.bufferedReader(Charsets.UTF_8).useLines { all ->
            all.map { it.split('\t') }.filter { it.size == 3 }.associate { it[0].toULong(16).toLong() to it.subList(1, 3) }
        }
    }

    private val NUMBER = Regex("[0-9]+")

    /** Só letras, números e o sinal antes deles contam; cada número vale um #. */
    internal fun mark(text: String): Long {
        val t = NUMBER.replace(text.lowercase().replace("#", ""), "#")
        var h = -0x340d631b7bdddcdbL
        t.forEachIndexed { i, c ->
            if (c in 'a'..'z' || c == '#' || (c == '+' || c == '-') && t.getOrNull(i + 1) == '#') h = (h xor c.code.toLong()) * 0x100000001B3L
        }
        return h
    }

    fun knows(english: String) = mark(english) in table

    /** A tradução; em inglês, ou sem tradução, volta como veio. */
    fun of(english: String): String {
        if (I18n.language == Language.EN || english.isBlank()) return english
        val found = table[mark(english)]?.get(if (I18n.language == Language.ES) 1 else 0) ?: return english
        val numbers = NUMBER.findAll(english).map { it.value }.iterator()
        return found.map { if (it == '#' && numbers.hasNext()) numbers.next() else it.toString() }.joinToString("")
    }

    /** O mesmo para nomes: "MINOTAUR SHAMAN" vira "Minotaur Shaman" em inglês. */
    fun name(english: String): String = of(english).let { t ->
        if (t != english || t.any { it.isLowerCase() }) t else t.lowercase().split(' ').joinToString(" ") { w -> if (w == "of" || w == "the") w else w.replaceFirstChar { it.uppercase() } }
    }
}

/** O texto da cópia do jogador no idioma atual. */
fun gameText(english: String): String = GameText.of(english)
fun gameName(english: String): String = GameText.name(english)
