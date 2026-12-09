package com.example.ui.navigation

import kotlinx.serialization.Serializable

@Serializable
sealed interface AppRoute {
    @Serializable data object SummonHub : AppRoute
    @Serializable data object Codex : AppRoute
    @Serializable data object Arena : AppRoute
    @Serializable data object Bounties : AppRoute
    @Serializable data object HallOfFame : AppRoute
}
