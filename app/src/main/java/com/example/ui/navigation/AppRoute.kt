package com.example.ui.navigation

import kotlinx.serialization.Serializable

@Serializable
sealed interface AppRoute {
    @Serializable data object Boot : AppRoute
    @Serializable data object SteinsGate : AppRoute
    @Serializable data object Home : AppRoute
    @Serializable data object Amadeus : AppRoute
    @Serializable data object AIChat : AppRoute
    @Serializable data object Analog : AppRoute
    @Serializable data object Volume : AppRoute
    @Serializable data object LabMembers : AppRoute
    @Serializable data object Summon : AppRoute
    @Serializable data object SmartHome : AppRoute
    @Serializable data object Music : AppRoute
    @Serializable data object Config : AppRoute
}
