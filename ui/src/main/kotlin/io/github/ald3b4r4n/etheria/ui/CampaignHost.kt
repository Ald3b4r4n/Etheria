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
import io.github.ald3b4r4n.etheria.core.campaign.Episode
import io.github.ald3b4r4n.etheria.core.campaign.Outcome
import io.github.ald3b4r4n.etheria.core.campaign.Pending
import kotlin.random.Random
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** As três campanhas guardadas e a que está aberta. Toda mudança é gravada na hora. */
class CampaignHost(private val app: AppState, scope: CoroutineScope) {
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
        _slot.value = slot
        app.platform.settings.set("campaign", slot)
    }

    fun begin(slot: Int, name: String, race: Int, level: Level) {
        val rules = _rules.value ?: return
        work.saves.clear(Campaign.saveSlot(slot))
        put(slot, rules.begin(name.trim(), race, level, Random.nextInt(1, 1_000_000)))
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

    fun play(episode: String) {
        _episode.value = _rules.value?.data?.episode(episode)
        app.platform.playVoice(_episode.value?.voice)
    }

    fun episodeOver() {
        _episode.value = null
        app.platform.playVoice(null)
    }

    fun turnBack() {
        _ambush.value = null
    }

    // ---- batalha

    fun fight(plan: BattlePlan, party: List<Int>, troops: Map<String, Int>, trap: Pending?) = app.launch {
        val slot = _slot.value
        work.saves.clear(Campaign.saveSlot(slot))
        update { c, s -> c.fight(s, plan, party, troops, slot, IniFile(work.match), trap) }
        _ambush.value = null
    }

    /** O save mais novo da batalha interrompida desta campanha. */
    fun interrupted(): SavedGame? = work.saves.latest(Campaign.saveSlot(_slot.value))

    fun resume(save: SavedGame) = app.launch { work.writeLoad(save.slot) }

    fun giveUp() {
        act { c, s -> c.giveUp(s) }
        work.saves.clear(Campaign.saveSlot(_slot.value))
    }

    val catalog: Catalog? get() = (app.platform.dataState.value as? DataState.Ready)?.catalog
}
