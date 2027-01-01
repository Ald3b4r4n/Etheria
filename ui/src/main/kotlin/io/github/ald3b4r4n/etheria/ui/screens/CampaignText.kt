package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.Chat
import androidx.compose.material.icons.rounded.FitnessCenter
import androidx.compose.material.icons.rounded.Groups
import androidx.compose.material.icons.rounded.LocalBar
import androidx.compose.material.icons.rounded.QuestionAnswer
import androidx.compose.material.icons.rounded.Storefront
import androidx.compose.material.icons.rounded.Whatshot
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.campaign.Attitude
import io.github.ald3b4r4n.etheria.core.campaign.BattleMap
import io.github.ald3b4r4n.etheria.core.campaign.Bonus
import io.github.ald3b4r4n.etheria.core.campaign.CampaignState
import io.github.ald3b4r4n.etheria.core.campaign.Deed
import io.github.ald3b4r4n.etheria.core.campaign.DeedKind
import io.github.ald3b4r4n.etheria.core.campaign.Gear
import io.github.ald3b4r4n.etheria.core.campaign.ItemSlot
import io.github.ald3b4r4n.etheria.core.campaign.Power
import io.github.ald3b4r4n.etheria.core.campaign.Powers
import io.github.ald3b4r4n.etheria.core.campaign.Relations
import io.github.ald3b4r4n.etheria.core.campaign.Replay
import io.github.ald3b4r4n.etheria.core.gameName
import io.github.ald3b4r4n.etheria.core.raceTitle
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.theme.Brand

// Os textos do aplicativo sobre a campanha. Os da história vêm da cópia do jogador, traduzidos ao ler (GameText).

fun raceLetter(race: Int) = Relations.LETTERS.getOrElse(race) { 'H' }.toString()

fun raceName(catalog: Catalog?, race: Int): String = raceLetter(race).let { raceTitle(it, catalog?.race(it)?.name.orEmpty()) }

fun Attitude.label(): String = when (this) {
    Attitude.ALLY -> tr("Aliados", "Aliados", "Allies")
    Attitude.FRIEND -> tr("Amigos", "Amigos", "Friendly")
    Attitude.NEUTRAL -> tr("Neutros", "Neutrales", "Neutral")
    Attitude.ENEMY -> tr("Inimigos", "Enemigos", "Enemies")
}

fun Attitude.color(): Color = when (this) {
    Attitude.ALLY -> Brand.Ether
    Attitude.FRIEND -> Brand.Green
    Attitude.NEUTRAL -> Color(0xFFD9C48F)
    Attitude.ENEMY -> Brand.Red
}

fun DeedKind.icon(): ImageVector = when (this) {
    DeedKind.BATTLE -> Icons.Rounded.Whatshot
    DeedKind.MESSAGE -> Icons.AutoMirrored.Rounded.Chat
    DeedKind.MERCENARY -> Icons.Rounded.LocalBar
    DeedKind.RETINUE -> Icons.Rounded.Groups
    DeedKind.ITEM -> Icons.Rounded.Storefront
    DeedKind.CHOICE -> Icons.Rounded.QuestionAnswer
    DeedKind.XP -> Icons.Rounded.FitnessCenter
}

fun DeedKind.color(): Color = when (this) {
    DeedKind.BATTLE -> Brand.Ember
    DeedKind.MESSAGE, DeedKind.CHOICE -> Brand.Ether
    else -> Brand.Gold
}

/** A recompensa de uma vitória, em poucas palavras. */
fun gainsText(d: Deed): String = d.prizes.filter { it.short.isNotEmpty() || it.amount > 0 }.joinToString(" · ") { it.short.ifEmpty { if (it.kind == "xp") "${it.amount} xp" else crowns(it.amount) } }

fun Replay.label(): String = if (this == Replay.ONCE) tr("Só uma vez", "Una sola vez", "One time only") else tr("Rejogável", "Repetible", "Replayable")

fun Replay.help(): String = when (this) {
    Replay.ALWAYS -> tr("Fica aberta: jogue quantas vezes quiser, e cada vitória paga a recompensa.", "Sigue abierta: juégala cuantas veces quieras, y cada victoria paga la recompensa.", "Stays open: play it as often as you like, and every victory pays the reward.")
    Replay.SERIES -> tr("Faz parte de uma série: vencida a última rodada, ela recomeça da primeira.", "Forma parte de una serie: al ganar la última ronda, vuelve a empezar desde la primera.", "Part of a series: once the last round is won, it starts again from the first.")
    Replay.ONCE -> tr("Depois da vitória, não aparece mais.", "Tras la victoria, no vuelve a aparecer.", "After the victory it does not come back.")
}

fun Replay.color(): Color = if (this == Replay.ONCE) Brand.Gold else Brand.Ether

fun goalText(m: BattleMap): String = when (m.victory.lowercase()) {
    "pitched battle" -> tr("Elimine todas as tropas inimigas", "Elimina todas las tropas enemigas", "Eliminate every enemy troop")
    "assassins" -> tr("Mate os heróis inimigos e proteja o seu", "Mata a los héroes enemigos y protege al tuyo", "Kill the enemy heroes and protect yours")
    "kill armies" -> tr("Depois do prazo, perde quem ficar sem tropas", "Tras el plazo, pierde quien se quede sin tropas", "After the deadline, whoever has no troops loses")
    "fortress" -> tr("Depois do prazo, perde quem ficar sem castelo", "Tras el plazo, pierde quien se quede sin castillo", "After the deadline, whoever has no keep loses")
    "razefest" -> tr("Destrua mais construções que os outros até o fim do tempo", "Destruye más construcciones que los demás antes de que acabe el tiempo", "Raze more buildings than anyone before time runs out")
    "slugfest" -> tr("Mate mais tropas que os outros até o fim do tempo", "Mata más tropas que los demás antes de que acabe el tiempo", "Kill more troops than anyone before time runs out")
    "king of the castle" -> tr("Tenha primeiro um castelo de nível 5", "Ten antes que nadie un castillo de nivel 5", "Be the first to own a level 5 keep")
    else -> if (m.castles) tr("Destrua as construções de todos os inimigos", "Destruye las construcciones de todos los enemigos", "Destroy every enemy's buildings") else tr("Derrote todas as tropas inimigas", "Derrota a todas las tropas enemigas", "Defeat every enemy troop")
}

fun ItemSlot.label(): String = when (this) {
    ItemSlot.WEAPON -> tr("Arma", "Arma", "Weapon")
    ItemSlot.ARMOR -> tr("Armadura", "Armadura", "Armour")
    ItemSlot.CLOAK -> tr("Manto", "Manto", "Cloak")
    ItemSlot.SHIELD -> tr("Escudo", "Escudo", "Shield")
    ItemSlot.RING -> tr("Anel", "Anillo", "Ring")
    ItemSlot.HEAD -> tr("Cabeça", "Cabeza", "Head")
    ItemSlot.BANNER -> tr("Estandarte", "Estandarte", "Banner")
    ItemSlot.BOOTS -> tr("Botas", "Botas", "Boots")
    ItemSlot.TRINKET -> tr("Amuleto", "Amuleto", "Trinket")
}

private fun bonusText(b: Bonus, v: Int): String {
    val n = if (v > 0) "+$v" else "$v"
    return when (b) {
        Bonus.COMBAT -> tr("$n de combate", "$n de combate", "$n combat")
        Bonus.DAMAGE -> tr("$n de dano", "$n de daño", "$n damage")
        Bonus.ARMOR -> tr("$n de armadura", "$n de armadura", "$n armour")
        Bonus.LIFE -> tr("$n de vida", "$n de vida", "$n life")
        Bonus.MANA -> tr("$n de mana", "$n de maná", "$n mana")
        Bonus.SPEED -> tr("$n de velocidade", "$n de velocidad", "$n speed")
        Bonus.LIFE_REGEN -> tr("$n% de regeneração de vida", "$n% de regeneración de vida", "$n% life regeneration")
        Bonus.MANA_REGEN -> tr("$n% de regeneração de mana", "$n% de regeneración de maná", "$n% mana regeneration")
        Bonus.RESIST -> tr("$n de resistência", "$n de resistencia", "$n resistance")
        Bonus.MORALE -> tr("$n de moral das tropas", "$n de moral de las tropas", "$n troop morale")
        Bonus.COMMAND -> tr("$n no raio de comando", "$n al radio de mando", "$n command radius")
        Bonus.ATTACK_SPEED -> tr("${n}0% de rapidez no ataque", "${n}0% de rapidez de ataque", "${n}0% attack speed")
        Bonus.SPELL -> tr("$n% de chance de conjurar", "$n% de probabilidad de conjurar", "$n% casting chance")
        Bonus.VAMPIRE -> tr("Vida roubada a cada golpe ($n)", "Roba vida en cada golpe ($n)", "Steals life with each hit ($n)")
        Bonus.CRIT -> tr("$n% de golpe forte", "$n% de golpe fuerte", "$n% strong hit")
        Bonus.VIEW -> tr("$n de visão para todos", "$n de visión para todos", "$n vision for everyone")
        Bonus.SPELL_RANGE -> tr("$n% de alcance das magias", "$n% de alcance de hechizos", "$n% spell range")
        Bonus.THRIFT -> tr("−$v% no custo das magias", "−$v% en el coste de hechizos", "−$v% spell cost")
        Bonus.NO_POISON -> tr("Imune a veneno", "Inmune al veneno", "Immune to poison")
        Bonus.NO_DISEASE -> tr("Imune a doença", "Inmune a la enfermedad", "Immune to disease")
        Bonus.GUARD_PIERCE -> tr("$n% contra perfuração", "$n% contra perforación", "$n% against piercing")
        Bonus.GUARD_ICE -> tr("$n% contra gelo", "$n% contra hielo", "$n% against cold")
        Bonus.GUARD_ELECTRIC -> tr("$n% contra raios", "$n% contra rayos", "$n% against electricity")
        Bonus.GUARD_FIRE -> tr("$n% contra fogo", "$n% contra fuego", "$n% against fire")
        Bonus.GUARD_MAGIC -> tr("$n% contra magia", "$n% contra magia", "$n% against magic")
        Bonus.GUARD_CRUSH -> tr("$n% contra esmagamento", "$n% contra aplastamiento", "$n% against crushing")
        Bonus.ASSASSIN -> tr("$n% de matar com um golpe", "$n% de matar de un golpe", "$n% to kill in one blow")
        Bonus.DISCOUNT -> tr("$n de comércio", "$n de comercio", "$n trading")
        Bonus.GUARD_SLASH -> tr("$n% contra corte", "$n% contra corte", "$n% against slashing")
    }
}

/** O que os poderes fazem no Etheria. */
fun powersText(catalog: Catalog, powers: List<Power>): String = powersText(catalog, Gear.powers(powers))

fun powersText(catalog: Catalog, p: Powers): String = (
    Bonus.entries.filter { p.bonus[it.ordinal] != 0 }.map { bonusText(it, p.bonus[it.ordinal]) } +
        p.skills.map { (skill, n) -> (if (n > 0) "+$n " else "$n ") + catalog.skillName(skill) } +
        p.casts.map { (spell, chance) -> catalog.spell(spell).first.let { tr("$chance% de conjurar $it ao acertar", "$chance% de conjurar $it al golpear", "$chance% to cast $it on a hit") } }
    ).joinToString(" · ")

/** O nome da tropa no idioma atual. */
fun unitName(catalog: Catalog?, code: String): String = gameName(catalog?.unit(code)?.name ?: code)

fun crowns(n: Int): String = tr(if (n == 1) "1 coroa" else "$n coroas", if (n == 1) "1 corona" else "$n coronas", if (n == 1) "1 crown" else "$n crowns")
fun days(n: Int): String = tr(if (n == 1) "1 dia" else "$n dias", if (n == 1) "1 día" else "$n días", if (n == 1) "1 day" else "$n days")
fun date(time: Int): String = tr("Dia ${time % 365 + 1} de ${3800 + time / 365}", "Día ${time % 365 + 1} de ${3800 + time / 365}", "Day ${time % 365 + 1}, ${3800 + time / 365}")
fun episodeText(s: CampaignState): String = (s.vars["global_episode"] ?: 0).let { if (it >= 8) tr("História concluída", "Historia completada", "Story complete") else tr("Episódio ${it + 1} de 8", "Episodio ${it + 1} de 8", "Episode ${it + 1} of 8") }
