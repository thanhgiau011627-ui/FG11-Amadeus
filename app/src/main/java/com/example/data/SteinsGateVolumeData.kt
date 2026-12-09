package com.example.data

import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.cosh
import kotlin.math.exp
import kotlin.math.ln
import kotlin.math.roundToInt
import kotlin.math.sin
import kotlin.math.sinh
import kotlin.math.tanh

enum class MathFormulaId(val label: String) {
    F1_EXP_SIN_PHASE("f1: Quantum Exp Phase"),
    F2_INTEGRAL_POLY("f2: Poly Integral"),
    F3_LOG_RESONANCE("f3: Log Resonance"),
    F4_HYPERBOLIC("f4: Hyperbolic Plane"),
    F5_KERR_DERIV("f5: Kerr Gap Deriv"),
    F6_TAYLOR_CHAOS("f6: Taylor Chaos"),
    F7_COSH_PHASE("f7: Cosh Potential"),
    F8_DAMPED_WAVE("f8: Damped Q-Wave"),
    F9_RATIONAL_FLUX("f9: Nonlinear Flux"),
    F10_OMEGA_SYNTH("f10: Omega Synth")
}

data class VolumeOption(
    val text: String,
    val v0: Float,
    val isCorrect: Boolean
)

data class VolumeQuestion(
    val id: Int,
    val question: String,
    val options: List<VolumeOption>,
    val questionFormula: MathFormulaId
)

object SteinsGateVolumeData {
    val questions: List<VolumeQuestion> = listOf(
        VolumeQuestion(
            1,
            "Which Divergence number appears on Okabe's first D-Mail?",
            listOf(
                VolumeOption("A. 0.571024%", -20f, false),
                VolumeOption("B. 1.048596%", 45f, true),
                VolumeOption("C. 1.130205%", 10f, false),
                VolumeOption("D. 0.000000%", -55f, false)
            ),
            MathFormulaId.F1_EXP_SIN_PHASE
        ),
        VolumeQuestion(
            2,
            "In Steins;Gate 0, which Divergence marks Amadeus?",
            listOf(
                VolumeOption("A. 1.048596%", 5f, false),
                VolumeOption("B. 0.337187%", -35f, false),
                VolumeOption("C. 1.130205%", 50f, true),
                VolumeOption("D. 2.615074%", -45f, false)
            ),
            MathFormulaId.F2_INTEGRAL_POLY
        ),
        VolumeQuestion(
            3,
            "Who is Lab Mem 004 and the prototype of AI Amadeus?",
            listOf(
                VolumeOption("A. Shiina Mayuri", -15f, false),
                VolumeOption("B. Kiryu Moeka", -40f, false),
                VolumeOption("C. Makise Kurisu", 55f, true),
                VolumeOption("D. Amane Suzuha", 5f, false)
            ),
            MathFormulaId.F3_LOG_RESONANCE
        ),
        VolumeQuestion(
            4,
            "Which device combines a microwave and phone for D-Mail?",
            listOf(
                VolumeOption("A. Divergence Meter", -25f, false),
                VolumeOption("B. Time Leap Machine", 10f, false),
                VolumeOption("C. IBN 5100", -15f, false),
                VolumeOption("D. PhoneWave (name to change)", 45f, true)
            ),
            MathFormulaId.F4_HYPERBOLIC
        ),
        VolumeQuestion(
            5,
            "How does the Time Leap Machine transmit memory data?",
            listOf(
                VolumeOption("A. Ultra-low frequency radio", -15f, false),
                VolumeOption("B. X-rays via SERN Kerr blackhole", 50f, true),
                VolumeOption("C. SERN satellite optical fiber", -30f, false),
                VolumeOption("D. Onboard SD memory card", -65f, false)
            ),
            MathFormulaId.F5_KERR_DERIV
        ),
        VolumeQuestion(
            6,
            "Which vintage computer decrypts SERN's database?",
            listOf(
                VolumeOption("A. IBM System/360", -20f, false),
                VolumeOption("B. IBN 5100", 55f, true),
                VolumeOption("C. Altair 8800", -35f, false),
                VolumeOption("D. Sharp X68000", -15f, false)
            ),
            MathFormulaId.F6_TAYLOR_CHAOS
        ),
        VolumeQuestion(
            7,
            "What happens to Mayuri's pocket watch when fate nears?",
            listOf(
                VolumeOption("A. Triggers Time Leap Machine", -25f, false),
                VolumeOption("B. Unlocks SERN server room", -45f, false),
                VolumeOption("C. Stops at the fateful moment", 45f, true),
                VolumeOption("D. Measures Amadeus EM signal", -15f, false)
            ),
            MathFormulaId.F7_COSH_PHASE
        ),
        VolumeQuestion(
            8,
            "What alias does Okabe use against the Organization?",
            listOf(
                VolumeOption("A. John Titor", -15f, false),
                VolumeOption("B. Hououin Kyouma", 60f, true),
                VolumeOption("C. Leskinen", -75f, false),
                VolumeOption("D. Super Hacka", 10f, false)
            ),
            MathFormulaId.F8_DAMPED_WAVE
        ),
        VolumeQuestion(
            9,
            "Who claims to be from 2036 on the @channel board?",
            listOf(
                VolumeOption("A. Hashida Itaru", -20f, false),
                VolumeOption("B. Amane Suzuha", 50f, true),
                VolumeOption("C. Faris NyanNyan", -30f, false),
                VolumeOption("D. Urushibara Luka", -25f, false)
            ),
            MathFormulaId.F9_RATIONAL_FLUX
        ),
        VolumeQuestion(
            10,
            "What is Hououin Kyouma's signature catchphrase?",
            listOf(
                VolumeOption("A. Tuturu~!", -10f, false),
                VolumeOption("B. El Psy Kongroo.", 60f, true),
                VolumeOption("C. Deceive the world.", 15f, false),
                VolumeOption("D. Chaos Gate opened!", -35f, false)
            ),
            MathFormulaId.F10_OMEGA_SYNTH
        )
    )

    fun normalizeToVolume(rawV: Float): Int {
        if (!rawV.isFinite()) return 50
        return rawV.roundToInt().coerceIn(0, 100)
    }

    fun evalFormulaById(formula: MathFormulaId, v0: Float, s: Float): Float {
        val pi = PI.toFloat()
        val u = (abs(v0) * 0.01f).coerceAtMost(1f)
        return when (formula) {
            MathFormulaId.F1_EXP_SIN_PHASE -> {
                val base = 100f * (exp(2.2f * u) - 1f) / (exp(2.2f) - 1f)
                base * exp(-0.45f * s) + 32f * sin(0.5f * pi * s)
            }
            MathFormulaId.F2_INTEGRAL_POLY -> {
                val base = 100f * u * u
                base * (1f - 0.25f * s) + (35f * s * s) - (10f * s * s * s)
            }
            MathFormulaId.F3_LOG_RESONANCE -> {
                val base = 100f * ln(1f + 19f * u) / ln(20f)
                base * abs(cos(0.5f * pi * s)) + 22f * ln(1f + 4f * s)
            }
            MathFormulaId.F4_HYPERBOLIC -> {
                val base = 100f * tanh(2.5f * u) / tanh(2.5f)
                base * (1f - 0.36f * s) + 36f * (1f - exp(-2f * s))
            }
            MathFormulaId.F5_KERR_DERIV -> {
                val base = 100f * u + 10f * sin(2f * pi * u)
                base * (1f - 0.4f * s) + 30f * s * exp(-s) + 10f * s
            }
            MathFormulaId.F6_TAYLOR_CHAOS -> {
                val base = 100f * (0.25f * u + 0.75f * u * u * u)
                val s2 = s * s
                base * (1f - 0.5f * s2 + (s2 * s2) / 24f) + 45f * s2 * (1f - 0.3f * s)
            }
            MathFormulaId.F7_COSH_PHASE -> {
                val base = 100f * (cosh(2.5f * u) - 1f) / (cosh(2.5f) - 1f)
                base * (1f - 0.35f * s) + 35f * s * abs(cos(v0 / 60f))
            }
            MathFormulaId.F8_DAMPED_WAVE -> {
                val base = 100f * (1f - exp(-3f * u)) / (1f - exp(-3f))
                base * exp(-0.5f * s) * (0.5f + 0.5f * cos(2f * pi * s)) + 36f * (1f - exp(-(s * s)))
            }
            MathFormulaId.F9_RATIONAL_FLUX -> {
                val base = 100f * (2.5f * u) / (1f + 1.5f * u)
                val denom = 1f + 0.01f * abs(v0)
                base * (1f - 0.35f * s) + (34f * s) / denom
            }
            MathFormulaId.F10_OMEGA_SYNTH -> {
                val sh = sin(0.5f * pi * u)
                val base = 100f * sh * sh
                val sp = sin(pi * s)
                base * (1f - 0.3f * sinh(s)) + 28f * s + 20f * sp * sp
            }
        }
    }

    // Simpson's rule integration over s in [0, 1] used on subsequent wrong attempts
    fun integrateSimpson(formula: MathFormulaId, v0: Float, steps: Int = 20): Float {
        val n = if (steps % 2 == 0) steps else steps + 1
        val h = 1f / n
        var sum = evalFormulaById(formula, v0, 0f) + evalFormulaById(formula, v0, 1f)
        for (i in 1 until n) {
            val weight = if (i % 2 == 0) 2f else 4f
            sum += weight * evalFormulaById(formula, v0, i * h)
        }
        return sum * (h / 3f)
    }
}
