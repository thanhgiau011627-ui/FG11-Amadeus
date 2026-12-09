package com.example.data

import android.content.Context
import androidx.datastore.core.DataStore
import androidx.datastore.preferences.core.Preferences
import androidx.datastore.preferences.core.booleanPreferencesKey
import androidx.datastore.preferences.core.edit
import androidx.datastore.preferences.core.intPreferencesKey
import androidx.datastore.preferences.core.longPreferencesKey
import androidx.datastore.preferences.core.stringPreferencesKey
import androidx.datastore.preferences.preferencesDataStore
import com.example.BuildConfig
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.map

private val Context.dataStore: DataStore<Preferences> by preferencesDataStore(name = "amadeus_os_prefs")

data class AiUserConfig(
    val personaId: String = "kurisu",
    val customPromptOverride: String = "",
    val modelName: String = "gemini-4-hydrogen",
    val voiceName: String = "Aoede",
    val speechRate: Float = 1.0f,
    val speechPitch: Float = 1.08f,
    val keepAliveMs: Int = 90000
)

data class SmartHomeConfig(
    val host: String = "io.adafruit.com",
    val port: Int = 1883,
    val user: String = "dzes",
    val key: String = BuildConfig.MQTT_KEY.takeUnless { it == "YOUR_ADAFRUIT_IO_KEY" }.orEmpty()
)

data class TvConfig(
    val ip: String = BuildConfig.TV_IP,
    val mac: String = BuildConfig.TV_MAC,
    val ytPool: String = "",
    val ytUsed: String = "",
    val autoOpenYt: Boolean = false
)

data class GachaSaveData(
    val tokens: Int = 20000,
    val dayClaimed: Long = 0L,
    val moodScalePct: Int = 100,
    val moodDailyCap: Int = 1000,
    val moodDay: Long = 0L,
    val moodGain: Int = 0,
    val ownedJson: String = "{}",
    val poolJson: String = "{}"
)

class AppPreferencesRepo(private val context: Context) {
    private object Keys {
        val HOME_TILE_ORDER = stringPreferencesKey("home_tile_order")
        val WALLPAPER_OVERRIDE_PERIOD = stringPreferencesKey("wallpaper_override_period")
        val DISPLAY_BRIGHTNESS = intPreferencesKey("display_brightness")
        val DISPLAY_INVERT = booleanPreferencesKey("display_invert")

        val PASSCODE = stringPreferencesKey("lab_passcode")
        val VOICE_WAKE_KEY = stringPreferencesKey("voice_wake_key")

        val PERSONA_ID = stringPreferencesKey("ai_persona_id")
        val AI_CUSTOM_PROMPT = stringPreferencesKey("ai_custom_prompt")
        val AI_MODEL = stringPreferencesKey("ai_model")
        val AI_VOICE = stringPreferencesKey("ai_voice")
        val AI_SPEECH_RATE = stringPreferencesKey("ai_speech_rate")
        val AI_SPEECH_PITCH = stringPreferencesKey("ai_speech_pitch")
        val AI_KEEP_ALIVE_MS = intPreferencesKey("ai_keep_alive_ms")

        val MQTT_HOST = stringPreferencesKey("mqtt_host")
        val MQTT_PORT = intPreferencesKey("mqtt_port")
        val MQTT_USER = stringPreferencesKey("mqtt_user")
        val MQTT_KEY = stringPreferencesKey("mqtt_key")

        val TV_IP = stringPreferencesKey("tv_ip")
        val TV_MAC = stringPreferencesKey("tv_mac")
        val YT_POOL = stringPreferencesKey("yt_pool")
        val YT_USED = stringPreferencesKey("yt_used")
        val YT_AUTO_OPEN = booleanPreferencesKey("yt_auto_open")

        val GACHA_TOKENS = intPreferencesKey("gacha_tokens")
        val GACHA_DAY_CLAIMED = longPreferencesKey("gacha_day_claimed")
        val GACHA_MOOD_SCALE = intPreferencesKey("gacha_mood_scale")
        val GACHA_MOOD_CAP = intPreferencesKey("gacha_mood_cap")
        val GACHA_MOOD_DAY = longPreferencesKey("gacha_mood_day")
        val GACHA_MOOD_GAIN = intPreferencesKey("gacha_mood_gain")
        val GACHA_OWNED_JSON = stringPreferencesKey("gacha_owned_json")
        val GACHA_POOL_JSON = stringPreferencesKey("gacha_pool_json")
    }

    val homeTileOrderFlow: Flow<List<Int>> = context.dataStore.data.map { prefs ->
        val raw = prefs[Keys.HOME_TILE_ORDER]
        val parsed = raw?.split(",")?.mapNotNull { it.toIntOrNull() }?.distinct()?.filter { it in 0..7 }
        if (parsed != null && parsed.size == 8) parsed else (0..7).toList()
    }

    suspend fun saveHomeTileOrder(order: List<Int>) {
        context.dataStore.edit { it[Keys.HOME_TILE_ORDER] = order.joinToString(",") }
    }

    val wallpaperOverridePeriodFlow: Flow<String> = context.dataStore.data.map {
        it[Keys.WALLPAPER_OVERRIDE_PERIOD].orEmpty()
    }

    suspend fun setWallpaperOverridePeriod(periodKey: String) {
        context.dataStore.edit { it[Keys.WALLPAPER_OVERRIDE_PERIOD] = periodKey }
    }

    val displayBrightnessFlow: Flow<Int> = context.dataStore.data.map {
        (it[Keys.DISPLAY_BRIGHTNESS] ?: 100).coerceIn(20, 100)
    }

    val displayInvertFlow: Flow<Boolean> = context.dataStore.data.map {
        it[Keys.DISPLAY_INVERT] ?: false
    }

    suspend fun setDisplaySettings(brightness: Int, invert: Boolean) {
        context.dataStore.edit {
            it[Keys.DISPLAY_BRIGHTNESS] = brightness.coerceIn(20, 100)
            it[Keys.DISPLAY_INVERT] = invert
        }
    }

    val passcodeFlow: Flow<String> = context.dataStore.data.map {
        it[Keys.PASSCODE]?.takeIf { p -> p.isNotEmpty() } ?: "1234"
    }

    suspend fun setPasscode(newCode: String) {
        context.dataStore.edit { it[Keys.PASSCODE] = newCode.ifBlank { "1234" } }
    }

    val voiceWakeKeyFlow: Flow<String> = context.dataStore.data.map {
        it[Keys.VOICE_WAKE_KEY] ?: "Hey Christina"
    }

    suspend fun setVoiceWakeKey(key: String) {
        context.dataStore.edit { it[Keys.VOICE_WAKE_KEY] = key.trim() }
    }

    val aiConfigFlow: Flow<AiUserConfig> = context.dataStore.data.map { prefs ->
        AiUserConfig(
            personaId = prefs[Keys.PERSONA_ID] ?: "kurisu",
            customPromptOverride = prefs[Keys.AI_CUSTOM_PROMPT].orEmpty(),
            modelName = prefs[Keys.AI_MODEL] ?: "gemini-4-hydrogen",
            voiceName = prefs[Keys.AI_VOICE] ?: "Aoede",
            speechRate = prefs[Keys.AI_SPEECH_RATE]?.toFloatOrNull() ?: 1.0f,
            speechPitch = prefs[Keys.AI_SPEECH_PITCH]?.toFloatOrNull() ?: 1.08f,
            keepAliveMs = prefs[Keys.AI_KEEP_ALIVE_MS] ?: 90000
        )
    }

    suspend fun getAiConfig(): AiUserConfig = aiConfigFlow.first()

    suspend fun saveAiConfig(cfg: AiUserConfig) {
        context.dataStore.edit {
            it[Keys.PERSONA_ID] = cfg.personaId
            it[Keys.AI_CUSTOM_PROMPT] = cfg.customPromptOverride
            it[Keys.AI_MODEL] = cfg.modelName
            it[Keys.AI_VOICE] = cfg.voiceName
            it[Keys.AI_SPEECH_RATE] = cfg.speechRate.toString()
            it[Keys.AI_SPEECH_PITCH] = cfg.speechPitch.toString()
            it[Keys.AI_KEEP_ALIVE_MS] = cfg.keepAliveMs.coerceIn(5000, 110000)
        }
    }

    suspend fun setPersonaId(personaId: String) {
        context.dataStore.edit { it[Keys.PERSONA_ID] = personaId }
    }

    suspend fun resetAiDefaults() {
        saveAiConfig(AiUserConfig())
    }

    val smartHomeConfigFlow: Flow<SmartHomeConfig> = context.dataStore.data.map { prefs ->
        SmartHomeConfig(
            host = prefs[Keys.MQTT_HOST]?.takeIf { it.isNotBlank() } ?: "io.adafruit.com",
            port = prefs[Keys.MQTT_PORT] ?: 1883,
            user = prefs[Keys.MQTT_USER]?.takeIf { it.isNotBlank() } ?: "dzes",
            key = BuildConfig.MQTT_KEY.takeUnless { it == "YOUR_ADAFRUIT_IO_KEY" }.orEmpty()
        )
    }

    suspend fun getSmartHomeConfig(): SmartHomeConfig = smartHomeConfigFlow.first()

    suspend fun saveSmartHomeConfig(cfg: SmartHomeConfig) {
        context.dataStore.edit {
            it[Keys.MQTT_HOST] = cfg.host.trim()
            it[Keys.MQTT_PORT] = cfg.port
            it[Keys.MQTT_USER] = cfg.user.trim()
            it[Keys.MQTT_KEY] = cfg.key.trim()
        }
    }

    val tvConfigFlow: Flow<TvConfig> = context.dataStore.data.map { prefs ->
        TvConfig(
            ip = prefs[Keys.TV_IP]?.takeIf { it.isNotBlank() } ?: BuildConfig.TV_IP,
            mac = prefs[Keys.TV_MAC]?.takeIf { it.isNotBlank() } ?: BuildConfig.TV_MAC,
            ytPool = prefs[Keys.YT_POOL].orEmpty(),
            ytUsed = prefs[Keys.YT_USED].orEmpty(),
            autoOpenYt = prefs[Keys.YT_AUTO_OPEN] ?: false
        )
    }

    suspend fun getTvConfig(): TvConfig = tvConfigFlow.first()

    suspend fun saveTvEndpoint(ip: String, mac: String) {
        context.dataStore.edit {
            it[Keys.TV_IP] = ip.trim()
            it[Keys.TV_MAC] = mac.trim()
        }
    }

    suspend fun saveYouTubeLists(poolCsv: String, usedCsv: String) {
        context.dataStore.edit {
            it[Keys.YT_POOL] = poolCsv
            it[Keys.YT_USED] = usedCsv
        }
    }

    suspend fun setYouTubeAutoOpen(autoOpen: Boolean) {
        context.dataStore.edit { it[Keys.YT_AUTO_OPEN] = autoOpen }
    }

    suspend fun loadGacha(): GachaSaveData {
        val prefs = context.dataStore.data.first()
        return GachaSaveData(
            tokens = prefs[Keys.GACHA_TOKENS] ?: 20000,
            dayClaimed = prefs[Keys.GACHA_DAY_CLAIMED] ?: 0L,
            moodScalePct = prefs[Keys.GACHA_MOOD_SCALE] ?: 100,
            moodDailyCap = prefs[Keys.GACHA_MOOD_CAP] ?: 1000,
            moodDay = prefs[Keys.GACHA_MOOD_DAY] ?: 0L,
            moodGain = prefs[Keys.GACHA_MOOD_GAIN] ?: 0,
            ownedJson = prefs[Keys.GACHA_OWNED_JSON] ?: "{}",
            poolJson = prefs[Keys.GACHA_POOL_JSON] ?: "{}"
        )
    }

    suspend fun saveGacha(data: GachaSaveData) {
        context.dataStore.edit {
            it[Keys.GACHA_TOKENS] = data.tokens
            it[Keys.GACHA_DAY_CLAIMED] = data.dayClaimed
            it[Keys.GACHA_MOOD_SCALE] = data.moodScalePct
            it[Keys.GACHA_MOOD_CAP] = data.moodDailyCap
            it[Keys.GACHA_MOOD_DAY] = data.moodDay
            it[Keys.GACHA_MOOD_GAIN] = data.moodGain
            it[Keys.GACHA_OWNED_JSON] = data.ownedJson
            it[Keys.GACHA_POOL_JSON] = data.poolJson
        }
    }
}
