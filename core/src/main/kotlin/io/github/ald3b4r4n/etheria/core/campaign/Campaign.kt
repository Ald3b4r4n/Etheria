package io.github.ald3b4r4n.etheria.core.campaign

import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.Hero
import io.github.ald3b4r4n.etheria.core.IniFile
import io.github.ald3b4r4n.etheria.core.Level
import io.github.ald3b4r4n.etheria.core.HeroBook
import io.github.ald3b4r4n.etheria.core.MapSeat
import io.github.ald3b4r4n.etheria.core.Pack
import java.util.zip.CRC32
import kotlin.random.Random

/** O que mudou numa jogada, para a tela contar. */
data class Outcome(
    val state: CampaignState,
    /** Vitória ou derrota de uma batalha; nulo para o resto. */
    val won: Boolean? = null,
    val deed: Deed? = null,
    val prizes: List<Prize> = emptyList(),
    /** Raça e quanto a relação mudou. */
    val shifts: List<Pair<Int, Int>> = emptyList(),
    val levels: Int = 0,
    val fallen: List<Soldier> = emptyList(),
    val note: Note? = null,
    /** Emboscada no caminho: a batalha a travar antes de chegar. */
    val ambush: Pending? = null,
)

/** Um lado da batalha, já com a dificuldade aplicada. */
data class Foe(
    val seat: Int, val race: Int, val team: Int, val ai: Int, val level: Int, val march: Boolean,
    val noHero: Boolean, val heroLevel: Int, val heroName: String, val resources: Int, val points: Int,
)

data class BattlePlan(
    val deed: Deed, val map: BattleMap, val file: String, val points: Int, val army: Boolean,
    val mine: MapSide?, val myTeam: Int, val myResources: Int, val foes: List<Foe>, val stars: Int,
)

/** Se uma batalha volta depois da vitória: fica sempre aberta, recomeça com a série de que faz parte, ou é uma vez só. */
enum class Replay { ALWAYS, SERIES, ONCE }

/** As regras da campanha (docs/REGRAS.md). Não guarda nada: cada jogada recebe um estado e devolve o próximo. */
class Campaign(val data: CampaignData, private val catalog: Catalog) {

    fun begin(name: String, race: Int, level: Level, seed: Int, cls: String = HeroBook.FIRST): CampaignState {
        val s = CampaignState(Hero.create(name, Relations.LETTERS[race].toString(), cls), race, level, seed, vars = data.globals, journal = listOf(Entry(0, "", "prologue")))
        return arrive(s, CampaignData.START)
    }

    // ---- condições

    private fun key(id: String, place: String) = if (id in data.globals) id else "$place/$id"

    fun variable(s: CampaignState, id: String, place: String = s.place): Int = s.vars[key(id, place)] ?: data.globals[id] ?: data.places[place]?.variables?.get(id) ?: 0

    fun holds(s: CampaignState, rules: List<Rule>, place: String = s.place): Boolean = rules.all { r ->
        val v = when (r.kind) {
            "check" -> variable(s, r.id, place)
            "diplomacy" -> s.relation(r.side)
            else -> return@all true
        }
        when (r.op) {
            "eq" -> v == r.value
            "ne" -> v != r.value
            "gt" -> v > r.value
            "ge" -> v >= r.value
            "lt" -> v < r.value
            "le" -> v <= r.value
            else -> true
        }
    }

    private fun apply(s: CampaignState, d: Deed, won: Boolean, place: String): CampaignState {
        val kind = if (won) "victory" else "defeat"
        var vars = s.vars
        for (r in d.rules) if (r.kind == kind) {
            val k = key(r.id, place)
            val old = variable(s.copy(vars = vars), r.id, place)
            vars = vars + (k to if (r.op == "add") old + r.value else r.value)
        }
        return s.copy(vars = vars)
    }

    /**
     * A conta do original: soma a mudança e, se ainda não chegou ao limite, soma de novo até ele. O limite
     * só vale na direção da mudança e nunca desfaz o que já passou dele.
     */
    fun shifted(relation: Int, d: Shift): Int {
        val v = relation + d.by
        val max = d.max ?: v
        val min = d.min ?: v
        return if (d.by > 0 && max > v) minOf(v + d.by, max) else if (d.by < 0 && min < v) maxOf(v + d.by, min) else v
    }

    private fun shift(s: CampaignState, all: List<Shift>): Pair<CampaignState, List<Pair<Int, Int>>> {
        val r = s.relations.toMutableList()
        for (d in all) if (d.side in r.indices) r[d.side] = shifted(r[d.side], d)
        return s.copy(relations = r) to r.indices.filter { r[it] != s.relations[it] }.map { it to r[it] - s.relations[it] }
    }

    // ---- mapa

    fun open(s: CampaignState, place: String): Boolean = data.places[place]?.let { holds(s, it.rules, place) } == true

    /** Chegar mostra o lugar e os vizinhos que já podem aparecer; quando a história anda, também os dos lugares por onde se passou. */
    private fun arrive(s: CampaignState, place: String): CampaignState = look(s.copy(place = place, visited = s.visited + place))

    private fun look(s: CampaignState): CampaignState = s.copy(known = s.known + s.visited + s.visited.flatMap { v -> data.roads(v).map { it.to } }.filter { open(s, it) })

    fun roads(s: CampaignState): List<Road> = data.roads(s.place).filter { it.to in s.known && open(s, it.to) }

    fun deeds(s: CampaignState, place: String = s.place): List<Deed> = data.places[place]?.deeds.orEmpty().mapNotNull { data.deeds[it] }.filter { holds(s, it.rules, place) }

    /** O arquivo marca as que ficam abertas. As rodadas do torneio não têm a marca, mas a última devolve a conta à primeira. */
    fun replay(place: String, d: Deed): Replay {
        if (d.replayable) return Replay.ALWAYS
        fun goal(x: Deed, id: String) = x.rules.lastOrNull { it.kind == "victory" && it.op == "assign" && it.id == id }?.value
        val first = d.rules.firstOrNull { it.kind == "check" && it.op == "eq" && goal(d, it.id) != null } ?: return Replay.ONCE
        val rounds = data.places[place]?.deeds.orEmpty().mapNotNull { data.deeds[it] }.filter { it.kind == DeedKind.BATTLE }
        var at = goal(d, first.id)
        repeat(rounds.size) {
            if (at == first.value) return Replay.SERIES
            at = rounds.firstOrNull { x -> x.rules.any { it.kind == "check" && it.op == "eq" && it.id == first.id && it.value == at } }?.let { goal(it, first.id) }
        }
        return Replay.ONCE
    }

    /** As batalhas que dá para repetir agora, nos lugares por onde o herói já passou. */
    fun replays(s: CampaignState): List<Pair<Place, Deed>> = data.places.values.filter { it.code in s.visited }
        .flatMap { p -> deeds(s, p.code).filter { it.kind == DeedKind.BATTLE && replay(p.code, it) != Replay.ONCE }.map { p to it } }

    /** A dica do momento, da mais vaga à mais direta. */
    fun hint(s: CampaignState): List<String> = data.hints.firstOrNull { holds(s, it.rules) }?.texts.orEmpty()

    fun travel(s: CampaignState, to: String): Outcome {
        val road = roads(s).firstOrNull { it.to == to } ?: return Outcome(s)
        val origin = data.places.getValue(s.place)
        val target = data.places.getValue(to)
        var now = s.copy(veterans = emptyList())
        val traps = origin.leaving.map { it to origin } + target.entering.map { it to target }
        for ((code, where) in traps) {
            val d = data.ambushes[code] ?: continue
            if (d.map !in data.maps || !holds(now, d.rules, where.code)) continue
            val chance = d.chances.getOrElse(attitude(now.relation(where.owner)).ordinal) { 0 }
            val (rolled, roll) = roll(now, 100)
            now = rolled
            if (roll + 1 <= chance) {
                val p = Pending(code, s.place, to, road.days, seedOf(now), emptyList())
                return Outcome(now, deed = d, ambush = p)
            }
        }
        return Outcome(arrive(now.copy(time = now.time + road.days), to))
    }

    // ---- sorteios: sempre os mesmos para o mesmo estado

    private fun roll(s: CampaignState, sides: Int): Pair<CampaignState, Int> = s.copy(rolls = s.rolls + 1) to Random(s.seed * 1_000_003L + s.rolls).nextInt(sides)

    private fun seedOf(s: CampaignState) = Random(s.seed * 7919L + s.rolls * 31L + s.time).nextInt(1, 1_000_000)

    /** Lojas e tavernas mudam a cada dia, não a cada visita. */
    private fun daily(s: CampaignState, d: Deed) = Random(CRC32().apply { update("${d.code}/${s.seed}/${s.time}".toByteArray()) }.value)

    private fun <T> weighted(r: Random, all: List<T>, weight: (T) -> Int): T? {
        val sum = all.sumOf { weight(it).coerceAtLeast(1) }
        if (sum <= 0) return null
        var n = r.nextInt(sum)
        return all.first { x -> n -= weight(x).coerceAtLeast(1); n < 0 }
    }

    // ---- lojas, tavernas, treino

    fun owns(s: CampaignState, item: Int) = item in s.pack || item in s.worn

    fun goods(s: CampaignState, d: Deed): List<Pair<Item, Int>> {
        val r = daily(s, d)
        val luck = r.nextInt(100) + 1
        val out = ArrayList<Item>()
        for (o in d.offers) {
            val pick = if (o.random) weighted(r, data.items.values.filter { it.quality in o.min..o.max && it.quality in 1..3 && it !in out }) { it.rarity } else data.items[o.index]
            if (pick != null && luck <= o.chance) out += pick
        }
        return out.filter { !owns(s, it.id) }.map { it to it.value * d.buyRate / 100 }
    }

    fun buy(s: CampaignState, d: Deed, item: Int): CampaignState {
        val (i, price) = goods(s, d).firstOrNull { it.first.id == item } ?: return s
        return if (price > s.crowns || s.pack.size >= PACK) s else s.copy(crowns = s.crowns - price, pack = s.pack + i.id)
    }

    fun sellPrice(d: Deed, i: Item) = i.value * d.sellRate / 100

    fun sell(s: CampaignState, d: Deed, item: Int): CampaignState {
        val i = data.items[item] ?: return s
        return if (item !in s.pack || d.sellRate <= 0) s else s.copy(crowns = s.crowns + sellPrice(d, i), pack = s.pack - item)
    }

    /** Veste o item; o que estava no lugar volta para a mochila. */
    fun wear(s: CampaignState, item: Int): CampaignState {
        val i = data.items[item] ?: return s
        if (item !in s.pack) return s
        val slot = ItemSlot.of(i)
        val same = s.worn.filter { w -> data.items[w]?.let(ItemSlot::of) == slot }
        val out = if (same.size >= slot.room) same.take(same.size - slot.room + 1) else emptyList()
        return s.copy(worn = s.worn - out.toSet() + item, pack = s.pack - item + out)
    }

    fun unwear(s: CampaignState, item: Int): CampaignState = if (item !in s.worn || s.pack.size >= PACK) s else s.copy(worn = s.worn - item, pack = s.pack + item)

    fun drop(s: CampaignState, item: Int): CampaignState = s.copy(pack = s.pack - item)

    fun bands(s: CampaignState, d: Deed): List<Band> {
        val r = daily(s, d)
        val luck = r.nextInt(100) + 1
        val out = ArrayList<Band>()
        for (o in d.offers) {
            val pick = if (o.random) weighted(r, data.bands.values.filter { (o.side < 0 || it.race == o.side) && it.quality in o.min..o.max && it !in out }) { it.rarity } else data.bands[o.index]
            if (pick != null && luck <= o.chance && pick !in out) out += pick
            if (out.size == 2) break
        }
        return out.filter { it.id !in s.bands }
    }

    fun hire(s: CampaignState, d: Deed, band: Int): CampaignState {
        val b = bands(s, d).firstOrNull { it.id == band } ?: return s
        return if (b.cost > s.crowns || s.bands.size >= BANDS) s else s.copy(crowns = s.crowns - b.cost, bands = s.bands + b.id)
    }

    /** A tropa oferecida para o séquito, com o nome que ela terá. */
    fun recruit(s: CampaignState, d: Deed): Soldier? = d.recruit?.let { u ->
        val r = daily(s.copy(time = s.time + s.retinue.size), d)
        Soldier(u.code, u.level, 0, if (u.nameSet >= 0) data.name(u.nameSet, r::nextInt).orEmpty() else u.name)
    }

    fun enlist(s: CampaignState, d: Deed): Outcome {
        val who = recruit(s, d) ?: return Outcome(s)
        if (d.cost > s.crowns || s.retinue.size >= RETINUE) return Outcome(s)
        return Outcome(look(apply(s.copy(crowns = s.crowns - d.cost, retinue = s.retinue + who), d, true, s.place)), deed = d)
    }

    fun train(s: CampaignState, d: Deed, times: Int): Outcome {
        if (times <= 0 || d.cost <= 0 || d.cost * times > s.crowns) return Outcome(s)
        val hero = s.hero.gain(times * 10)
        return Outcome(s.copy(crowns = s.crowns - d.cost * times, hero = hero), deed = d, levels = hero.level - s.hero.level)
    }

    fun choose(s: CampaignState, d: Deed, option: Int): Outcome {
        val note = d.notes.firstOrNull { it.kind == "choice$option" }
        var now = apply(s, d, option == 1, s.place)
        val (shiftedState, shifts) = shift(now, d.shifts.filter { it.choice == null || it.choice == option })
        now = shiftedState
        if (note != null) now = now.copy(journal = now.journal + Entry(now.time, d.code, note.kind))
        return Outcome(look(now.copy(time = now.time + 1)), deed = d, shifts = shifts, note = note)
    }

    // ---- séquito

    fun dismiss(s: CampaignState, index: Int) = s.copy(retinue = s.retinue.filterIndexed { i, _ -> i != index })

    fun promote(s: CampaignState, index: Int): CampaignState {
        val v = s.veterans.getOrNull(index) ?: return s
        return if (s.retinue.size >= RETINUE) s else s.copy(retinue = s.retinue + v, veterans = s.veterans.filterIndexed { i, _ -> i != index })
    }

    // ---- trapaças

    /** Põe o item na mochila, sem pagar. */
    fun give(s: CampaignState, item: Int): CampaignState = if (item !in data.items || owns(s, item) || s.pack.size >= PACK) s else s.copy(pack = s.pack + item)

    /** Tira o item de onde ele estiver. */
    fun take(s: CampaignState, item: Int): CampaignState = s.copy(pack = s.pack - item, worn = s.worn - item)

    /** Troca o herói e o povo que ele comanda. */
    fun reborn(s: CampaignState, race: Int): CampaignState = s.copy(race = race, hero = if (s.hero.cls.isEmpty()) s.hero else s.hero.recast(Relations.LETTERS[race].toString(), s.hero.cls))

    /** Muda como os povos [sides] veem o herói; caminhos que dependiam disso aparecem na hora. */
    fun regard(s: CampaignState, sides: Collection<Int>, value: Int): CampaignState =
        look(s.copy(relations = s.relations.mapIndexed { i, old -> if (i in sides) value.coerceIn(-REGARD, REGARD) else old }))

    // ---- batalha

    private fun relative(v: Int) = v.coerceIn(1, 6)

    /** O que espera o jogador: mapa, adversários e quantos pontos de exército ele tem. */
    fun plan(s: CampaignState, d: Deed, seed: Int = seedOf(s)): BattlePlan? {
        val map = data.maps[d.map] ?: return null
        val easy = s.level.ordinal
        val seats: List<MapSeat> = if (map.random) List(maxOf(2, map.sides.size)) { MapSeat(it) } else catalog.map("${map.file}.SCN")?.seats?.takeIf { it.isNotEmpty() } ?: return null
        val file = if (map.random) "random:${map.size},${map.terrain},${map.temples},${map.animals},${map.resources},${seats.size},$seed" else catalog.map("${map.file}.SCN")!!.file
        val r = Random(seed)
        val sides = map.sides.associateBy { it.id }
        fun team(seat: MapSeat) = (sides[seat.id]?.team ?: seat.team).let { if (it == 0) 100 + seat.id else it }
        fun money(seat: MapSeat) = MONEY[(sides[seat.id]?.resources ?: seat.resources).coerceIn(0, 4)]
        val me = seats.firstOrNull { it.id == 0 } ?: return null
        val foes = seats.filter { it.id != 0 }.map { seat ->
            val side = sides[seat.id]
            val base = when {
                side?.ai != null -> side.ai
                map.random -> relative(easy + 1 + (side?.relativeAi ?: 0))
                seat.ai == 0 || seat.ai == 7 -> seat.ai
                else -> relative(seat.ai + (side?.relativeAi ?: 0) + easy - 1)
            }
            val ai = if (!map.castles && base != 0) 7 else base
            val race = (side?.race ?: seat.race).let { if (it in 0..15) it else r.nextInt(16) }
            val hero = side?.hero
            val points = if (side?.noRetinue ?: seat.noRetinue) 0 else if (ai == 1) map.points / 2 else map.points
            Foe(
                seat.id, race, team(seat), ai, when (ai) { 0, 1 -> 0; 2, 3 -> 1; 4 -> 2; 7 -> easy; else -> 3 }, march = !map.castles || ai == 7,
                noHero = hero == null && (side?.noHero == true || seat.noHero),
                heroLevel = (hero?.level ?: (s.hero.level + (hero?.relative ?: (easy - 1)))).coerceIn(1, 50), heroName = hero?.name.orEmpty(),
                resources = money(seat), points = points,
            )
        }
        val myTeam = team(me)
        val rivals = foes.filter { it.team != myTeam }
        // No fácil o jogador leva mais gente; e quando enfrenta heróis de nível maior, também.
        val gap = rivals.filter { !it.noHero }.maxOfOrNull { it.heroLevel - s.hero.level }?.coerceIn(0, 10) ?: 0
        // Os pontos da trapaça valem também onde o mapa não dá nenhum.
        val army = !(sides[0]?.noRetinue ?: me.noRetinue) && map.points + s.army > 0
        val points = if (!army) 0 else s.army + if (map.points == 0) 0 else map.points + (if (easy == 0) 10 else if (easy == 1) 4 else 0) + gap
        val power = rivals.sumOf { f -> (if (f.ai == 0) 1.0 else 2.0 + f.level) + (if (f.noHero) 0.0 else (f.heroLevel - s.hero.level).coerceIn(-10, 20) / 10.0) }
        val friends = foes.count { it.team == myTeam && it.ai != 0 }
        val stars = (power / 2 - friends).toInt().coerceIn(0, 5)
        return BattlePlan(d, map, file, points, army, sides[0], myTeam, money(me), foes, stars)
    }

    fun points(code: String): Int = catalog.unit(code)?.points ?: 6

    /** As tropas da raça que dá para comprar com os pontos da batalha, das simples às fortes. */
    fun menu(s: CampaignState) = catalog.units.filter { s.race in it.races && it.points > 0 }.sortedWith(compareBy({ it.points }, { it.name }))

    /** O séquito que cabe nos pontos, na ordem em que está. */
    fun usual(s: CampaignState, plan: BattlePlan): List<Int> {
        var left = plan.points
        return s.retinue.indices.filter { i -> points(s.retinue[i].code).let { p -> (p <= left).also { if (it) left -= p } } }
    }

    /**
     * Começa a batalha: grava o match.ini e devolve o estado que espera o resultado. [party] são as posições
     * no séquito; [troops], quantas de cada tropa comum. Os pontos que sobram o motor gasta em tropas da raça.
     */
    fun fight(s: CampaignState, plan: BattlePlan, party: List<Int>, troops: Map<String, Int>, slot: Int, ini: IniFile, ambush: Pending? = null): CampaignState {
        val pending = (ambush ?: Pending(plan.deed.code, s.place, s.place, 0, plan.file.substringAfterLast(',').toIntOrNull() ?: seedOf(s), emptyList())).copy(party = party)
        val army = party.map { it + 1 to s.retinue[it] } + troops.flatMap { (code, n) -> List(n) { 0 to Soldier(code, 0, 0, "") } } +
            s.bands.mapNotNull { data.bands[it] }.flatMap { b -> b.units.flatMap { u -> List(u.number) { 0 to Soldier(u.code, u.level, 0, u.name) } } }
        val left = plan.points - party.sumOf { points(s.retinue[it].code) } - troops.entries.sumOf { points(it.key) * it.value }
        val m = plan.map
        ini.values.clear()
        ini.set("campaign", token(slot, pending))
        ini.set("slot", saveSlot(slot))
        ini.set("title", plan.deed.name)
        if ("${m.file.lowercase()}.txt" in data.briefings) ini.set("text", "${m.file}.txt")
        ini.set("map", plan.file)
        ini.set("seed", pending.seed)
        ini.set("scripted", true)
        ini.set("castles", m.castles)
        ini.set("wild", true)
        ini.set("heroes", true)
        ini.set("fog", m.fog && s.level != Level.EASY)
        ini.set("explored", !m.hidden)
        ini.set("victory", m.victory)
        side(ini, 0, "human", s.race, plan.myTeam, plan.myResources, maxOf(0, left))
        ini.set("p0.name", s.hero.name)
        ini.set("p0.nohero", false)
        ini.set("p0.level", s.level.ordinal)
        ini.set("p0.troops", Soldier.encode(army))
        for (f in plan.foes) {
            val p = "p${f.seat}"
            side(ini, f.seat, "ai", f.race, f.team, f.resources, f.points)
            ini.set("$p.level", f.level)
            ini.set("$p.mind", if (f.ai == 0) "still" else if (f.march) "march" else "normal")
            ini.set("$p.nohero", f.noHero)
            ini.set("$p.hero", f.heroLevel)
            ini.set("$p.heroname", f.heroName)
        }
        s.hero.copy(pack = Pack(Gear.places(data, s.worn), potions = s.hero.pack.potions)).write(ini, "hero.")
        val gifts = Gear.blessings(data, s)
        ini.set("hero.bonus", gifts.bonus.joinToString(","))
        ini.set("hero.gifts", gifts.skills.entries.joinToString(",") { "${it.key}:${it.value}" })
        ini.save()
        return s.copy(crowns = maxOf(0, s.crowns - plan.deed.entry), pending = pending, veterans = emptyList())
    }

    private fun side(ini: IniFile, i: Int, who: String, race: Int, team: Int, resources: Int, points: Int) {
        ini.set("p$i.ctl", who)
        ini.set("p$i.race", Relations.LETTERS[race])
        ini.set("p$i.team", team)
        ini.set("p$i.color", i)
        ini.set("p$i.resources", resources)
        ini.set("p$i.points", points)
    }

    fun token(slot: Int, p: Pending) = "$slot:${p.code}:${p.seed}"

    /** Aplica o result.ini; nulo se ele não é da batalha que esta campanha espera. */
    fun finish(s: CampaignState, slot: Int, result: IniFile): Outcome? {
        val p = s.pending ?: return null
        if (result.string("campaign") != token(slot, p)) return null
        // Um resultado gravado por uma versão antiga não fala de tudo: o resto fica como estava.
        val h = s.hero.reread(result, "hero.").copy(
            pack = if ("hero.potions" in result.values) Pack(potions = Pack.read(result, "hero.").potions) else s.hero.pack,
        )
        val back = Soldier.decode(result.string("retinue")).filter { it.first > 0 }.associate { it.first - 1 to it.second }
        val alive = s.retinue.mapIndexedNotNull { i, old -> if (i !in p.party) old else back[i]?.copy(name = old.name) }
        val fallen = p.party.filter { it !in back }.mapNotNull { s.retinue.getOrNull(it) }
        val won = result.bool("won")
        val veterans = if (won) Soldier.decode(result.string("veterans")).map { it.second } else emptyList()
        val geared = s.copy(hero = h, retinue = alive, bands = emptyList(), veterans = veterans).let { if ("hero.worn" in result.values) unpack(it, Pack.read(result, "hero.")) else it }
        return close(geared, p, won).let { it.copy(fallen = fallen, levels = it.state.hero.level - s.hero.level) }
    }

    /** O que o herói trouxe da batalha. O que não cabe na mochila, ou ele já tinha, vira coroas pela metade do valor. */
    private fun unpack(s: CampaignState, p: Pack): CampaignState {
        val worn = p.worn.filter { it in data.items }.distinct()
        var now = s.copy(worn = worn, pack = s.pack - worn.toSet())
        for (id in p.bag) {
            val item = data.items[id] ?: continue
            now = if (owns(now, id) || now.pack.size >= PACK) now.copy(crowns = now.crowns + item.value / 2) else now.copy(pack = now.pack + id)
        }
        return now
    }

    /** Desistir de uma batalha interrompida conta como derrota, mas o séquito volta como foi. */
    fun giveUp(s: CampaignState): Outcome = s.pending?.let { close(s.copy(bands = emptyList()), it, false) } ?: Outcome(s)

    private fun close(s: CampaignState, p: Pending, won: Boolean): Outcome {
        val d = data.deed(p.code) ?: return Outcome(s.copy(pending = null))
        val road = p.to != p.from
        // As variáveis de uma emboscada são do lugar que a declarou.
        val home = if (road && data.places[p.from]?.leaving?.contains(p.code) != true) p.to else p.from
        var now = apply(s.copy(pending = null), d, won, home)
        var shifts = emptyList<Pair<Int, Int>>()
        if (won) {
            for (r in d.prizes) now = when (r.kind) {
                "crowns" -> now.copy(crowns = now.crowns + r.amount)
                "xp" -> now.copy(hero = now.hero.gain(r.amount))
                "item" -> if (r.amount in data.items && !owns(now, r.amount)) now.copy(pack = now.pack + r.amount) else now
                "bonus" -> if (r.amount in now.blessings) now else now.copy(blessings = now.blessings + r.amount)
                else -> now
            }
            shift(now, d.shifts).let { (a, b) -> now = a; shifts = b }
        }
        val note = d.notes.firstOrNull { it.kind == if (won) "victory" else "defeat" }
        if (note != null) now = now.copy(journal = now.journal + Entry(now.time, d.code, note.kind))
        now = now.copy(hero = now.hero.copy(wins = now.hero.wins + if (won) 1 else 0, losses = now.hero.losses + if (won) 0 else 1), time = now.time + if (road && won) p.days else 1)
        return Outcome(if (road && won) arrive(now, p.to) else look(now), won, d, if (won) d.prizes else emptyList(), shifts, note = note, levels = now.hero.level - s.hero.level)
    }

    companion object {
        const val PACK = 30
        const val RETINUE = 8
        const val BANDS = 2
        const val SLOTS = 3

        /** Até onde vão as trapaças: relação com um povo, pontos de exército a mais e coroas. */
        const val REGARD = 20
        const val ARMY = 100
        const val CROWNS = 999_999
        private val MONEY = listOf(100, 250, 500, 1000, 2000)

        /** O começo do nome dos jogos salvos dentro das batalhas de uma campanha. */
        fun saveSlot(slot: Int) = "camp$slot"
    }
}
