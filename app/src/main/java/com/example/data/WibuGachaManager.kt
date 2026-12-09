package com.example.data

import android.content.Context
import com.example.ai.AmadeusMood
import com.example.ai.MoodEvents
import com.example.services.TimeSolarCalculator
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.serialization.json.Json
import kotlin.random.Random

data class WibuPullResult(
    val card: WibuLawCard,
    val isNew: Boolean
)

data class GachaState(
    val loaded: Boolean = false,
    val tokens: Int = WibuGachaManager.TOKENS_START,
    val ownedById: Map<Int, Int> = emptyMap(),
    val poolById: Map<Int, Int> = emptyMap(),
    val dayClaimed: Long = 0L,
    val moodScalePct: Int = 100,
    val moodDailyCap: Int = WibuGachaManager.DEFAULT_MOOD_DAILY_CAP,
    val moodDay: Long = 0L,
    val moodGainToday: Int = 0
) {
    val ownedKinds: Int get() = ownedById.values.count { it > 0 }
    val totalOwned: Int get() = ownedById.values.sum()
    fun countOf(cardId: Int): Int = ownedById[cardId] ?: 0
    fun rarityTotal(cards: List<WibuLawCard>, rarity: WibuRarity): Int =
        cards.filter { it.rarity == rarity }.sumOf { countOf(it.id) }
}

class WibuGachaManager(
    private val context: Context,
    private val prefsRepo: AppPreferencesRepo
) {
    companion object {
        const val TOKENS_START = 20000
        const val PULL_COST = 200
        const val MULTI_PULL = 8
        const val DAILY_TOKENS = 400
        const val AI_TOKENS_MAX = 50
        const val MERGE_NEED = 3
        const val UR_RATEUP_BP = 6000
        const val DEFAULT_MOOD_DAILY_CAP = 1000

        const val MOOD_EXIT_ANGRY = -20
        const val MOOD_EXIT_SAD = -10
        const val MOOD_EXIT_HAPPY = 10
        const val MOOD_MAKEUP = 20
        const val MOOD_CHEER = 20
        const val MOOD_HAPPY_GAIN = 30
    }

    private val json = Json { ignoreUnknownKeys = true }
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val mutex = Mutex()

    private val _state = MutableStateFlow(GachaState())
    val state: StateFlow<GachaState> = _state.asStateFlow()

    init {
        MoodEvents.onExit { mood ->
            val delta = when (mood) {
                AmadeusMood.ANGRY -> MOOD_EXIT_ANGRY
                AmadeusMood.SAD -> MOOD_EXIT_SAD
                AmadeusMood.HAPPY -> MOOD_EXIT_HAPPY
                else -> 0
            }
            if (delta != 0) scope.launch { applyMoodDelta(delta) }
        }
        MoodEvents.onChange { from, to ->
            val delta = when {
                from == AmadeusMood.ANGRY && to != AmadeusMood.ANGRY -> MOOD_MAKEUP
                from == AmadeusMood.SAD && (to == AmadeusMood.HAPPY || to == AmadeusMood.SHY) -> MOOD_CHEER
                to == AmadeusMood.HAPPY -> MOOD_HAPPY_GAIN
                else -> 0
            }
            if (delta != 0) scope.launch { applyMoodDelta(delta) }
        }
    }

    suspend fun ensureLoaded() {
        mutex.withLock {
            if (_state.value.loaded) return
            WibuLawsRepo.ensureLoaded(context)
            val save = prefsRepo.loadGacha()
            val owned = runCatching { json.decodeFromString<Map<Int, Int>>(save.ownedJson) }.getOrDefault(emptyMap())
            var pool = runCatching { json.decodeFromString<Map<Int, Int>>(save.poolJson) }.getOrDefault(emptyMap())
            if (pool.isEmpty()) {
                pool = defaultPoolMap()
            }
            _state.value = GachaState(
                loaded = true,
                tokens = save.tokens,
                ownedById = owned,
                poolById = pool,
                dayClaimed = save.dayClaimed,
                moodScalePct = save.moodScalePct.coerceIn(0, 300),
                moodDailyCap = save.moodDailyCap.coerceIn(0, 1000),
                moodDay = save.moodDay,
                moodGainToday = save.moodGain
            )
        }
    }

    private fun defaultPoolMap(): Map<Int, Int> =
        WibuLawsRepo.cards.associate { it.id to it.rarity.poolCopies }

    private suspend fun persistLocked(s: GachaState) {
        _state.value = s
        prefsRepo.saveGacha(
            GachaSaveData(
                tokens = s.tokens,
                dayClaimed = s.dayClaimed,
                moodScalePct = s.moodScalePct,
                moodDailyCap = s.moodDailyCap,
                moodDay = s.moodDay,
                moodGain = s.moodGainToday,
                ownedJson = json.encodeToString(s.ownedById),
                poolJson = json.encodeToString(s.poolById)
            )
        )
    }

    fun todayDayNumber(): Long = TimeSolarCalculator.localEpochDay()

    fun rateUpCard(): WibuLawCard? {
        val urCards = WibuLawsRepo.cardsByRarity(WibuRarity.UR)
        if (urCards.isEmpty()) return null
        val seed = todayDayNumber().toInt().coerceAtLeast(1)
        return urCards[seed % urCards.size]
    }

    suspend fun addTokens(delta: Int) {
        ensureLoaded()
        mutex.withLock {
            val s = _state.value
            val updated = s.copy(tokens = (s.tokens + delta).coerceAtLeast(0))
            persistLocked(updated)
        }
    }

    suspend fun applyMoodDelta(rawDelta: Int) {
        if (rawDelta == 0) return
        ensureLoaded()
        mutex.withLock {
            val s = _state.value
            val today = todayDayNumber()
            var day = s.moodDay
            var gain = s.moodGainToday
            if (day != today) {
                day = today
                gain = 0
            }
            val applied = if (rawDelta > 0) {
                val scaled = (rawDelta * s.moodScalePct) / 100
                val room = (s.moodDailyCap - gain).coerceAtLeast(0)
                val add = scaled.coerceAtMost(room)
                gain += add
                add
            } else {
                rawDelta
            }
            val updated = s.copy(
                tokens = (s.tokens + applied).coerceAtLeast(0),
                moodDay = day,
                moodGainToday = gain
            )
            persistLocked(updated)
        }
    }

    suspend fun pull(count: Int): List<WibuPullResult> {
        ensureLoaded()
        return mutex.withLock {
            val s = _state.value
            val cost = count * PULL_COST
            if (count <= 0 || s.tokens < cost) return emptyList()
            val owned = s.ownedById.toMutableMap()
            val pool = s.poolById.toMutableMap()
            val results = mutableListOf<WibuPullResult>()

            repeat(count) {
                val card = drawOneLocked(pool)
                val prev = owned[card.id] ?: 0
                owned[card.id] = prev + 1
                results += WibuPullResult(card = card, isNew = prev == 0)
            }

            persistLocked(s.copy(tokens = s.tokens - cost, ownedById = owned, poolById = pool))
            results
        }
    }

    suspend fun claimDailyIfReady(): Pair<WibuPullResult, Int>? {
        ensureLoaded()
        return mutex.withLock {
            val s = _state.value
            val today = todayDayNumber()
            if (s.dayClaimed == today) return null
            val owned = s.ownedById.toMutableMap()
            val pool = s.poolById.toMutableMap()
            val card = drawOneLocked(pool)
            val prev = owned[card.id] ?: 0
            owned[card.id] = prev + 1
            persistLocked(
                s.copy(
                    tokens = s.tokens + DAILY_TOKENS,
                    dayClaimed = today,
                    ownedById = owned,
                    poolById = pool
                )
            )
            WibuPullResult(card, prev == 0) to DAILY_TOKENS
        }
    }

    private fun drawOneLocked(pool: MutableMap<Int, Int>): WibuLawCard {
        val rRoll = Random.nextInt(10000)
        var acc = 0
        var rarity = WibuRarity.N
        for (r in WibuRarity.entries) {
            acc += r.rateBp
            if (rRoll < acc) {
                rarity = r
                break
            }
        }
        val candidates = WibuLawsRepo.cardsByRarity(rarity)
        if (candidates.sumOf { pool[it.id] ?: 0 } <= 0) {
            candidates.forEach { pool[it.id] = rarity.poolCopies }
        }
        val chosen = if (rarity == WibuRarity.UR && candidates.size > 1) {
            val rateUp = rateUpCard()
            if (rateUp != null && (pool[rateUp.id] ?: 0) > 0 && Random.nextInt(10000) < UR_RATEUP_BP) {
                rateUp
            } else {
                weightedPick(candidates, pool)
            }
        } else {
            weightedPick(candidates, pool)
        }
        pool[chosen.id] = ((pool[chosen.id] ?: 1) - 1).coerceAtLeast(0)
        if (rarity == WibuRarity.UR) {
            WibuLawsRepo.cards.forEach { pool[it.id] = it.rarity.poolCopies }
        }
        return chosen
    }

    private fun weightedPick(candidates: List<WibuLawCard>, pool: Map<Int, Int>): WibuLawCard {
        val total = candidates.sumOf { (pool[it.id] ?: 0).coerceAtLeast(0) }
        if (total <= 0) return candidates.random()
        var target = Random.nextInt(total)
        for (c in candidates) {
            val w = (pool[c.id] ?: 0).coerceAtLeast(0)
            if (target < w) return c
            target -= w
        }
        return candidates.last()
    }

    suspend fun mergeAll(card: WibuLawCard): List<WibuPullResult> {
        ensureLoaded()
        return mutex.withLock {
            if (card.rarity == WibuRarity.UR) return emptyList()
            val s = _state.value
            val owned = s.ownedById.toMutableMap()
            val cur = owned[card.id] ?: 0
            val merges = cur / MERGE_NEED
            if (merges <= 0) return emptyList()

            val nextRarity = WibuRarity.fromLevel(card.rarity.level + 1)
            val targetPool = WibuLawsRepo.cardsByRarity(nextRarity)
            owned[card.id] = cur - merges * MERGE_NEED

            val results = mutableListOf<WibuPullResult>()
            repeat(merges) {
                val got = targetPool.random()
                val prev = owned[got.id] ?: 0
                owned[got.id] = prev + 1
                results += WibuPullResult(got, prev == 0)
            }
            persistLocked(s.copy(ownedById = owned))
            results
        }
    }

    suspend fun tradeWithDaru(): WibuLawCard? {
        ensureLoaded()
        return mutex.withLock {
            val s = _state.value
            val owned = s.ownedById.toMutableMap()
            val eligible = WibuLawsRepo.cards.filter { it.rarity.daruGivesWallpaper && (owned[it.id] ?: 0) > 0 }
            if (eligible.isEmpty()) return null
            val picked = eligible.random()
            val remaining = (owned[picked.id] ?: 1) - 1
            if (remaining <= 0) owned.remove(picked.id) else owned[picked.id] = remaining
            persistLocked(s.copy(ownedById = owned))
            picked
        }
    }

    suspend fun setMoodConfig(scalePct: Int, dailyCap: Int) {
        ensureLoaded()
        mutex.withLock {
            val s = _state.value
            persistLocked(
                s.copy(
                    moodScalePct = scalePct.coerceIn(0, 300),
                    moodDailyCap = dailyCap.coerceIn(0, 1000)
                )
            )
        }
    }

    suspend fun adminEditState(newTokens: Int?, clearDaily: Boolean, clearMoodGain: Boolean) {
        ensureLoaded()
        mutex.withLock {
            val s = _state.value
            persistLocked(
                s.copy(
                    tokens = newTokens?.coerceAtLeast(0) ?: s.tokens,
                    dayClaimed = if (clearDaily) 0L else s.dayClaimed,
                    moodGainToday = if (clearMoodGain) 0 else s.moodGainToday
                )
            )
        }
    }
}
