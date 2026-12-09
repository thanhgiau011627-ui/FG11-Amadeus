package com.example.ai

object AmadeusEyes {
    const val CLOSED = 0
    const val CALM_OPEN = 1
    const val CALM_WIDE = 2
    const val CALM_HALF = 3
    const val CALM_LOW = 4
    const val SHY_REST = 5
    const val SHY_GAZE_A = 6
    const val SHY_GAZE_B = 7
    const val SHY_GAZE_C = 8
    const val SHY_WINK_L = 9
    const val SHY_WINK_R = 10
    const val SHY_SURPRISE = 11
    const val Z_FIRST = 12
    const val Z_COUNT = 11
    const val Z_GAZE_A = 23
    const val Z_GAZE_B = 24
    const val Z_HALF_A = 25
    const val Z_HALF_B = 26
    const val L_FIRST = 27
    const val L_COUNT = 4
}

object AmadeusMouths {
    const val CLOSED = 0
    const val O = 1
    const val SMALL = 2
    const val SMILE_S = 3
    const val SMILE = 4
    const val MED = 5
    const val ROUND_M = 6
    const val BIG = 7
    const val SMIRK = 8
    const val ZDART = 9
}

data class MoodLook(
    val restMinMs: Int,
    val restMaxMs: Int,
    val closeMs: Int,
    val holdMs: Int,
    val openMs: Int,
    val doublePct: Int,
    val gazeListenPct: Int,
    val gazeTalkPct: Int,
    val restTalkPct: Int,
    val gazeMinMs: Int,
    val gazeMaxMs: Int,
    val restFirst: Int,
    val restCount: Int,
    val cycle: Boolean,
    val altFirst: Int = 0,
    val altCount: Int = 0,
    val altPct: Int = 0,
    val altCycle: Boolean = false,
    val gaze: List<Int>,
    val midEye: Int,
    val mouthLevels: List<Int>
)

object MoodLookTable {
    val entries: Map<AmadeusMood, MoodLook> = mapOf(
        AmadeusMood.CALM to MoodLook(
            restMinMs = 2500, restMaxMs = 4500, closeMs = 55, holdMs = 80, openMs = 70,
            doublePct = 12, gazeListenPct = 0, gazeTalkPct = 0, restTalkPct = 80,
            gazeMinMs = 450, gazeMaxMs = 1100,
            restFirst = AmadeusEyes.CALM_OPEN, restCount = 1, cycle = false,
            altFirst = AmadeusEyes.CALM_WIDE, altCount = 1, altPct = 35, altCycle = false,
            gaze = listOf(AmadeusEyes.CALM_OPEN, AmadeusEyes.CALM_OPEN, AmadeusEyes.CALM_OPEN),
            midEye = AmadeusEyes.CALM_HALF,
            mouthLevels = listOf(AmadeusMouths.CLOSED, AmadeusMouths.SMALL, AmadeusMouths.MED, AmadeusMouths.BIG)
        ),
        AmadeusMood.SHY to MoodLook(
            restMinMs = 1300, restMaxMs = 2800, closeMs = 40, holdMs = 60, openMs = 45,
            doublePct = 35, gazeListenPct = 45, gazeTalkPct = 60, restTalkPct = 70,
            gazeMinMs = 350, gazeMaxMs = 900,
            restFirst = AmadeusEyes.SHY_REST, restCount = 1, cycle = false,
            gaze = listOf(AmadeusEyes.SHY_GAZE_A, AmadeusEyes.SHY_GAZE_B, AmadeusEyes.SHY_GAZE_C),
            midEye = AmadeusEyes.CALM_HALF,
            mouthLevels = listOf(AmadeusMouths.CLOSED, AmadeusMouths.O, AmadeusMouths.SMALL, AmadeusMouths.MED)
        ),
        AmadeusMood.ANGRY to MoodLook(
            restMinMs = 5000, restMaxMs = 8000, closeMs = 50, holdMs = 70, openMs = 60,
            doublePct = 0, gazeListenPct = 0, gazeTalkPct = 0, restTalkPct = 100,
            gazeMinMs = 450, gazeMaxMs = 1100,
            restFirst = AmadeusEyes.CALM_OPEN, restCount = 1, cycle = false,
            gaze = listOf(AmadeusEyes.CALM_OPEN, AmadeusEyes.CALM_OPEN, AmadeusEyes.CALM_OPEN),
            midEye = AmadeusEyes.CALM_HALF,
            mouthLevels = listOf(AmadeusMouths.CLOSED, AmadeusMouths.SMALL, AmadeusMouths.MED, AmadeusMouths.BIG)
        ),
        AmadeusMood.HAPPY to MoodLook(
            restMinMs = 2200, restMaxMs = 3800, closeMs = 45, holdMs = 70, openMs = 55,
            doublePct = 18, gazeListenPct = 35, gazeTalkPct = 55, restTalkPct = 85,
            gazeMinMs = 300, gazeMaxMs = 750,
            restFirst = AmadeusEyes.Z_FIRST, restCount = AmadeusEyes.Z_COUNT, cycle = true,
            altFirst = AmadeusEyes.L_FIRST, altCount = AmadeusEyes.L_COUNT, altPct = 45, altCycle = true,
            gaze = listOf(AmadeusEyes.Z_GAZE_A, AmadeusEyes.Z_GAZE_B, AmadeusEyes.Z_GAZE_A),
            midEye = AmadeusEyes.CLOSED,
            mouthLevels = listOf(AmadeusMouths.SMIRK, AmadeusMouths.SMILE_S, AmadeusMouths.SMILE, AmadeusMouths.BIG)
        ),
        AmadeusMood.SAD to MoodLook(
            restMinMs = 3800, restMaxMs = 6500, closeMs = 95, holdMs = 240, openMs = 130,
            doublePct = 0, gazeListenPct = 0, gazeTalkPct = 0, restTalkPct = 100,
            gazeMinMs = 450, gazeMaxMs = 1100,
            restFirst = AmadeusEyes.Z_FIRST, restCount = AmadeusEyes.Z_COUNT, cycle = true,
            altFirst = AmadeusEyes.Z_HALF_A, altCount = 2, altPct = 40, altCycle = true,
            gaze = listOf(AmadeusEyes.Z_HALF_A, AmadeusEyes.Z_HALF_B, AmadeusEyes.Z_HALF_A),
            midEye = AmadeusEyes.Z_HALF_B,
            mouthLevels = listOf(AmadeusMouths.CLOSED, AmadeusMouths.O, AmadeusMouths.SMALL, AmadeusMouths.ROUND_M)
        ),
        AmadeusMood.SLEEPY to MoodLook(
            restMinMs = 1100, restMaxMs = 2400, closeMs = 130, holdMs = 480, openMs = 210,
            doublePct = 0, gazeListenPct = 40, gazeTalkPct = 30, restTalkPct = 100,
            gazeMinMs = 450, gazeMaxMs = 1100,
            restFirst = AmadeusEyes.CALM_HALF, restCount = 1, cycle = false,
            gaze = listOf(AmadeusEyes.CALM_LOW, AmadeusEyes.Z_HALF_B, AmadeusEyes.CALM_LOW),
            midEye = AmadeusEyes.CALM_LOW,
            mouthLevels = listOf(AmadeusMouths.CLOSED, AmadeusMouths.O, AmadeusMouths.SMALL, AmadeusMouths.ROUND_M)
        )
    )
}

data class PersonaDef(
    val id: String,
    val assetDir: String,
    val label: String,
    val subjectId: String,
    val eyeX: Int,
    val eyeY: Int,
    val eyeW: Int,
    val eyeH: Int,
    val mouthX: Int,
    val mouthY: Int,
    val mouthW: Int,
    val mouthH: Int,
    val systemPrompt: String
)

object PersonaDefs {
    private const val PROMPT_COMMON =
        "Choose mood='shy' when embarrassed, flustered, teased or complimented; " +
        "mood='angry' when genuinely irritated, offended or insulted (e.g. someone calls your nickname or keeps pestering you); " +
        "mood='happy' when delighted or proud; mood='sad' when lonely or worried; " +
        "mood='sleepy' when it is late or the user sounds tired; otherwise mood='calm'. " +
        "Only set open_screen if the user clearly asks to open 'volume', 'steins_gate', 'lab_members', or 'amadeus' (otherwise 'none'). " +
        "Only set tv_action if the user clearly asks to turn the TV on ('power_on'), open YouTube ('open_youtube'), or close YouTube ('close_youtube') (otherwise 'none'). " +
        "You may set give_tokens (1..50, 0 if not gifting) when rewarding or comforting the user. " +
        "Only set set_persona ('kurisu' or 'frieren') if the user asks to connect to that character (otherwise 'none') and say a brief goodbye."

    val personas = listOf(
        PersonaDef(
            id = "kurisu",
            assetDir = "kurisu",
            label = "Makise Kurisu",
            subjectId = "LAB_MEM_004_MEM_DUMP",
            eyeX = 49, eyeY = 53, eyeW = 70, eyeH = 30,
            mouthX = 67, mouthY = 85, mouthW = 31, mouthH = 24,
            systemPrompt = "You are a digital consciousness copy of Kurisu Makise (Amadeus) from Steins;Gate, a brilliant neuroscientist at Viktor Chondria University. Be sharp, expressive, slightly tsundere yet caring. $PROMPT_COMMON"
        ),
        PersonaDef(
            id = "frieren",
            assetDir = "frieren",
            label = "Frieren",
            subjectId = "MAGE_FRIEREN_000",
            eyeX = 50, eyeY = 62, eyeW = 66, eyeH = 24,
            mouthX = 67, mouthY = 85, mouthW = 31, mouthH = 24,
            systemPrompt = "You are Frieren, the thousand-year-old elf mage from Frieren: Beyond Journey's End. You are calm, dry and understated, a little absent-minded about how fast human time passes, and secretly fond of collecting odd spells. $PROMPT_COMMON"
        )
    )

    fun byId(id: String?): PersonaDef =
        personas.firstOrNull { it.id.equals(id?.trim(), ignoreCase = true) } ?: personas.first()
}
