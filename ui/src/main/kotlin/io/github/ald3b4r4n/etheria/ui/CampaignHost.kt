package io.github.ald3b4r4n.etheria.ui

import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.IniFile
import io.github.ald3b4r4n.etheria.core.Level
import io.github.ald3b4r4n.etheria.core.SavedGame
import io.github.ald3b4r4n.etheria.core.campaign.BattlePlan
import io.github.ald3b4r4n.etheria.core.campaign.Campaign
import io.github.ald3b4r4n.etheria.core.campaign.CampaignData
import io.github.ald3b4r4n.etheria.core.campaign.CampaignState
import io.github.ald3b4r4n.etheria.core.campaign.Deed
import io.github.ald3b4r4n.etheria.core.campaign.DeedKind
import io.github.ald3b4r4n.etheria.core.campaign.Episode
import io.github.ald3b4r4n.etheria.core.campaign.Outcome
import io.github.ald3b4r4n.etheria.core.campaign.Pending
import io.github.ald3b4r4n.etheria.core.campaign.Road
import io.github.ald3b4r4n.etheria.core.video.Movie
import kotlin.random.Random
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/**
 * Uma viagem em curso no mapa: de [from] pela estrada [road], começando em [start] (System.nanoTime) e levando
 * [span] milissegundos até [reach] do caminho (1 é a chegada; numa emboscada, para na metade).
 */
data class Trip(val from: String, val road: Road, val start: Long, val span: Int, val reach: Float) {
    fun at(now: Long): Float = ((now - start) / 1e6f / span).coerceIn(0f, 1f) * reach
}

/** As três campanhas guardadas e a que está aberta. Toda mudança é gravada na hora. */
class CampaignHost(private val app: AppState, private val scope: CoroutineScope) {
    private val work = app.platform.workspace

    /** As regras com os dados da cópia do jogador; nulo enquanto não foram lidos. */
    private val _rules = MutableStateFlow<Campaign?>(null)
    val rules: StateFlow<Campaign?> = _rules.asStateFlow()

    private val _error = MutableStateFlow<String?>(null)
    val error: StateFlow<String?> = _error.asStateFlow()

    private val _slots = MutableStateFlow(List(Campaign.SLOTS) { load(it + 1) })
    val slots: StateFlow<List<CampaignState?>> = _slots.asStateFlow()

    /** A posição aberta (1 a 3), ou 0 na lista. */
    private val _slot = MutableStateFlow(app.platform.settings.string("campaign", "0").toIntOrNull()?.takeIf { it in 1..Campaign.SLOTS } ?: 0)
    val slot: StateFlow<Int> = _slot.asStateFlow()

    /** O que acabou de acontecer, para a tela contar. */
    private val _outcome = MutableStateFlow<Outcome?>(null)
    val outcome: StateFlow<Outcome?> = _outcome.asStateFlow()

    /** Emboscada que fechou o caminho e espera a montagem do exército. */
    private val _ambush = MutableStateFlow<Pair<Deed, Pending>?>(null)
    val ambush: StateFlow<Pair<Deed, Pending>?> = _ambush.asStateFlow()

    /** A viagem que está sendo mostrada. Numa emboscada ela fica parada no caminho até o jogador decidir. */
    private val _trip = MutableStateFlow<Trip?>(null)
    val trip: StateFlow<Trip?> = _trip.asStateFlow()
    private var walk: Job? = null

    private val _episode = MutableStateFlow<Episode?>(null)
    val episode: StateFlow<Episode?> = _episode.asStateFlow()

    init {
        scope.launch {
            // Os textos são traduzidos na leitura: trocar de idioma lê de novo.
            combine(app.platform.dataState, app.language) { d, _ -> d }.collectLatest { d ->
                if (d !is DataState.Ready) {
                    _rules.value = null
                    return@collectLatest
                }
                _error.value = null
                runCatching { withContext(Dispatchers.IO) { Campaign(CampaignData.load(d.game), d.catalog) } }
                    .onSuccess {
                        _rules.value = it
                        reload()
                    }.onFailure { _error.value = it.message ?: it.toString() }
            }
        }
    }

    private fun file(slot: Int) = work.campaign(slot)
    private fun load(slot: Int) = runCatching { CampaignState.load(file(slot)) }.getOrNull()

    val state: CampaignState? get() = _slots.value.getOrNull(_slot.value - 1)

    private fun put(slot: Int, s: CampaignState?) {
        val stamped = s?.copy(stamp = System.currentTimeMillis())
        runCatching { if (stamped == null) file(slot).delete() else stamped.save(file(slot)) }.onFailure { app.toast(it.message ?: file(slot).name) }
        _slots.value = _slots.value.mapIndexed { i, old -> if (i == slot - 1) stamped else old }
    }

    /** O motor voltou: se deixou o resultado de uma batalha da campanha, ele entra na história. */
    fun reload() {
        val rules = _rules.value ?: return
        val result = IniFile(work.result)
        val from = result.string("campaign").substringBefore(':').toIntOrNull() ?: return
        val s = _slots.value.getOrNull(from - 1) ?: return
        val o = rules.finish(s, from, result) ?: return
        put(from, o.state)
        work.result.delete()
        work.saves.clear(Campaign.saveSlot(from))
        select(from)
        _outcome.value = o
    }

    private fun select(slot: Int) {
        halt()
        _slot.value = slot
        app.platform.settings.set("campaign", slot)
    }

    fun begin(slot: Int, name: String, race: Int, cls: String, level: Level, portrait: Int) {
        val rules = _rules.value ?: return
        work.saves.clear(Campaign.saveSlot(slot))
        put(slot, rules.begin(name.trim(), race, level, Random.nextInt(1, 1_000_000), cls).let { it.copy(hero = it.hero.copy(portrait = portrait)) })
        select(slot)
        play("Intro")
    }

    fun open(slot: Int) = select(slot)

    fun close() = select(0)

    fun delete(slot: Int) {
        put(slot, null)
        work.saves.clear(Campaign.saveSlot(slot))
        if (_slot.value == slot) select(0)
    }

    // ---- viagem

    /** Parte para um lugar vizinho. O dia, o lugar e a emboscada só mudam quando o marcador chega. */
    fun travel(to: String) {
        val rules = _rules.value ?: return
        val s = state ?: return
        if (_trip.value != null || s.pending != null) return
        val road = rules.roads(s).firstOrNull { it.to == to } ?: return
        val reach = if (rules.travel(s, to).ambush != null) 0.5f else 1f
        val span = (TRAVEL * reach).toInt()
        _trip.value = Trip(s.place, road, System.nanoTime(), span, reach)
        app.sound(if (road.sea) "sail" else "land")
        walk = scope.launch {
            delay(span.toLong())
            arrive()
        }
    }

    /** Toque no mapa durante a viagem: chega já. */
    fun hurry() {
        if (walk == null) return
        walk?.cancel()
        arrive()
    }

    private fun arrive() {
        walk = null
        val t = _trip.value ?: return
        act(show = false) { r, now -> r.travel(now, t.road.to) }
        if (_ambush.value == null) _trip.value = null
        else {
            _trip.value = t.copy(start = System.nanoTime() - t.span * 1_000_000L) // parado onde a emboscada o pegou
            app.sound("ambush")
        }
    }

    private fun halt() {
        walk?.cancel()
        walk = null
        _trip.value = null
    }

    /** O som que o original toca ao abrir cada tipo de ação. */
    fun announce(d: Deed) = app.sound(
        when (d.kind) {
            DeedKind.BATTLE -> "battle"
            DeedKind.MESSAGE, DeedKind.CHOICE -> "message"
            DeedKind.MERCENARY -> "tavern"
            DeedKind.RETINUE -> "retinue"
            DeedKind.ITEM -> "merchant"
            DeedKind.XP -> "xp"
        },
    )

    fun update(change: (Campaign, CampaignState) -> CampaignState) {
        val rules = _rules.value ?: return
        val s = state ?: return
        val next = change(rules, s)
        if (next != s) put(_slot.value, next)
    }

    /** Uma jogada com consequências para contar. */
    fun act(show: Boolean = true, move: (Campaign, CampaignState) -> Outcome) {
        var o: Outcome? = null
        update { c, s -> move(c, s).also { o = it }.state }
        val done = o ?: return
        val trap = done.ambush
        if (trap != null) _ambush.value = done.deed!! to trap else if (show) _outcome.value = done
    }

    /** Fecha o relato; se a vitória revelou um episódio, ele vem em seguida. */
    fun told() {
        val next = _outcome.value?.prizes?.firstOrNull { it.episode.isNotEmpty() }
        _outcome.value = null
        if (next != null) play(next.episode)
    }

    /** A cena da história: o vídeo dela ou, se a pasta Video não veio na cópia, o texto com a narração. */
    fun play(episode: String) {
        val game = (app.platform.dataState.value as? DataState.Ready)?.game ?: return
        val movie = Movie.of(game, episode.substringBeforeLast('.'))
        if (movie != null) return app.watch(listOf(movie))
        _episode.value = _rules.value?.data?.episode(episode)
        app.platform.playVoice(_episode.value?.voice)
    }

    fun episodeOver() {
        _episode.value = null
        app.platform.playVoice(null)
    }

    fun turnBack() {
        _ambush.value = null
        halt()
    }

    // ---- batalha

    fun fight(plan: BattlePlan, party: List<Int>, troops: Map<String, Int>, trap: Pending?) = app.launch(portraitOf(_slot.value)) {
        val slot = _slot.value
        work.saves.clear(Campaign.saveSlot(slot))
        update { c, s -> c.fight(s, plan, party, troops, slot, IniFile(work.match), trap) }
        _ambush.value = null
        halt()
    }

    /** O save mais novo da batalha interrompida desta campanha. */
    fun interrupted(): SavedGame? = work.saves.latest(Campaign.saveSlot(_slot.value))

    fun resume(save: SavedGame) = app.launch(portraitOf((1..Campaign.SLOTS).firstOrNull { save.slot.startsWith(Campaign.saveSlot(it) + "-") } ?: _slot.value)) { work.writeLoad(save.slot) }

    private fun portraitOf(slot: Int) = _slots.value.getOrNull(slot - 1)?.hero?.portrait ?: -1

    fun giveUp() {
        act { c, s -> c.giveUp(s) }
        work.saves.clear(Campaign.saveSlot(_slot.value))
    }

    val catalog: Catalog? get() = (app.platform.dataState.value as? DataState.Ready)?.catalog

    private companion object {
        /** Milissegundos de uma viagem inteira: o tempo dos sons Land.wav e Sail.wav. O original desliza em 1000. */
        const val TRAVEL = 1800
    }
}
