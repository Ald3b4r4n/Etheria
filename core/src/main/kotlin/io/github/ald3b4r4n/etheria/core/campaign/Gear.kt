package io.github.ald3b4r4n.etheria.core.campaign

import io.github.ald3b4r4n.etheria.core.Pack

/** Os bônus que o motor aceita para o herói (HeroBonus em engine/src/sim/world.h), na mesma ordem. */
enum class Bonus {
    COMBAT, DAMAGE, ARMOR, LIFE, MANA, SPEED, LIFE_REGEN, MANA_REGEN, RESIST, MORALE, COMMAND, ATTACK_SPEED,
    SPELL, VAMPIRE, CRIT, VIEW, SPELL_RANGE, THRIFT, NO_POISON, NO_DISEASE,
    GUARD_PIERCE, GUARD_ICE, GUARD_ELECTRIC, GUARD_FIRE, GUARD_MAGIC, GUARD_CRUSH, GUARD_SLASH, ASSASSIN, DISCOUNT,
}

/** Onde cada item vai. A categoria é a linha dele na folha de itens do jogo. */
enum class ItemSlot(val rows: Set<Int>, val room: Int) {
    WEAPON(setOf(0, 1), 1), ARMOR(setOf(2), 1), CLOAK(setOf(3), 1), SHIELD(setOf(4), 1), RING(setOf(5), 2), HEAD(setOf(6, 7), 1), BANNER(setOf(8), 1), BOOTS(setOf(9), 1), TRINKET(setOf(10), 2);

    companion object {
        fun of(item: Item) = entries.firstOrNull { item.row in it.rows } ?: TRINKET
    }
}

/** A magia que um item solta ao acertar um golpe: [chance] em 100. */
data class ItemCast(val spell: Int, val chance: Int)

/** Os poderes somados: bônus na ordem de [Bonus], pontos em habilidades e magias que os golpes soltam. */
class Powers(val bonus: IntArray, val skills: Map<Int, Int>, val casts: List<ItemCast>)

/** Os poderes dos itens e das bênçãos nas contas do Etheria (powers em engine/src/data/items.cpp). */
object Gear {
    fun powers(all: List<Power>): Powers {
        val b = IntArray(Bonus.entries.size)
        val skills = LinkedHashMap<Int, Int>()
        val casts = ArrayList<ItemCast>()
        fun add(k: Bonus, v: Int) {
            b[k.ordinal] += v
        }
        for (p in all) when (p.kind) {
            "crushing", "slashing", "piercing", "fire", "ice", "electricity" -> add(Bonus.DAMAGE, p.data)
            "armor" -> add(Bonus.ARMOR, p.data)
            "combat" -> add(Bonus.COMBAT, p.data)
            "speed" -> add(Bonus.SPEED, p.data)
            "slow" -> add(Bonus.SPEED, -p.data)
            "morale" -> add(Bonus.MORALE, p.data)
            "command" -> add(Bonus.COMMAND, p.data)
            "resistance" -> add(Bonus.RESIST, p.data)
            "fire resistance" -> add(Bonus.GUARD_FIRE, p.data)
            "cold resistance" -> add(Bonus.GUARD_ICE, p.data)
            "electricity resistance" -> add(Bonus.GUARD_ELECTRIC, p.data)
            "magic resistance" -> add(Bonus.GUARD_MAGIC, p.data)
            "spell casting", "spell failure" -> add(Bonus.SPELL, p.data)
            "life regen" -> add(Bonus.LIFE_REGEN, p.data)
            "mana regen" -> add(Bonus.MANA_REGEN, p.data)
            "speed attack" -> add(Bonus.ATTACK_SPEED, p.data)
            "slow attack" -> add(Bonus.ATTACK_SPEED, -p.data)
            "vampirism" -> add(Bonus.VAMPIRE, p.data)
            "critical hit" -> add(Bonus.CRIT, p.data)
            "assassin" -> add(Bonus.ASSASSIN, p.data)
            "discount" -> add(Bonus.DISCOUNT, p.data)
            "spell range" -> add(Bonus.SPELL_RANGE, p.data)
            "mana discount" -> add(Bonus.THRIFT, p.data)
            "vision" -> add(Bonus.VIEW, p.data)
            "immunity poison" -> add(Bonus.NO_POISON, 1)
            "immunity disease" -> add(Bonus.NO_DISEASE, 1)
            "cast spell" -> casts += ItemCast(p.data, p.chance)
            "hero skill" -> if (p.data > 0) skills.merge(p.data, p.level, Int::plus)
        }
        return Powers(b, skills, casts)
    }

    /** Só as bênçãos: na batalha, o motor soma os itens vestidos por conta própria. */
    fun blessings(data: CampaignData, s: CampaignState): Powers = powers(s.blessings.mapNotNull { data.blessings[it]?.power })

    /** Os itens em uso nos espaços do herói, na ordem do motor; 0 é espaço vazio. */
    fun places(data: CampaignData, worn: List<Int>): List<Int> {
        val out = IntArray(Pack.WORN)
        for (id in worn) {
            val slot = data.items[id]?.let(ItemSlot::of) ?: continue
            val first = ItemSlot.entries.take(slot.ordinal).sumOf { it.room }
            (first until first + slot.room).firstOrNull { out[it] == 0 }?.let { out[it] = id }
        }
        return out.toList()
    }

    /** O que está vestido, mais os conjuntos completos e as bênçãos. */
    fun total(data: CampaignData, s: CampaignState): Powers {
        val worn = s.worn.mapNotNull { data.items[it] }
        val sets = data.sets.filter { set -> set.items.isNotEmpty() && set.items.all { it in s.worn } }
        return powers(worn.flatMap { it.powers } + sets.flatMap { it.powers } + s.blessings.mapNotNull { data.blessings[it]?.power })
    }
}
