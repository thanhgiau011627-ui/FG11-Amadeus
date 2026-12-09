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

enum class WibuElement(
    val key: String,
    val displayName: String,
    val color: Color
) {
    NEURO("NEURO", "Thần Kinh 2D", Color(0xFF00E5FF)),
    FANDOM("FANDOM", "Nhân Chủng Fandom", Color(0xFF60A5FA)),
    PSYCHE("PSYCHE", "Tâm Lý Tầng Sâu", Color(0xFFFF4FA0)),
    CHRONO("CHRONO", "Tối Ưu Thời Gian", Color(0xFFFFB020)),
    THESIS("THESIS", "Luận Án Tối Thượng", Color(0xFFFF3B5C));

    companion object {
        fun fromPartId(partId: Int): WibuElement = when (partId) {
            1 -> NEURO
            2 -> FANDOM
            3 -> PSYCHE
            4 -> CHRONO
            else -> THESIS
        }
    }
}

enum class WibuRarity(
    val level: Int,
    val label: String,
    val mainColor: Color,
    val coreColor: Color,
    val rateBp: Int,
    val burstMs: Int,
    val flashPeakAlpha: Float,
    val basePower: Int,
    val duplicateShards: Int,
    val daruGivesWallpaper: Boolean
) {
    N(0, "N", Color(0xFF2ECC71), Color(0xFFC6F6D5), 5800, 800, 0.14f, 100, 2, false),
    R(1, "R", Color(0xFF3B82F6), Color(0xFFBFDBFE), 2500, 900, 0.18f, 220, 5, false),
    SR(2, "SR", Color(0xFFFF4FA0), Color(0xFFFFD1E6), 1100, 1050, 0.24f, 480, 12, true),
    SSR(3, "SSR", Color(0xFFFFC21A), Color(0xFFFFF0A8), 440, 1300, 0.30f, 950, 25, false),
    UR(4, "UR", Color(0xFFFF2E4D), Color(0xFFFFB8C2), 160, 1700, 0.42f, 1800, 60, false);

    val poolCopies: Int get() = 1 shl (4 - level)

    companion object {
        fun fromLevel(level: Int): WibuRarity = entries.getOrElse(level) { N }
        fun fromLabel(label: String?): WibuRarity =
            entries.firstOrNull { it.label.equals(label?.trim(), ignoreCase = true) } ?: N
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
    val rarity: WibuRarity,
    val element: WibuElement
) {
    fun powerAtStar(star: Int): Int {
        val clamped = star.coerceIn(1, 5)
        return (rarity.basePower + (id * 7)) * (100 + (clamped - 1) * 35) / 100
    }
}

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
            val element = WibuElement.fromPartId(part.partId)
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
                    rarity = rarity,
                    element = element
                )
            }
        }
        cards = list
    }

    fun cardsByRarity(rarity: WibuRarity): List<WibuLawCard> = cards.filter { it.rarity == rarity }

    fun cardById(id: Int): WibuLawCard? = cards.firstOrNull { it.id == id }
}
