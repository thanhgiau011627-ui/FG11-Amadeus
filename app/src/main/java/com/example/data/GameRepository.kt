package com.example.data

import android.content.Context
import com.example.R
import com.example.services.TimeSolarCalculator
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.firestore.DocumentSnapshot
import com.google.firebase.firestore.FieldValue
import com.google.firebase.firestore.FirebaseFirestore
import com.google.firebase.firestore.FirebaseFirestoreException
import com.google.firebase.firestore.Query
import com.google.firebase.firestore.WriteBatch
import com.google.firebase.firestore.snapshots
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.catch
import kotlinx.coroutines.flow.emitAll
import kotlinx.coroutines.flow.flow
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.tasks.await
import kotlin.random.Random

class GameRepository(
    private val db: FirebaseFirestore,
    private val auth: FirebaseAuth = FirebaseAuth.getInstance()
) {
    constructor(context: Context) : this(
        FirebaseFirestore.getInstance(
            context.applicationContext.getString(R.string.firestore_database_id)
        )
    )

    private fun requireUserId(): String {
        return auth.currentUser?.uid?.takeIf { it.isNotBlank() }
            ?: throw IllegalStateException("User must be signed in with Google before accessing Firestore.")
    }

    private fun sanitizeDisplayName(raw: String?): String {
        val clean = raw?.trim().orEmpty()
        return if (clean.isEmpty()) "Lab Summoner" else clean.take(40)
    }

    fun observeProfile(userId: String): Flow<PlayerProfile?> = flow {
        val uid = requireUserId()
        check(uid == userId) { "Authenticated user mismatch." }
        val docRef = db.collection("users").document(userId)
        emitAll(
            docRef.snapshots()
                .map { snap ->
                    if (!snap.exists()) null
                    else snap.toObject(PlayerProfile::class.java, DocumentSnapshot.ServerTimestampBehavior.ESTIMATE)
                }
                .catch { error ->
                    val firestoreError = generateSequence(error) { it.cause }
                        .filterIsInstance<FirebaseFirestoreException>()
                        .firstOrNull()
                    if (firestoreError == null && error is CancellationException) throw error
                    val toLog = firestoreError ?: (error as? Exception)
                    if (toLog != null && auth.currentUser?.uid == uid) {
                        handleFirestoreError(toLog, OperationType.GET, docRef.path)
                    }
                    throw error
                }
        )
    }

    fun observePullHistory(userId: String): Flow<List<PullHistoryEntry>> = flow {
        val uid = requireUserId()
        check(uid == userId) { "Authenticated user mismatch." }
        val colRef = db.collection("users").document(userId).collection("pullHistory")
        emitAll(
            colRef.orderBy("createdAt", Query.Direction.DESCENDING)
                .limit(40)
                .snapshots()
                .map { snap ->
                    snap.toObjects(PullHistoryEntry::class.java, DocumentSnapshot.ServerTimestampBehavior.ESTIMATE)
                }
                .catch { error ->
                    val firestoreError = generateSequence(error) { it.cause }
                        .filterIsInstance<FirebaseFirestoreException>()
                        .firstOrNull()
                    if (firestoreError == null && error is CancellationException) throw error
                    val toLog = firestoreError ?: (error as? Exception)
                    if (toLog != null && auth.currentUser?.uid == uid) {
                        handleFirestoreError(toLog, OperationType.LIST, colRef.path)
                    }
                    throw error
                }
        )
    }

    fun observeTrials(userId: String): Flow<List<TrialBattleRecord>> = flow {
        val uid = requireUserId()
        check(uid == userId) { "Authenticated user mismatch." }
        val colRef = db.collection("users").document(userId).collection("trials")
        emitAll(
            colRef.orderBy("createdAt", Query.Direction.DESCENDING)
                .limit(25)
                .snapshots()
                .map { snap ->
                    snap.toObjects(TrialBattleRecord::class.java, DocumentSnapshot.ServerTimestampBehavior.ESTIMATE)
                }
                .catch { error ->
                    val firestoreError = generateSequence(error) { it.cause }
                        .filterIsInstance<FirebaseFirestoreException>()
                        .firstOrNull()
                    if (firestoreError == null && error is CancellationException) throw error
                    val toLog = firestoreError ?: (error as? Exception)
                    if (toLog != null && auth.currentUser?.uid == uid) {
                        handleFirestoreError(toLog, OperationType.LIST, colRef.path)
                    }
                    throw error
                }
        )
    }

    fun observeLeaderboard(): Flow<List<LeaderboardEntry>> = flow {
        val uid = requireUserId()
        val colRef = db.collection("leaderboard")
        emitAll(
            colRef.whereEqualTo("visibility", "public")
                .limit(50)
                .snapshots()
                .map { snap ->
                    snap.toObjects(LeaderboardEntry::class.java, DocumentSnapshot.ServerTimestampBehavior.ESTIMATE)
                        .sortedByDescending { it.collectorPower }
                }
                .catch { error ->
                    val firestoreError = generateSequence(error) { it.cause }
                        .filterIsInstance<FirebaseFirestoreException>()
                        .firstOrNull()
                    if (firestoreError == null && error is CancellationException) throw error
                    val toLog = firestoreError ?: (error as? Exception)
                    if (toLog != null && auth.currentUser?.uid == uid) {
                        handleFirestoreError(toLog, OperationType.LIST, colRef.path)
                    }
                    throw error
                }
        )
    }

    suspend fun ensureProfileInitialized(rawDisplayName: String?): Result<Unit> {
        var path = "users"
        return try {
            val uid = requireUserId()
            val userRef = db.collection("users").document(uid)
            val lbRef = db.collection("leaderboard").document(uid)
            path = userRef.path

            val safeName = sanitizeDisplayName(rawDisplayName)
            val userSnap = userRef.get().await()
            val lbSnap = lbRef.get().await()

            val batch = db.batch()
            var hasWrites = false

            if (!userSnap.exists()) {
                val initialMap = mapOf(
                    "userId" to uid,
                    "displayName" to safeName,
                    "tokens" to 3200L,
                    "shards" to 20L,
                    "pityCount" to 0L,
                    "totalPulls" to 0L,
                    "arenaWins" to 0L,
                    "collectorPower" to 0L,
                    "dailyStreak" to 0L,
                    "lastDailyEpochDay" to 0L,
                    "activePersonaId" to "kurisu",
                    "wallpaperId" to "default",
                    "ownedCounts" to emptyMap<String, Long>(),
                    "masteryStars" to emptyMap<String, Long>(),
                    "activeDeckIds" to emptyList<Long>(),
                    "claimedQuestIds" to emptyList<String>(),
                    "unlockedWallpapers" to listOf("default"),
                    "createdAt" to FieldValue.serverTimestamp(),
                    "updatedAt" to FieldValue.serverTimestamp()
                )
                batch.set(userRef, initialMap)
                hasWrites = true
            }

            if (!lbSnap.exists()) {
                val lbInit = mapOf(
                    "userId" to uid,
                    "visibility" to "public",
                    "displayName" to safeName,
                    "collectorPower" to 0L,
                    "uniqueCards" to 0L,
                    "arenaWins" to 0L,
                    "signatureCardId" to 0L,
                    "createdAt" to FieldValue.serverTimestamp(),
                    "updatedAt" to FieldValue.serverTimestamp()
                )
                batch.set(lbRef, lbInit)
                hasWrites = true
            }

            if (hasWrites) {
                batch.commit().await()
            }
            Result.success(Unit)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            handleFirestoreError(e, OperationType.WRITE, path)
            Result.failure(e)
        }
    }

    suspend fun performSummon(
        profile: PlayerProfile,
        banner: GachaBannerType,
        count: Int,
        rateUpCard: WibuLawCard?
    ): Result<List<PullOutcome>> {
        var path = "users"
        return try {
            val uid = requireUserId()
            require(profile.userId == uid) { "Profile ownership mismatch." }
            require(count == 1 || count == 8) { "Summon count must be 1 or 8." }

            val cost = if (count == 8) banner.multiCost else banner.singleCost
            if (profile.tokens < cost) {
                return Result.failure(IllegalStateException("Không đủ Tokens (cần $cost TOK)."))
            }

            val owned = profile.ownedCounts.toMutableMap()
            val stars = profile.masteryStars.toMutableMap()
            var pity = profile.pityCount.toInt().coerceIn(0, GameCatalog.PITY_THRESHOLD)
            var shardsGain = 0L
            val outcomes = mutableListOf<PullOutcome>()

            for (slot in 0 until count) {
                pity += 1
                val forceSsrOrUr = pity >= GameCatalog.PITY_THRESHOLD
                val forceSrPlusInMulti = (count == 8 && slot == 7 && outcomes.none { it.card.rarity.level >= WibuRarity.SR.level })

                val chosen = rollSingleCard(
                    banner = banner,
                    rateUpCard = rateUpCard,
                    forceSsrOrUr = forceSsrOrUr,
                    forceSrPlus = forceSrPlusInMulti
                )

                val didTriggerPity = forceSsrOrUr || chosen.rarity.level >= WibuRarity.SSR.level
                if (chosen.rarity.level >= WibuRarity.SSR.level) {
                    pity = 0
                }

                val key = chosen.id.toString()
                val prev = owned[key] ?: 0L
                val isFirst = prev <= 0L
                owned[key] = prev + 1L
                if (isFirst) {
                    stars[key] = 1L
                } else {
                    shardsGain += chosen.rarity.duplicateShards.toLong()
                }

                outcomes += PullOutcome(
                    card = chosen,
                    firstDiscovery = isFirst,
                    shardsGranted = if (isFirst) 0 else chosen.rarity.duplicateShards,
                    pityTriggered = didTriggerPity
                )
            }

            val updatedTokens = (profile.tokens - cost).coerceAtLeast(0L)
            val updatedShards = (profile.shards + shardsGain).coerceAtMost(1_000_000L)
            val updatedPulls = (profile.totalPulls + count.toLong()).coerceAtMost(1_000_000L)
            val updatedPower = GameCatalog.computeCollectorPower(owned, stars, profile.activeDeckIds)
            val uniqueCount = owned.values.count { it > 0L }.toLong().coerceIn(0L, 37L)
            val signatureId = chooseSignatureCard(owned, stars, profile.activeDeckIds)

            val userRef = db.collection("users").document(uid)
            val lbRef = db.collection("leaderboard").document(uid)
            path = userRef.path
            val lbExists = lbRef.get().await().exists()

            val batch = db.batch()
            batch.update(
                userRef,
                mapOf(
                    "tokens" to updatedTokens,
                    "shards" to updatedShards,
                    "pityCount" to pity.toLong().coerceIn(0L, 30L),
                    "totalPulls" to updatedPulls,
                    "collectorPower" to updatedPower,
                    "ownedCounts" to owned,
                    "masteryStars" to stars,
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            )
            for (o in outcomes) {
                val pullDoc = userRef.collection("pullHistory").document()
                batch.set(
                    pullDoc,
                    mapOf(
                        "cardId" to o.card.id.toLong(),
                        "cardTopic" to o.card.topic.take(160),
                        "rarityLabel" to o.card.rarity.label,
                        "bannerKey" to banner.key,
                        "firstDiscovery" to o.firstDiscovery,
                        "createdAt" to FieldValue.serverTimestamp()
                    )
                )
            }
            syncLeaderboard(batch, lbRef, lbExists, uid, profile.displayName, updatedPower, uniqueCount, profile.arenaWins, signatureId)
            batch.commit().await()

            Result.success(outcomes)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            handleFirestoreError(e, OperationType.WRITE, path)
            Result.failure(e)
        }
    }

    suspend fun claimDailyGift(profile: PlayerProfile, rateUpCard: WibuLawCard?): Result<Pair<PullOutcome, Long>> {
        var path = "users"
        return try {
            val uid = requireUserId()
            require(profile.userId == uid)
            val today = TimeSolarCalculator.localEpochDay()
            if (profile.lastDailyEpochDay == today) {
                return Result.failure(IllegalStateException("Hôm nay bạn đã nhận quà điểm danh rồi!"))
            }

            val nextStreak = if (profile.lastDailyEpochDay == today - 1L) {
                (profile.dailyStreak + 1L).coerceAtMost(36500L)
            } else {
                1L
            }
            val bonusTokens = (450L + (nextStreak.coerceAtMost(7L) - 1L) * 50L)

            val chosen = rollSingleCard(
                banner = GachaBannerType.STANDARD,
                rateUpCard = rateUpCard,
                forceSsrOrUr = false,
                forceSrPlus = false
            )

            val owned = profile.ownedCounts.toMutableMap()
            val stars = profile.masteryStars.toMutableMap()
            val key = chosen.id.toString()
            val prev = owned[key] ?: 0L
            val isFirst = prev <= 0L
            owned[key] = prev + 1L
            if (isFirst) stars[key] = 1L

            val shardGain = if (isFirst) 5L else chosen.rarity.duplicateShards.toLong()
            val updatedPower = GameCatalog.computeCollectorPower(owned, stars, profile.activeDeckIds)
            val uniqueCount = owned.values.count { it > 0L }.toLong().coerceIn(0L, 37L)
            val signatureId = chooseSignatureCard(owned, stars, profile.activeDeckIds)

            val userRef = db.collection("users").document(uid)
            val lbRef = db.collection("leaderboard").document(uid)
            path = userRef.path
            val lbExists = lbRef.get().await().exists()

            val batch = db.batch()
            batch.update(
                userRef,
                mapOf(
                    "tokens" to (profile.tokens + bonusTokens).coerceAtMost(10_000_000L),
                    "shards" to (profile.shards + shardGain).coerceAtMost(1_000_000L),
                    "dailyStreak" to nextStreak,
                    "lastDailyEpochDay" to today,
                    "collectorPower" to updatedPower,
                    "ownedCounts" to owned,
                    "masteryStars" to stars,
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            )
            batch.set(
                userRef.collection("pullHistory").document(),
                mapOf(
                    "cardId" to chosen.id.toLong(),
                    "cardTopic" to chosen.topic.take(160),
                    "rarityLabel" to chosen.rarity.label,
                    "bannerKey" to "daily",
                    "firstDiscovery" to isFirst,
                    "createdAt" to FieldValue.serverTimestamp()
                )
            )
            syncLeaderboard(batch, lbRef, lbExists, uid, profile.displayName, updatedPower, uniqueCount, profile.arenaWins, signatureId)
            batch.commit().await()

            Result.success(
                PullOutcome(chosen, isFirst, shardGain.toInt(), false) to bonusTokens
            )
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            handleFirestoreError(e, OperationType.WRITE, path)
            Result.failure(e)
        }
    }

    suspend fun mergeDuplicates(profile: PlayerProfile, card: WibuLawCard): Result<List<PullOutcome>> {
        var path = "users"
        return try {
            val uid = requireUserId()
            require(profile.userId == uid)
            if (card.rarity == WibuRarity.UR) {
                return Result.failure(IllegalStateException("Thẻ UR đã đạt phẩm chất tối cao."))
            }
            val key = card.id.toString()
            val cur = (profile.ownedCounts[key] ?: 0L).toInt()
            val merges = cur / GameCatalog.MERGE_REQUIRED
            if (merges <= 0) {
                return Result.failure(IllegalStateException("Cần ít nhất 3 bản sao để Dung Hợp lên bậc cao hơn."))
            }

            val nextRarity = WibuRarity.fromLevel(card.rarity.level + 1)
            val pool = WibuLawsRepo.cardsByRarity(nextRarity)
            val owned = profile.ownedCounts.toMutableMap()
            val stars = profile.masteryStars.toMutableMap()
            owned[key] = (cur - merges * GameCatalog.MERGE_REQUIRED).toLong().coerceAtLeast(0L)

            val outcomes = mutableListOf<PullOutcome>()
            repeat(merges) {
                val got = pool.random()
                val gKey = got.id.toString()
                val prev = owned[gKey] ?: 0L
                val isFirst = prev <= 0L
                owned[gKey] = prev + 1L
                if (isFirst) stars[gKey] = 1L
                outcomes += PullOutcome(got, isFirst, 0, false)
            }

            val updatedPower = GameCatalog.computeCollectorPower(owned, stars, profile.activeDeckIds)
            val uniqueCount = owned.values.count { it > 0L }.toLong().coerceIn(0L, 37L)
            val signatureId = chooseSignatureCard(owned, stars, profile.activeDeckIds)

            val userRef = db.collection("users").document(uid)
            val lbRef = db.collection("leaderboard").document(uid)
            path = userRef.path
            val lbExists = lbRef.get().await().exists()

            val batch = db.batch()
            batch.update(
                userRef,
                mapOf(
                    "ownedCounts" to owned,
                    "masteryStars" to stars,
                    "collectorPower" to updatedPower,
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            )
            for (o in outcomes) {
                batch.set(
                    userRef.collection("pullHistory").document(),
                    mapOf(
                        "cardId" to o.card.id.toLong(),
                        "cardTopic" to o.card.topic.take(160),
                        "rarityLabel" to o.card.rarity.label,
                        "bannerKey" to "fusion",
                        "firstDiscovery" to o.firstDiscovery,
                        "createdAt" to FieldValue.serverTimestamp()
                    )
                )
            }
            syncLeaderboard(batch, lbRef, lbExists, uid, profile.displayName, updatedPower, uniqueCount, profile.arenaWins, signatureId)
            batch.commit().await()

            Result.success(outcomes)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            handleFirestoreError(e, OperationType.WRITE, path)
            Result.failure(e)
        }
    }

    suspend fun awakenCardStar(profile: PlayerProfile, card: WibuLawCard): Result<Int> {
        var path = "users"
        return try {
            val uid = requireUserId()
            require(profile.userId == uid)
            if (profile.countOf(card.id) <= 0) {
                return Result.failure(IllegalStateException("Bạn chưa sở hữu thẻ bài này."))
            }
            val currentStar = profile.starOf(card.id)
            if (currentStar >= 5) {
                return Result.failure(IllegalStateException("Thẻ bài đã đạt 5★ Tối Thượng."))
            }
            val shardCost = GameCatalog.starUpgradeShardCost(currentStar)
            if (profile.shards < shardCost) {
                return Result.failure(IllegalStateException("Cần $shardCost Shards để Thức Tỉnh sao mới."))
            }

            val nextStar = currentStar + 1
            val stars = profile.masteryStars.toMutableMap()
            stars[card.id.toString()] = nextStar.toLong()
            val updatedPower = GameCatalog.computeCollectorPower(profile.ownedCounts, stars, profile.activeDeckIds)
            val uniqueCount = profile.uniqueCardsCount.toLong().coerceIn(0L, 37L)
            val signatureId = chooseSignatureCard(profile.ownedCounts, stars, profile.activeDeckIds)

            val userRef = db.collection("users").document(uid)
            val lbRef = db.collection("leaderboard").document(uid)
            path = userRef.path
            val lbExists = lbRef.get().await().exists()

            val batch = db.batch()
            batch.update(
                userRef,
                mapOf(
                    "shards" to (profile.shards - shardCost).coerceAtLeast(0L),
                    "masteryStars" to stars,
                    "collectorPower" to updatedPower,
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            )
            syncLeaderboard(batch, lbRef, lbExists, uid, profile.displayName, updatedPower, uniqueCount, profile.arenaWins, signatureId)
            batch.commit().await()

            Result.success(nextStar)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            handleFirestoreError(e, OperationType.UPDATE, path)
            Result.failure(e)
        }
    }

    suspend fun toggleDeckCard(profile: PlayerProfile, cardId: Int): Result<List<Long>> {
        var path = "users"
        return try {
            val uid = requireUserId()
            require(profile.userId == uid)
            if (profile.countOf(cardId) <= 0) {
                return Result.failure(IllegalStateException("Hãy triệu hồi thẻ #$cardId trước khi xếp vào Bộ Bài."))
            }

            val idLong = cardId.toLong()
            val deck = profile.activeDeckIds.toMutableList()
            if (deck.contains(idLong)) {
                deck.remove(idLong)
            } else {
                if (deck.size >= 3) {
                    deck.removeAt(0)
                }
                deck.add(idLong)
            }

            val updatedPower = GameCatalog.computeCollectorPower(profile.ownedCounts, profile.masteryStars, deck)
            val uniqueCount = profile.uniqueCardsCount.toLong().coerceIn(0L, 37L)
            val signatureId = chooseSignatureCard(profile.ownedCounts, profile.masteryStars, deck)

            val userRef = db.collection("users").document(uid)
            val lbRef = db.collection("leaderboard").document(uid)
            path = userRef.path
            val lbExists = lbRef.get().await().exists()

            val batch = db.batch()
            batch.update(
                userRef,
                mapOf(
                    "activeDeckIds" to deck,
                    "collectorPower" to updatedPower,
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            )
            syncLeaderboard(batch, lbRef, lbExists, uid, profile.displayName, updatedPower, uniqueCount, profile.arenaWins, signatureId)
            batch.commit().await()

            Result.success(deck)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            handleFirestoreError(e, OperationType.UPDATE, path)
            Result.failure(e)
        }
    }

    suspend fun recordTrialVerdict(
        profile: PlayerProfile,
        trialCase: WibuTrialCase,
        playedCard: WibuLawCard,
        defenseArg: String,
        aiVerdict: String,
        personaId: String,
        score: Int,
        victory: Boolean,
        tokensEarned: Long
    ): Result<Unit> {
        var path = "users"
        return try {
            val uid = requireUserId()
            require(profile.userId == uid)

            val safeArg = defenseArg.trim().take(300)
            val safeVerdict = aiVerdict.trim().ifEmpty { "Phán quyết đã được ghi nhận." }.take(800)
            val safePersona = if (personaId == "frieren") "frieren" else "kurisu"
            val clampedScore = score.coerceIn(0, 100).toLong()
            val clampedTokens = tokensEarned.coerceIn(0L, 2000L)
            val nextWins = if (victory) (profile.arenaWins + 1L).coerceAtMost(1_000_000L) else profile.arenaWins
            val nextShards = if (victory) (profile.shards + 8L).coerceAtMost(1_000_000L) else (profile.shards + 2L)

            val userRef = db.collection("users").document(uid)
            val lbRef = db.collection("leaderboard").document(uid)
            path = userRef.path
            val lbExists = lbRef.get().await().exists()

            val batch = db.batch()
            batch.update(
                userRef,
                mapOf(
                    "tokens" to (profile.tokens + clampedTokens).coerceAtMost(10_000_000L),
                    "shards" to nextShards,
                    "arenaWins" to nextWins,
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            )
            batch.set(
                userRef.collection("trials").document(),
                mapOf(
                    "bossId" to trialCase.id.take(40),
                    "bossName" to trialCase.title.take(60),
                    "playedCardId" to playedCard.id.toLong(),
                    "defenseArg" to safeArg,
                    "aiVerdict" to safeVerdict,
                    "personaId" to safePersona,
                    "score" to clampedScore,
                    "victory" to victory,
                    "tokensEarned" to clampedTokens,
                    "createdAt" to FieldValue.serverTimestamp()
                )
            )
            val uniqueCount = profile.uniqueCardsCount.toLong().coerceIn(0L, 37L)
            val signatureId = chooseSignatureCard(profile.ownedCounts, profile.masteryStars, profile.activeDeckIds)
            syncLeaderboard(batch, lbRef, lbExists, uid, profile.displayName, profile.collectorPower, uniqueCount, nextWins, signatureId)
            batch.commit().await()

            Result.success(Unit)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            handleFirestoreError(e, OperationType.WRITE, path)
            Result.failure(e)
        }
    }

    suspend fun claimQuestReward(profile: PlayerProfile, quest: WibuQuestDef): Result<Unit> {
        var path = "users"
        return try {
            val uid = requireUserId()
            require(profile.userId == uid)
            if (profile.claimedQuestIds.contains(quest.id)) {
                return Result.failure(IllegalStateException("Nhiệm vụ này đã được nhận thưởng."))
            }
            if (!quest.isUnlocked(profile)) {
                return Result.failure(IllegalStateException("Chưa đạt điều kiện hoàn thành nhiệm vụ."))
            }

            val updatedClaimed = (profile.claimedQuestIds + quest.id).distinct().take(40)
            val userRef = db.collection("users").document(uid)
            path = userRef.path
            userRef.update(
                mapOf(
                    "tokens" to (profile.tokens + quest.rewardTokens).coerceAtMost(10_000_000L),
                    "shards" to (profile.shards + quest.rewardShards).coerceAtMost(1_000_000L),
                    "claimedQuestIds" to updatedClaimed,
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            ).await()
            Result.success(Unit)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            handleFirestoreError(e, OperationType.UPDATE, path)
            Result.failure(e)
        }
    }

    suspend fun grantQuizTokens(profile: PlayerProfile, amount: Long): Result<Unit> {
        var path = "users"
        return try {
            val uid = requireUserId()
            require(profile.userId == uid)
            val userRef = db.collection("users").document(uid)
            path = userRef.path
            userRef.update(
                mapOf(
                    "tokens" to (profile.tokens + amount.coerceIn(0L, 1000L)).coerceAtMost(10_000_000L),
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            ).await()
            Result.success(Unit)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            handleFirestoreError(e, OperationType.UPDATE, path)
            Result.failure(e)
        }
    }

    suspend fun tradeSrCardForWallpaper(profile: PlayerProfile, targetWallpaperId: String): Result<WibuLawCard> {
        var path = "users"
        return try {
            val uid = requireUserId()
            require(profile.userId == uid)
            require(targetWallpaperId in listOf("cosmic", "ahri"))
            if (profile.unlockedWallpapers.contains(targetWallpaperId)) {
                return Result.failure(IllegalStateException("Giao diện này đã được mở khóa."))
            }
            val srCard = WibuLawsRepo.cards.firstOrNull {
                it.rarity.daruGivesWallpaper && (profile.ownedCounts[it.id.toString()] ?: 0L) > 1L
            } ?: WibuLawsRepo.cards.firstOrNull {
                it.rarity.daruGivesWallpaper && (profile.ownedCounts[it.id.toString()] ?: 0L) > 0L
            } ?: return Result.failure(IllegalStateException("Cần 1 thẻ SR (hồng) để đổi giao diện bí mật của Daru!"))

            val owned = profile.ownedCounts.toMutableMap()
            val stars = profile.masteryStars.toMutableMap()
            val key = srCard.id.toString()
            val rem = (owned[key] ?: 1L) - 1L
            if (rem <= 0L) {
                owned.remove(key)
                stars.remove(key)
            } else {
                owned[key] = rem
            }

            val updatedWallpapers = (profile.unlockedWallpapers + targetWallpaperId).distinct().take(10)
            val updatedPower = GameCatalog.computeCollectorPower(owned, stars, profile.activeDeckIds)
            val userRef = db.collection("users").document(uid)
            path = userRef.path

            userRef.update(
                mapOf(
                    "ownedCounts" to owned,
                    "masteryStars" to stars,
                    "collectorPower" to updatedPower,
                    "unlockedWallpapers" to updatedWallpapers,
                    "wallpaperId" to targetWallpaperId,
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            ).await()
            Result.success(srCard)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            handleFirestoreError(e, OperationType.UPDATE, path)
            Result.failure(e)
        }
    }

    suspend fun updateCustomization(
        profile: PlayerProfile,
        personaId: String = profile.activePersonaId,
        wallpaperId: String = profile.wallpaperId,
        displayName: String = profile.displayName
    ): Result<Unit> {
        var path = "users"
        return try {
            val uid = requireUserId()
            require(profile.userId == uid)
            val safePersona = if (personaId == "frieren") "frieren" else "kurisu"
            val safeWallpaper = if (wallpaperId in profile.unlockedWallpapers && wallpaperId in listOf("default", "cosmic", "ahri")) {
                wallpaperId
            } else {
                "default"
            }
            val safeName = sanitizeDisplayName(displayName)

            val userRef = db.collection("users").document(uid)
            val lbRef = db.collection("leaderboard").document(uid)
            path = userRef.path
            val lbExists = lbRef.get().await().exists()

            val batch = db.batch()
            batch.update(
                userRef,
                mapOf(
                    "activePersonaId" to safePersona,
                    "wallpaperId" to safeWallpaper,
                    "displayName" to safeName,
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            )
            val uniqueCount = profile.uniqueCardsCount.toLong().coerceIn(0L, 37L)
            val signatureId = chooseSignatureCard(profile.ownedCounts, profile.masteryStars, profile.activeDeckIds)
            syncLeaderboard(batch, lbRef, lbExists, uid, safeName, profile.collectorPower, uniqueCount, profile.arenaWins, signatureId)
            batch.commit().await()
            Result.success(Unit)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            handleFirestoreError(e, OperationType.UPDATE, path)
            Result.failure(e)
        }
    }

    private fun rollSingleCard(
        banner: GachaBannerType,
        rateUpCard: WibuLawCard?,
        forceSsrOrUr: Boolean,
        forceSrPlus: Boolean
    ): WibuLawCard {
        val rarity = when {
            forceSsrOrUr -> if (Random.nextInt(100) < 35) WibuRarity.UR else WibuRarity.SSR
            forceSrPlus -> {
                val roll = Random.nextInt(100)
                when {
                    roll < 8 -> WibuRarity.UR
                    roll < 28 -> WibuRarity.SSR
                    else -> WibuRarity.SR
                }
            }
            else -> {
                val roll = Random.nextInt(10000)
                var acc = 0
                var picked = WibuRarity.N
                val urBonus = if (banner == GachaBannerType.RATE_UP) 140 else 0
                val nPenalty = if (banner == GachaBannerType.RATE_UP) -140 else 0
                for (r in WibuRarity.entries) {
                    val bp = when (r) {
                        WibuRarity.UR -> r.rateBp + urBonus
                        WibuRarity.N -> (r.rateBp + nPenalty).coerceAtLeast(100)
                        else -> r.rateBp
                    }
                    acc += bp
                    if (roll < acc) {
                        picked = r
                        break
                    }
                }
                picked
            }
        }

        val candidates = WibuLawsRepo.cardsByRarity(rarity)
        if (candidates.isEmpty()) return WibuLawsRepo.cards.random()
        if (rarity == WibuRarity.UR && rateUpCard != null && candidates.contains(rateUpCard)) {
            val rateUpChance = if (banner == GachaBannerType.RATE_UP) 70 else 50
            if (Random.nextInt(100) < rateUpChance) return rateUpCard
        }
        return candidates.random()
    }

    private fun chooseSignatureCard(
        ownedCounts: Map<String, Long>,
        masteryStars: Map<String, Long>,
        activeDeckIds: List<Long>
    ): Long {
        if (activeDeckIds.isNotEmpty()) return activeDeckIds.first().coerceIn(0L, 37L)
        var bestId = 0L
        var bestScore = -1
        for (card in WibuLawsRepo.cards) {
            if ((ownedCounts[card.id.toString()] ?: 0L) > 0L) {
                val star = (masteryStars[card.id.toString()] ?: 1L).toInt()
                val sc = card.powerAtStar(star)
                if (sc > bestScore) {
                    bestScore = sc
                    bestId = card.id.toLong()
                }
            }
        }
        return bestId
    }

    private fun syncLeaderboard(
        batch: WriteBatch,
        lbRef: com.google.firebase.firestore.DocumentReference,
        lbExists: Boolean,
        uid: String,
        displayName: String,
        collectorPower: Long,
        uniqueCards: Long,
        arenaWins: Long,
        signatureCardId: Long
    ) {
        if (lbExists) {
            batch.update(
                lbRef,
                mapOf(
                    "visibility" to "public",
                    "displayName" to sanitizeDisplayName(displayName),
                    "collectorPower" to collectorPower.coerceIn(0L, 10_000_000L),
                    "uniqueCards" to uniqueCards.coerceIn(0L, 37L),
                    "arenaWins" to arenaWins.coerceIn(0L, 1_000_000L),
                    "signatureCardId" to signatureCardId.coerceIn(0L, 37L),
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            )
        } else {
            batch.set(
                lbRef,
                mapOf(
                    "userId" to uid,
                    "visibility" to "public",
                    "displayName" to sanitizeDisplayName(displayName),
                    "collectorPower" to collectorPower.coerceIn(0L, 10_000_000L),
                    "uniqueCards" to uniqueCards.coerceIn(0L, 37L),
                    "arenaWins" to arenaWins.coerceIn(0L, 1_000_000L),
                    "signatureCardId" to signatureCardId.coerceIn(0L, 37L),
                    "createdAt" to FieldValue.serverTimestamp(),
                    "updatedAt" to FieldValue.serverTimestamp()
                )
            )
        }
    }
}
