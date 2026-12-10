package dev.net64.paperboat

import android.util.Log
import org.json.JSONException
import org.json.JSONObject
import java.io.File
import java.io.IOException

/**
 * The game text's language: the values of the engine's Language setting
 * (src/port/lang/Language.h), named as the in-game menu names them. The PAL
 * ROM has English, German, French and Spanish, plus neutral Spanish, which
 * the game runs as Spanish with its own text; the US ROM is English only.
 */
// The values are the engine's constants (kEnglish..kNeutralSpanish), not magic numbers.
@Suppress("MagicNumber")
enum class GameLanguage(val settingValue: Int, val displayName: String) {
    ENGLISH(0, "English"),
    GERMAN(1, "Deutsch"),
    FRENCH(2, "Français"),
    SPANISH(3, "Español"),
    NEUTRAL_SPANISH(4, "Español (neutro)"),
    ;

    companion object {
        /** The languages [region]'s ROM offers, in menu order. */
        fun available(region: RomRegion): List<GameLanguage> = when (region) {
            RomRegion.PAL -> entries
            RomRegion.US -> listOf(ENGLISH)
        }

        /** The language stored as [value], or null for an unknown one. */
        fun fromSettingValue(value: Int): GameLanguage? = entries.firstOrNull { it.settingValue == value }
    }
}

/**
 * Reads and writes the Language setting in the engine's config file
 * (`paperboat.cfg.json`, key `CVars.gSettings.Language`), so the launcher and
 * the in-game menu share one setting. The launcher writes it before the game
 * first runs; libultraship reads the file at startup and keeps every other key.
 */
object LanguageSetting {

    private const val TAG = "LanguageSetting"
    private const val CVARS = "CVars"
    private const val SETTINGS = "gSettings"
    private const val LANGUAGE = "Language"
    private const val JSON_INDENT = 4

    /** The stored language, or null without a config file, a setting or a known value. */
    fun read(config: File): GameLanguage? {
        val root = parse(config) ?: return null
        val settings = root.optJSONObject(CVARS)?.optJSONObject(SETTINGS) ?: return null
        if (!settings.has(LANGUAGE)) return null
        return GameLanguage.fromSettingValue(settings.optInt(LANGUAGE, -1))
    }

    /**
     * Stores [language], keeping the rest of the file. An unreadable file is
     * replaced: the engine would ignore it anyway. Writes a temporary file and
     * renames it, so a failed write never leaves half a config behind.
     */
    fun write(config: File, language: GameLanguage) {
        val root = parse(config) ?: JSONObject()
        val cvars = root.optJSONObject(CVARS) ?: JSONObject().also { root.put(CVARS, it) }
        val settings = cvars.optJSONObject(SETTINGS) ?: JSONObject().also { cvars.put(SETTINGS, it) }
        settings.put(LANGUAGE, language.settingValue)

        val partial = File(config.parentFile, "${config.name}.part")
        partial.writeText(root.toString(JSON_INDENT))
        if (!partial.renameTo(config)) {
            partial.delete()
            throw IOException("Could not write ${config.name}.")
        }
    }

    private fun parse(config: File): JSONObject? {
        if (!config.isFile) return null
        return try {
            JSONObject(config.readText())
        } catch (e: JSONException) {
            Log.w(TAG, "Ignoring unreadable ${config.name}", e)
            null
        }
    }
}
