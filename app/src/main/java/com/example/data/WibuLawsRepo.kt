package com.example.data

import android.content.Context
import androidx.compose.ui.graphics.Color
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import kotlinx.serialization.json.Json

@Serializable
data class WibuLawChapterJson(
    val chapter: Int,
    val topic: String,
    val rule: String
)

@Serializable
data class WibuLawPartJson(
    @SerialName("part_id") val partId: Int,
    @SerialName("part_name") val partName: String,
    val chapters: List<WibuLawChapterJson>
)

@Serializable
data class WibuLawsDocJson(
    val title: String,
    val editor: String,
    val target: String,
    val parts: List<WibuLawPartJson>
)

enum class WibuRarity(
    val level: Int,
    val label: String,
    val mainColor: Color,
    val coreColor: Color,
    val rateBp: Int,
    val burstMs: Int,
    val flashPeakAlpha: Float,
    val rayWidthDp: Float,
    val avatarMemberId: Int,
    val daruGivesWallpaper: Boolean
) {
    N(0, "N", Color(0xFF2ECC71), Color(0xFFC6F6D5), 6050, 800, 0.10f, 2f, 2, false),
    R(1, "R", Color(0xFF3B82F6), Color(0xFFBFDBFE), 2400, 900, 0.13f, 2f, 6, false),
    SR(2, "SR", Color(0xFFFF4FA0), Color(0xFFFFD1E6), 1000, 1000, 0.17f, 2f, 7, true),
    SSR(3, "SSR", Color(0xFFFFC21A), Color(0xFFFFF0A8), 400, 1250, 0.23f, 3f, 5, false),
    UR(4, "UR", Color(0xFFFF1E1E), Color(0xFFFFB3A6), 150, 1700, 0.34f, 4f, 4, false);

    val poolCopies: Int get() = 1 shl (4 - level)

    companion object {
        fun fromLevel(level: Int): WibuRarity = entries.getOrElse(level) { N }
    }
}

data class WibuLawCard(
    val index: Int,
    val id: Int,
    val partId: Int,
    val partName: String,
    val partShort: String,
    val topic: String,
    val rule: String,
    val rarity: WibuRarity
)

object WibuLawsRepo {
    private val json = Json { ignoreUnknownKeys = true }

    var docTitle: String = "Giáo trình Chính quy Wibu học Nâng cao"
        private set
    var docEditor: String = "Makise Kurisu (Lab Member #004)"
        private set
    var cards: List<WibuLawCard> = emptyList()
        private set

    fun ensureLoaded(context: Context) {
        if (cards.isNotEmpty()) return
        val raw = context.assets.open("wibu_laws_v2.json").bufferedReader().use { it.readText() }
        val doc = json.decodeFromString<WibuLawsDocJson>(raw)
        docTitle = doc.title
        docEditor = doc.editor
        val list = mutableListOf<WibuLawCard>()
        var idx = 0
        for (part in doc.parts) {
            val rarity = WibuRarity.fromLevel((part.partId - 1).coerceIn(0, 4))
            val shortName = part.partName.substringBefore(":").trim()
            for (ch in part.chapters) {
                list += WibuLawCard(
                    index = idx++,
                    id = ch.chapter,
                    partId = part.partId,
                    partName = part.partName,
                    partShort = shortName,
                    topic = ch.topic,
                    rule = ch.rule,
                    rarity = rarity
                )
            }
        }
        cards = list
    }

    fun cardsByRarity(rarity: WibuRarity): List<WibuLawCard> = cards.filter { it.rarity == rarity }

    fun indexById(id: Int): Int = cards.indexOfFirst { it.id == id }

    fun buildAmadeusReviewPrompt(card: WibuLawCard): String {
        return "Người dùng muốn nghe đánh giá về thẻ luật Wibu độ hiếm ${card.rarity.label} " +
            "(số ${card.id}, ${card.partName}). Chủ đề: ${card.topic} Luật: ${card.rule} " +
            "Hãy đọc luật này đúng giọng Amadeus, nhận xét ngắn 1-2 câu rồi hỏi người dùng nghĩ gì."
    }
}
