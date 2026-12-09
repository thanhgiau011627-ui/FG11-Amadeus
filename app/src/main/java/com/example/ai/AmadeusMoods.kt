package com.example.ai

import androidx.compose.ui.graphics.Color
import java.util.concurrent.CopyOnWriteArrayList

enum class AmadeusMood(
    val id: Int,
    val key: String,
    val tag: String,
    val color: Color,
    val isShyArt: Boolean = false
) {
    CALM(0, "calm", "[CALM]", Color(0xFF00E5FF)),
    SHY(1, "shy", "[SHY]", Color(0xFFFF66AA), isShyArt = true),
    ANGRY(2, "angry", "[AGRY]", Color(0xFFFF3333)),
    HAPPY(3, "happy", "[HAPPY]", Color(0xFFFFD84D)),
    SAD(4, "sad", "[SAD]", Color(0xFF6FA8FF)),
    SLEEPY(5, "sleepy", "[ZZZ]", Color(0xFFB39DDB));

    companion object {
        fun fromKey(key: String?): AmadeusMood {
            val norm = key?.trim()?.lowercase().orEmpty()
            return entries.firstOrNull { it.key == norm } ?: CALM
        }

        fun fromId(id: Int): AmadeusMood = entries.getOrElse(id) { CALM }
    }
}

object MoodEvents {
    private val angryExitListeners = CopyOnWriteArrayList<() -> Unit>()
    private val exitListeners = CopyOnWriteArrayList<(AmadeusMood) -> Unit>()
    private val changeListeners = CopyOnWriteArrayList<(AmadeusMood, AmadeusMood) -> Unit>()

    fun onAngryExit(listener: () -> Unit) {
        angryExitListeners.add(listener)
    }

    fun onExit(listener: (AmadeusMood) -> Unit) {
        exitListeners.add(listener)
    }

    fun onChange(listener: (AmadeusMood, AmadeusMood) -> Unit) {
        changeListeners.add(listener)
    }

    fun fireAngryExit() {
        angryExitListeners.forEach { it() }
    }

    fun fireExit(mood: AmadeusMood) {
        exitListeners.forEach { it(mood) }
    }

    fun fireChange(from: AmadeusMood, to: AmadeusMood) {
        if (from != to) changeListeners.forEach { it(from, to) }
    }
}
