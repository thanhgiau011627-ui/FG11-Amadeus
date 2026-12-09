package com.example.services

import java.time.Instant
import java.time.LocalDate
import java.time.LocalTime
import java.time.ZoneId
import kotlin.math.PI
import kotlin.math.acos
import kotlin.math.cos
import kotlin.math.roundToInt
import kotlin.math.sin
import kotlin.math.tan

data class SolarTimes(
    val sunriseHour: Int,
    val sunriseMinute: Int,
    val sunsetHour: Int,
    val sunsetMinute: Int
) {
    val sunriseFormatted: String get() = "%02d:%02d".format(sunriseHour, sunriseMinute)
    val sunsetFormatted: String get() = "%02d:%02d".format(sunsetHour, sunsetMinute)

    fun isDaytime(now: LocalTime = LocalTime.now()): Boolean {
        val cur = now.hour * 60 + now.minute
        val rise = sunriseHour * 60 + sunriseMinute
        val set = sunsetHour * 60 + sunsetMinute
        return cur in rise until set
    }
}

object TimeSolarCalculator {
    // NOAA local solar calculator ported from TimeManager.cpp (defaults to Ho Chi Minh City 10.7769, 106.7009 or local timezone)
    fun computeSolarTimes(
        lat: Double = 10.7769,
        lng: Double = 106.7009,
        date: LocalDate = LocalDate.now(),
        zone: ZoneId = ZoneId.systemDefault()
    ): SolarTimes {
        val tzOffsetMin = zone.rules.getOffset(Instant.now()).totalSeconds / 60
        val dayOfYear = date.dayOfYear
        val rad = PI / 180.0
        val g = 2.0 * PI / 365.0 * (dayOfYear - 1)
        val eqtime = 229.18 * (0.000075 + 0.001868 * cos(g) - 0.032077 * sin(g) -
            0.014615 * cos(2 * g) - 0.040849 * sin(2 * g))
        val decl = 0.006918 - 0.399912 * cos(g) + 0.070257 * sin(g) -
            0.006758 * cos(2 * g) + 0.000907 * sin(2 * g) -
            0.002697 * cos(3 * g) + 0.00148 * sin(3 * g)

        val latR = lat * rad
        val c = cos(90.833 * rad) / (cos(latR) * cos(decl)) - tan(latR) * tan(decl)
        if (c < -1.0 || c > 1.0) {
            return SolarTimes(6, 0, 18, 0)
        }
        val haDeg = acos(c) / rad
        var rise = (720.0 - 4.0 * (lng + haDeg) - eqtime).roundToInt() + tzOffsetMin
        var set = (720.0 - 4.0 * (lng - haDeg) - eqtime).roundToInt() + tzOffsetMin
        rise = ((rise % 1440) + 1440) % 1440
        set = ((set % 1440) + 1440) % 1440
        return SolarTimes(rise / 60, rise % 60, set / 60, set % 60)
    }

    fun currentPeriodKey(): String {
        val date = LocalDate.now()
        val solar = computeSolarTimes(date = date)
        val phase = if (solar.isDaytime()) "D" else "N"
        return "${date}_$phase"
    }

    fun localEpochDay(): Long = LocalDate.now().toEpochDay()
}
