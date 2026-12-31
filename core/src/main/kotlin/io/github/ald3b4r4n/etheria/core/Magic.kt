package io.github.ald3b4r4n.etheria.core

/**
 * As magias que o herói aprende, além das seis que ele sempre soube. A ordem, os números e a mana são os do
 * motor (Spell e kSpellInfo em engine/src/sim); os nomes também aparecem em spellName, em engine/src/game/hud.cpp.
 */
enum class Magic(private val pt: String, private val es: String, private val en: String, val mana: Int, private val about: Triple<String, String, String>) {
    FIRE_RING("Anel de Fogo", "Anillo de Fuego", "Ring of Fire", 28, Triple("Queima os inimigos colados ao herói", "Quema a los enemigos pegados al héroe", "Burns the enemies next to the hero")),
    ICE_STORM("Tempestade de Gelo", "Tormenta de Hielo", "Ice Storm", 35, Triple("Fere e congela os inimigos num ponto", "Hiere y congela a los enemigos en un punto", "Hurts and freezes the enemies at a spot")),
    POISON("Nuvem de Veneno", "Nube de Veneno", "Poison Cloud", 25, Triple("Envenena e adoece os inimigos próximos", "Envenena y enferma a los enemigos cercanos", "Poisons and sickens nearby enemies")),
    STUN("Rajada Psíquica", "Ráfaga Psíquica", "Psychic Blast", 35, Triple("Atordoa os inimigos próximos", "Aturde a los enemigos cercanos", "Stuns nearby enemies")),
    AWE("Assombro", "Asombro", "Awe", 20, Triple("Os inimigos próximos ficam lentos e param de atirar", "Los enemigos cercanos se vuelven lentos y dejan de disparar", "Nearby enemies slow down and stop shooting")),
    LEARN("Chama da Alma", "Llama del Alma", "Soul Flame", 30, Triple("Dá experiência às tropas próximas", "Da experiencia a las tropas cercanas", "Gives experience to nearby troops")),
    REPAIR("Poder da Terra", "Poder de la Tierra", "Earthpower", 25, Triple("Conserta as construções próximas", "Repara las construcciones cercanas", "Repairs nearby buildings")),
    ACQUIRE("Tomar Minas", "Tomar Minas", "Acquire", 45, Triple("Toma na hora as minas próximas", "Toma al instante las minas cercanas", "Instantly takes nearby mines")),
    DAEMON("Portão Demoníaco", "Portal Demoníaco", "Daemongate", 80, Triple("Chama um demônio", "Llama a un demonio", "Calls a daemon")),
    GOLEM("Chamado das Pedras", "Llamada de las Piedras", "Stonecall", 55, Triple("Chama um elemental da terra", "Llama a un elemental de tierra", "Calls an earth elemental")),
    SPIDERS("Chamado de Kargoth", "Llamada de Kargoth", "Call of Kargoth", 90, Triple("Chama oito aranhas e oito rainhas", "Llama a ocho arañas y ocho reinas", "Calls eight spiders and eight queens")),
    ARMAGEDDON("Armagedom", "Armagedón", "Armageddon", 100, Triple("Castiga tropas e construções inimigas numa área enorme", "Castiga tropas y construcciones enemigas en un área enorme", "Batters enemy troops and buildings over a huge area"));

    /** O número dela no motor. */
    val id: Int get() = ordinal + 6
    val label: String get() = tr(pt, es, en)
    val hint: String get() = tr(about.first, about.second, about.third)

    companion object {
        /** "6,14" no arquivo do herói e no match.ini. */
        fun decode(text: String): Set<Magic> = text.split(',').mapNotNull { it.toIntOrNull() }.mapNotNull { n -> entries.firstOrNull { it.id == n } }.toSet()
        fun encode(all: Set<Magic>): String = all.map { it.id }.sorted().joinToString(",")
    }
}
