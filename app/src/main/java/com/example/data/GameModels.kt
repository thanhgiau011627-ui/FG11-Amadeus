package com.example.data

import androidx.annotation.Keep
import com.google.firebase.Timestamp
import com.google.firebase.firestore.DocumentId
import com.google.firebase.firestore.IgnoreExtraProperties
import com.google.firebase.firestore.ServerTimestamp

@Keep
@IgnoreExtraProperties
data class PlayerProfile(
    @DocumentId val id: String = "",
    val userId: String = "",
    val displayName: String = "Lab Summoner",
    val tokens: Long = 3200L,
    val shards: Long = 15L,
    val pityCount: Long = 0L,
    val totalPulls: Long = 0L,
    val arenaWins: Long = 0L,
    val collectorPower: Long = 0L,
    val dailyStreak: Long = 0L,
    val lastDailyEpochDay: Long = 0L,
    val activePersonaId: String = "kurisu",
    val wallpaperId: String = "default",
    val ownedCounts: Map<String, Long> = emptyMap(),
    val masteryStars: Map<String, Long> = emptyMap(),
    val activeDeckIds: List<Long> = emptyList(),
    val claimedQuestIds: List<String> = emptyList(),
    val unlockedWallpapers: List<String> = listOf("default"),
    @ServerTimestamp val createdAt: Timestamp? = null,
    @ServerTimestamp val updatedAt: Timestamp? = null
) {
    fun countOf(cardId: Int): Int = (ownedCounts[cardId.toString()] ?: 0L).toInt().coerceAtLeast(0)

    fun starOf(cardId: Int): Int {
        val count = countOf(cardId)
        if (count <= 0) return 0
        return (masteryStars[cardId.toString()] ?: 1L).toInt().coerceIn(1, 5)
    }

    val uniqueCardsCount: Int
        get() = ownedCounts.values.count { it > 0L }

    val totalCopiesCount: Int
        get() = ownedCounts.values.sumOf { it.coerceAtLeast(0L) }.toInt()
}

@Keep
@IgnoreExtraProperties
data class PullHistoryEntry(
    @DocumentId val id: String = "",
    val cardId: Long = 1L,
    val cardTopic: String = "",
    val rarityLabel: String = "N",
    val bannerKey: String = "standard",
    val firstDiscovery: Boolean = false,
    @ServerTimestamp val createdAt: Timestamp? = null
)

@Keep
@IgnoreExtraProperties
data class TrialBattleRecord(
    @DocumentId val id: String = "",
    val bossId: String = "",
    val bossName: String = "",
    val playedCardId: Long = 1L,
    val defenseArg: String = "",
    val aiVerdict: String = "",
    val personaId: String = "kurisu",
    val score: Long = 0L,
    val victory: Boolean = false,
    val tokensEarned: Long = 0L,
    @ServerTimestamp val createdAt: Timestamp? = null
)

@Keep
@IgnoreExtraProperties
data class LeaderboardEntry(
    @DocumentId val id: String = "",
    val userId: String = "",
    val visibility: String = "public",
    val displayName: String = "Lab Summoner",
    val collectorPower: Long = 0L,
    val uniqueCards: Long = 0L,
    val arenaWins: Long = 0L,
    val signatureCardId: Long = 0L,
    @ServerTimestamp val createdAt: Timestamp? = null,
    @ServerTimestamp val updatedAt: Timestamp? = null
)

enum class GachaBannerType(
    val key: String,
    val title: String,
    val subtitle: String,
    val singleCost: Long,
    val multiCost: Long
) {
    STANDARD(
        key = "standard",
        title = "Future Gadget Archive",
        subtitle = "Tỷ lệ cân bằng 37 Thẻ Luật • x8 chắc chắn SR+ • Pity 30 SSR/UR",
        singleCost = 200L,
        multiCost = 1600L
    ),
    RATE_UP(
        key = "rateup",
        title = "Supreme Decree // UR Rate-Up",
        subtitle = "60% Rate-Up UR tâm điểm hôm nay • Cơ hội bứt phá Luận Án",
        singleCost = 240L,
        multiCost = 1800L
    )
}

data class PullOutcome(
    val card: WibuLawCard,
    val firstDiscovery: Boolean,
    val shardsGranted: Int,
    val pityTriggered: Boolean
)

data class WibuTrialCase(
    val id: String,
    val challengerMemberId: Int,
    val title: String,
    val dilemmaPrompt: String,
    val preferredElement: WibuElement,
    val difficultyScoreNeeded: Int,
    val rewardTokens: Long,
    val suggestedArguments: List<String>
)

data class WibuQuestDef(
    val id: String,
    val title: String,
    val description: String,
    val rewardTokens: Long,
    val rewardShards: Long,
    val isUnlocked: (PlayerProfile) -> Boolean,
    val progressText: (PlayerProfile) -> String
)

object GameCatalog {
    const val PITY_THRESHOLD = 30
    const val MERGE_REQUIRED = 3

    fun starUpgradeShardCost(currentStar: Int): Long = when (currentStar) {
        1 -> 15L
        2 -> 35L
        3 -> 70L
        4 -> 120L
        else -> 9999L
    }

    fun computeCollectorPower(
        ownedCounts: Map<String, Long>,
        masteryStars: Map<String, Long>,
        activeDeckIds: List<Long>
    ): Long {
        var total = 0L
        for (card in WibuLawsRepo.cards) {
            val count = (ownedCounts[card.id.toString()] ?: 0L).toInt()
            if (count > 0) {
                val star = (masteryStars[card.id.toString()] ?: 1L).toInt().coerceIn(1, 5)
                val deckBonus = if (activeDeckIds.contains(card.id.toLong())) 1.25f else 1.0f
                val copyBonus = 1f + ((count - 1).coerceAtMost(5) * 0.08f)
                total += (card.powerAtStar(star) * deckBonus * copyBonus).toLong()
            }
        }
        return total.coerceIn(0L, 10_000_000L)
    }

    val trialCases: List<WibuTrialCase> = listOf(
        WibuTrialCase(
            id = "okabe_3am",
            challengerMemberId = 1,
            title = "Vụ Án Chuunibyo Lúc 3 Giờ Sáng",
            dilemmaPrompt = "Okabe vừa thức trắng 2 đêm liên tiếp để cày anime rồi tự xưng 'Hououin Kyouma' trước mặt giáo sư hướng dẫn đồ án! Hãy tung một Lá Luật Wibu để trấn áp.",
            preferredElement = WibuElement.THESIS,
            difficultyScoreNeeded = 55,
            rewardTokens = 280L,
            suggestedArguments = listOf(
                "Khoa học cần kiểm chứng, không thể lấy ảo tưởng thay deadline!",
                "Ngủ đủ giấc để giữ Reading Steiner tỉnh táo!",
                "Đừng mang khẩu hiệu chuunibyo vào phòng bảo vệ nghiêm túc!"
            )
        ),
        WibuTrialCase(
            id = "daru_budget",
            challengerMemberId = 3,
            title = "Khủng Hoảng Ngân Sách Figure",
            dilemmaPrompt = "Daru định dùng toàn bộ quỹ mua nguồn PC của Lab để đặt trước 3 mẫu Figure giới hạn mùa mưa nồm! Biện hộ hoặc phản bác theo Luật Wibu!",
            preferredElement = WibuElement.CHRONO,
            difficultyScoreNeeded = 60,
            rewardTokens = 320L,
            suggestedArguments = listOf(
                "Lập ngân sách rõ ràng giữa linh kiện và đồ sưu tầm!",
                "Kiểm tra độ ẩm Lab trước kẻo hỏng khớp Figure!",
                "Ưu tiên nhiệm vụ phần cứng Lab trước khi mua bốc đồng!"
            )
        ),
        WibuTrialCase(
            id = "mayuri_cinema",
            challengerMemberId = 2,
            title = "Chiến Tranh Spoiler Rạp Chiếu",
            dilemmaPrompt = "Kẻ lạ mặt đứng ngay hàng ghế trước hét to twist cuối phim anime mùa cao điểm và gây chiến Waifu War ngoài sảnh rạp!",
            preferredElement = WibuElement.FANDOM,
            difficultyScoreNeeded = 50,
            rewardTokens = 260L,
            suggestedArguments = listOf(
                "Giữ phép lịch sự nơi công cộng, tuyệt đối cấm spoil!",
                "Không sa đà Waifu War vô bổ ngoài đời thực!",
                "Đón nhận plot twist bằng cái đầu lạnh!"
            )
        ),
        WibuTrialCase(
            id = "kurisu_tsun",
            challengerMemberId = 4,
            title = "Giải Mã Phản Ứng Tsundere",
            dilemmaPrompt = "Ai đó vừa gọi Kurisu là 'Christina' khi cô ấy đang lén nghe Character Song trong phòng Lab, khiến hệ thống Amadeus chuyển trạng thái cảnh báo đỏ!",
            preferredElement = WibuElement.PSYCHE,
            difficultyScoreNeeded = 65,
            rewardTokens = 360L,
            suggestedArguments = listOf(
                "Đọc đúng ngữ cảnh lời từ chối Tsundere, đừng suy diễn quá đà!",
                "Thẩm định Character Song dựa trên sự ăn khớp cá tính!",
                "Giữ điểm neo thực tế trước khi bị tống ra khỏi Lab!"
            )
        ),
        WibuTrialCase(
            id = "suzuha_loop",
            challengerMemberId = 8,
            title = "Nghịch Lý Hậu Anime & Time-Loop",
            dilemmaPrompt = "Sau khi xem kết mở của bộ anime time-loop, một thành viên Lab rơi vào trầm cảm Post-Anime và tin rằng mình vừa nhảy sang nhánh Worldline khác!",
            preferredElement = WibuElement.NEURO,
            difficultyScoreNeeded = 62,
            rewardTokens = 340L,
            suggestedArguments = listOf(
                "Đừng gán ghép mọi Déjà vu thành du hành thời gian!",
                "Chuyển sang hoạt động thực tế để giải tỏa hậu Anime!",
                "Chuẩn bị backup tinh thần trước mọi cái kết mở!"
            )
        )
    )

    val quests: List<WibuQuestDef> = listOf(
        WibuQuestDef(
            id = "first_summon",
            title = "Khởi Động Cổng Triệu Hồi",
            description = "Thực hiện ít nhất 1 lượt triệu hồi Wibu Law tại Summon Altar.",
            rewardTokens = 300L,
            rewardShards = 10L,
            isUnlocked = { it.totalPulls >= 1L },
            progressText = { "${it.totalPulls.coerceAtMost(1L)}/1 lượt" }
        ),
        WibuQuestDef(
            id = "collector_10",
            title = "Thủ Thư Giáo Trình Wibu",
            description = "Sưu tầm đủ 10 Lá Luật Wibu khác nhau trong Codex.",
            rewardTokens = 500L,
            rewardShards = 20L,
            isUnlocked = { it.uniqueCardsCount >= 10 },
            progressText = { "${it.uniqueCardsCount.coerceAtMost(10)}/10 thẻ" }
        ),
        WibuQuestDef(
            id = "collector_25",
            title = "Giáo Sư Học Viện 2D",
            description = "Mở khóa 25/37 Lá Luật Wibu trong bộ giáo trình.",
            rewardTokens = 1000L,
            rewardShards = 45L,
            isUnlocked = { it.uniqueCardsCount >= 25 },
            progressText = { "${it.uniqueCardsCount.coerceAtMost(25)}/25 thẻ" }
        ),
        WibuQuestDef(
            id = "arena_first_win",
            title = "Biện Hộ Sư Bất Bại",
            description = "Chiến thắng 1 phiên Tòa Tối Cao AI trong Đấu Trường.",
            rewardTokens = 450L,
            rewardShards = 15L,
            isUnlocked = { it.arenaWins >= 1L },
            progressText = { "${it.arenaWins.coerceAtMost(1L)}/1 trận" }
        ),
        WibuQuestDef(
            id = "arena_five_wins",
            title = "Pháp Quan Reading Steiner",
            description = "Đạt 5 chiến thắng tại Đấu Trường Luật Wibu.",
            rewardTokens = 900L,
            rewardShards = 40L,
            isUnlocked = { it.arenaWins >= 5L },
            progressText = { "${it.arenaWins.coerceAtMost(5L)}/5 trận" }
        ),
        WibuQuestDef(
            id = "deck_ready",
            title = "Đội Hình 3 Đạo Luật",
            description = "Trang bị đủ 3 thẻ bài vào Bộ Bài Xuất Chiến.",
            rewardTokens = 350L,
            rewardShards = 15L,
            isUnlocked = { it.activeDeckIds.size >= 3 },
            progressText = { "${it.activeDeckIds.size.coerceAtMost(3)}/3 ô" }
        )
    )
}
