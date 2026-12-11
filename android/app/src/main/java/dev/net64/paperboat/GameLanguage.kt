package dev.net64.paperboat

import android.util.Log
import org.json.JSONException
import org.json.JSONObject
import java.io.File
import java.io.IOException
import java.util.zip.ZipException
import java.util.zip.ZipFile

/**
 * A language the ROM itself has: the values of the engine's Language setting
 * (src/port/lang/Language.h), named as the in-game menu names them. The PAL
 * ROM has all four; the US ROM has English only.
 */
// The values are the engine's constants (kEnglish..kSpanish), not magic numbers.
@Suppress("MagicNumber")
enum class RomLanguage(val settingValue: Int, val code: String, val displayName: String) {
    ENGLISH(0, "en", "English"),
    GERMAN(1, "de", "Deutsch"),
    FRENCH(2, "fr", "Français"),
    SPANISH(3, "es", "Español"),
    ;

    companion object {
        /** The languages [region]'s ROM has, in menu order. */
        fun available(region: RomRegion): List<RomLanguage> = when (region) {
            RomRegion.PAL -> entries
            RomRegion.US -> listOf(ENGLISH)
        }

        fun fromSettingValue(value: Int): RomLanguage? = entries.firstOrNull { it.settingValue == value }

        fun fromCode(code: String): RomLanguage? = entries.firstOrNull { it.code == code }
    }
}

/**
 * A custom language pack's manifest (src/port/lang/LanguagePack.h has the
 * format and the same rules): the name shown, the ROM it is for, and the ROM
 * language whose fonts and graphics the game uses with it.
 */
data class PackManifest(val name: String, val rom: RomRegion, val base: RomLanguage)

/** A pack found in languages/, or why a file there is not one. */
sealed interface PackFile {
    val file: File

    data class Valid(override val file: File, val manifest: PackManifest) : PackFile

    data class Invalid(override val file: File, val reason: String) : PackFile
}

object LanguagePacks {

    private const val TAG = "LanguagePacks"
    private const val FORMAT_VERSION = 1
    private const val MAX_NAME_LENGTH = 64
    private const val MANIFEST_ENTRY = "manifest.json"
    private const val MESSAGES_ENTRY = "messages.bin"

    /** The manifest in [json], or why it is refused. Mirrors LanguagePack::ParseManifest. */
    fun parseManifest(json: String): Result<PackManifest> = runCatching {
        val root = try {
            JSONObject(json)
        } catch (e: JSONException) {
            throw IllegalArgumentException("manifest.json is not a JSON object", e)
        }
        require(root.opt("format") == FORMAT_VERSION) {
            "unknown \"format\" (this version reads format $FORMAT_VERSION)"
        }
        val name = requireNotNull((root.opt("name") as? String)?.takeIf(::isValidName)) {
            "\"name\" is missing, blank, over $MAX_NAME_LENGTH bytes or has a line break"
        }
        val rom = requireNotNull(romOf(root.opt("rom"))) { "\"rom\" must be \"us\" or \"pal\"" }
        val base = requireNotNull(
            (root.opt("base") as? String)?.let(RomLanguage::fromCode)?.takeIf { it in RomLanguage.available(rom) },
        ) { "\"base\" must be a language of that ROM (\"en\"; with \"pal\" also \"de\", \"fr\", \"es\")" }
        PackManifest(name, rom, base)
    }

    /** Reads [file] as a pack: a .zip with a valid manifest.json and a messages.bin. */
    fun read(file: File): PackFile = runCatching { manifestText(file) }
        .mapCatching { parseManifest(it).getOrThrow() }
        .fold(
            onSuccess = { PackFile.Valid(file, it) },
            onFailure = { PackFile.Invalid(file, it.message ?: "cannot be read") },
        )

    /** A file name for a pack named [name]: its letters, digits and ". _ -", others as "_". */
    fun fileNameFor(name: String): String =
        name.replace(Regex("[^A-Za-z0-9._ -]"), "_").trim().ifEmpty { "pack" } + ".zip"

    private fun isValidName(name: String): Boolean =
        name.isNotBlank() && name.toByteArray().size <= MAX_NAME_LENGTH && name.none { it == '\n' || it == '\r' }

    private fun romOf(value: Any?): RomRegion? = when (value) {
        "us" -> RomRegion.US
        "pal" -> RomRegion.PAL
        else -> null
    }

    private fun manifestText(file: File): String = try {
        ZipFile(file).use { zip ->
            require(zip.getEntry(MESSAGES_ENTRY) != null) { "the .zip has no $MESSAGES_ENTRY" }
            val entry = requireNotNull(zip.getEntry(MANIFEST_ENTRY)) { "the .zip has no $MANIFEST_ENTRY" }
            zip.getInputStream(entry).use { it.readBytes().decodeToString() }
        }
    } catch (e: ZipException) {
        throw IllegalArgumentException("not a .zip file", e)
    }

    /** The valid packs in [folder] made for [region], by name, first file winning a duplicate name. */
    fun installed(folder: File, region: RomRegion): List<PackFile.Valid> {
        val files = folder.listFiles { f -> f.isFile && f.name.endsWith(".zip", ignoreCase = true) }.orEmpty()
        val packs = mutableListOf<PackFile.Valid>()
        for (file in files.sortedBy { it.name }) {
            when (val pack = read(file)) {
                is PackFile.Invalid -> Log.w(TAG, "${file.name}: ignored, ${pack.reason}")
                is PackFile.Valid -> if (packs.none { it.manifest.name == pack.manifest.name }) packs += pack
            }
        }
        return packs.filter { it.manifest.rom == region }.sortedBy { it.manifest.name }
    }
}

/** What the player picked: a ROM language, or a custom pack (by name) on top of its base language. */
data class LanguageChoice(val language: RomLanguage, val pack: String? = null)

/**
 * Reads and writes the language settings in the engine's config file
 * (`paperboat.cfg.json`: `CVars.gSettings.Language` and
 * `CVars.gSettings.LanguagePack`), the same ones the in-game menu uses.
 * libultraship reads the file at startup and keeps every other key.
 */
object LanguageSetting {

    private const val TAG = "LanguageSetting"
    private const val CVARS = "CVars"
    private const val SETTINGS = "gSettings"
    private const val LANGUAGE = "Language"
    private const val PACK = "LanguagePack"
    private const val JSON_INDENT = 4

    /** The stored choice, or null without a config file or a known language. */
    fun read(config: File): LanguageChoice? {
        val settings = parse(config)?.optJSONObject(CVARS)?.optJSONObject(SETTINGS) ?: return null
        val language = RomLanguage.fromSettingValue(settings.optInt(LANGUAGE, -1)) ?: return null
        val pack = settings.optString(PACK, "").takeIf { it.isNotEmpty() }
        return LanguageChoice(language, pack)
    }

    /**
     * Stores [choice], keeping the rest of the file. An unreadable file is
     * replaced: the engine would ignore it anyway. Writes a temporary file and
     * renames it, so a failed write never leaves half a config behind.
     */
    fun write(config: File, choice: LanguageChoice) {
        val root = parse(config) ?: JSONObject()
        val cvars = root.optJSONObject(CVARS) ?: JSONObject().also { root.put(CVARS, it) }
        val settings = cvars.optJSONObject(SETTINGS) ?: JSONObject().also { cvars.put(SETTINGS, it) }
        settings.put(LANGUAGE, choice.language.settingValue)
        settings.put(PACK, choice.pack.orEmpty())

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
