package dev.net64.paperboat

import android.content.Intent
import android.graphics.Color
import android.net.Uri
import android.os.Bundle
import android.provider.OpenableColumns
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.RadioButton
import android.widget.RadioGroup
import android.widget.ScrollView
import android.widget.TextView
import androidx.activity.ComponentActivity
import androidx.activity.result.contract.ActivityResultContracts
import java.io.File
import java.io.FileOutputStream
import kotlin.concurrent.thread

/**
 * Home screen: unpack the bundled files, take a ROM from the user, pick the
 * text language (the ROM's own, or an imported custom language pack), and on
 * Play turn the ROM into pm64.o2r if needed before handing off to the game. Nothing about the game ships
 * in the APK; the ROM stays on the device and the extraction runs here.
 */
class LauncherActivity : ComponentActivity() {

    private lateinit var status: TextView
    private lateinit var chooseButton: Button
    private lateinit var progress: ProgressBar
    private lateinit var languages: RadioGroup
    private lateinit var playButton: Button
    private lateinit var importPackButton: Button

    private val pickRom =
        registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->
            if (uri != null) importRom(uri)
        }

    private val pickPack =
        registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->
            if (uri != null) importPack(uri)
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        buildUi()
        prepare()
    }

    /**
     * Unpacks the bundled files, then decides what is left to do: start the
     * game, extract an already-imported ROM, or ask for one. Off the main
     * thread — this moves tens of megabytes out of the APK.
     */
    private fun prepare() {
        setBusy(true, getString(R.string.launcher_preparing))

        thread(name = "pm64-prepare") {
            val stagingError = GameAssets.stageBundledAssets(this)

            runOnUiThread {
                when {
                    // Nothing works without the bundled files; don't invite a retry.
                    stagingError != null -> {
                        setBusy(false, stagingError)
                        chooseButton.isEnabled = false
                    }

                    GameAssets.romFile(this).isFile -> showHome()

                    else -> setBusy(false, romInstructions)
                }
            }
        }
    }

    private fun buildUi() {
        val padding = (24 * resources.displayMetrics.density).toInt()
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setPadding(padding, padding, padding, padding)
            setBackgroundColor(Color.rgb(16, 24, 32))
        }

        status = TextView(this).apply {
            setTextColor(Color.WHITE)
            textSize = 16f
            gravity = Gravity.CENTER
        }
        chooseButton = Button(this).apply {
            text = getString(R.string.launcher_choose_rom)
            setOnClickListener { pickRom.launch(arrayOf("*/*")) }
        }
        playButton = Button(this).apply {
            text = getString(R.string.launcher_play)
            visibility = View.GONE
            setOnClickListener { play() }
        }
        importPackButton = Button(this).apply {
            text = getString(R.string.launcher_import_pack)
            visibility = View.GONE
            setOnClickListener { pickPack.launch(arrayOf("application/zip", "application/octet-stream", "*/*")) }
        }
        languages = RadioGroup(this).apply {
            orientation = RadioGroup.VERTICAL
            visibility = View.GONE
        }
        progress = ProgressBar(this).apply { visibility = View.GONE }

        // Failure messages run long and the launcher is landscape-only, so let
        // the text scroll rather than push the button off-screen.
        val content = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            addView(status)
            addView(languages)
        }
        val scroller = ScrollView(this).apply {
            addView(
                content,
                ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT),
            )
        }
        val buttons = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER
            addView(playButton)
            addView(importPackButton)
            addView(chooseButton)
        }

        root.addView(scroller, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        root.addView(buttons)
        root.addView(progress)
        setContentView(root)
        root.padForSystemBars()
    }

    /**
     * Copies the picked document in under a temporary name, asks the engine
     * whether it recognises it, and only then makes it the ROM. Verifying the
     * landed copy is what makes a truncated read fail here, not mid-extraction.
     */
    private fun importRom(uri: Uri) {
        hideHome()
        setBusy(true, getString(R.string.launcher_verifying))

        thread(name = "pm64-rom-import") {
            val result = runCatching {
                val target = GameAssets.romFile(this)
                val partial = File(target.parentFile, "${RomFile.NAME}.part")
                partial.delete()

                contentResolver.openInputStream(uri).use { input ->
                    requireNotNull(input) { "The document provider did not open the file." }
                    FileOutputStream(partial).use { output ->
                        input.copyTo(output, COPY_BUFFER_BYTES)
                        output.fd.sync()
                    }
                }

                val version = GameAssets.identifyRom(this, partial)
                if (version == null) {
                    partial.delete()
                    error("That is not a Paper Mario ROM the bundled recipes know how to extract.")
                }

                if (target.exists() && !target.delete()) {
                    error("Could not replace the previous ROM.")
                }
                check(partial.renameTo(target)) { "Could not store the ROM in the app's files directory." }
                // The game archive came from the previous ROM: build it again on Play.
                GameAssets.gameArchive(this).delete()
                version
            }

            runOnUiThread {
                result.fold(
                    onSuccess = { showHome() },
                    onFailure = {
                        setBusy(false, "${it.message ?: it}\n\n$romInstructions")
                    },
                )
            }
        }
    }

    /**
     * The home screen: the installed ROM, the text languages it can use (its
     * own and the custom packs in languages/ made for it), and Play. The
     * choice goes to the engine's config file, which the in-game menu shares.
     */
    private fun showHome(select: LanguageChoice? = null) {
        val region = RomRegion.of(GameAssets.romFile(this))
        val choices = choicesFor(region)
        val stored = select ?: LanguageSetting.read(GameAssets.configFile(this))
        val selected = choices.firstOrNull { it == stored }
            ?: choices.firstOrNull { it.pack == null && it.language == stored?.language }
            ?: choices.first()

        languages.removeAllViews()
        choices.forEach { choice ->
            val button = RadioButton(this).apply {
                id = View.generateViewId()
                tag = choice
                text = labelFor(choice)
                setTextColor(Color.WHITE)
                textSize = 18f
            }
            languages.addView(button)
            if (choice == selected) languages.check(button.id)
        }

        setBusy(false, getString(R.string.launcher_home, romName(region)))
        chooseButton.text = getString(R.string.launcher_change_rom)
        languages.visibility = View.VISIBLE
        playButton.visibility = View.VISIBLE
        importPackButton.visibility = if (region != null) View.VISIBLE else View.GONE
        playButton.requestFocus()
    }

    /** The ROM's own languages, then the custom packs in languages/ made for it. */
    private fun choicesFor(region: RomRegion?): List<LanguageChoice> {
        if (region == null) return listOf(LanguageChoice(RomLanguage.ENGLISH))
        val packs = LanguagePacks.installed(GameAssets.languagesDir(this), region)
        return RomLanguage.available(region).map { LanguageChoice(it) } +
            packs.map { LanguageChoice(it.manifest.base, it.manifest.name) }
    }

    private fun labelFor(choice: LanguageChoice): String =
        choice.pack?.let { getString(R.string.launcher_pack_label, it, choice.language.displayName) }
            ?: choice.language.displayName

    private fun romName(region: RomRegion?): String = getString(
        when (region) {
            RomRegion.PAL -> R.string.launcher_rom_pal
            RomRegion.US -> R.string.launcher_rom_us
            null -> R.string.launcher_rom_unknown
        },
    )

    private fun hideHome() {
        languages.visibility = View.GONE
        playButton.visibility = View.GONE
        importPackButton.visibility = View.GONE
    }

    private fun play() {
        val choice = languages.findViewById<View>(languages.checkedRadioButtonId)?.tag as? LanguageChoice ?: return
        val stored = runCatching { LanguageSetting.write(GameAssets.configFile(this), choice) }
        stored.exceptionOrNull()?.let {
            setBusy(false, getString(R.string.launcher_settings_failed, it.message ?: it.toString()))
            return
        }
        if (GameAssets.isExtracted(this)) {
            startGame()
        } else {
            hideHome()
            extractRom()
        }
    }

    /**
     * Copies a picked .zip into languages/ under a temporary name, checks it is
     * a pack, and keeps it as `<pack name>.zip` (replacing an older copy of the
     * same pack). A file that is not a pack is deleted and the reason shown.
     */
    private fun importPack(uri: Uri) {
        setBusy(true, getString(R.string.launcher_importing_pack))
        thread(name = "pm64-pack-import") {
            val result = runCatching {
                val folder = GameAssets.languagesDir(this)
                val partial = File(folder, ".import.part")
                partial.delete()
                contentResolver.openInputStream(uri).use { input ->
                    requireNotNull(input) { "The document provider did not open the file." }
                    FileOutputStream(partial).use { input.copyTo(it, COPY_BUFFER_BYTES) }
                }
                when (val pack = LanguagePacks.read(partial)) {
                    is PackFile.Invalid -> {
                        partial.delete()
                        error("${displayNameOf(uri)} is not a language pack: ${pack.reason}.")
                    }

                    is PackFile.Valid -> {
                        val target = File(folder, LanguagePacks.fileNameFor(pack.manifest.name))
                        if (target.exists() && !target.delete()) error("Could not replace ${target.name}.")
                        check(partial.renameTo(target)) { "Could not store the pack." }
                        pack.manifest
                    }
                }
            }

            runOnUiThread {
                result.fold(
                    onSuccess = { manifest ->
                        val region = RomRegion.of(GameAssets.romFile(this))
                        if (manifest.rom == region) {
                            showHome(LanguageChoice(manifest.base, manifest.name))
                        } else {
                            showHome()
                            status.append("\n\n" + getString(R.string.launcher_pack_other_rom, manifest.name))
                        }
                    },
                    onFailure = {
                        showHome()
                        status.append("\n\n${it.message ?: it}")
                    },
                )
            }
        }
    }

    private fun extractRom() {
        setBusy(true, getString(R.string.launcher_extracting))

        thread(name = "pm64-extract") {
            val error = GameAssets.generateGameArchive(this)

            runOnUiThread {
                if (error == null) {
                    startGame()
                } else {
                    setBusy(false, "$error\n\n$romInstructions")
                }
            }
        }
    }

    /**
     * Keeps the screen awake while busy: the extraction reports no progress, can
     * outlast the display timeout, and leaves a truncated archive if killed.
     */
    private fun setBusy(busy: Boolean, message: String) {
        status.text = message
        chooseButton.isEnabled = !busy
        playButton.isEnabled = !busy
        importPackButton.isEnabled = !busy
        progress.visibility = if (busy) View.VISIBLE else View.GONE
        if (busy) {
            window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        } else {
            window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        }
    }

    private fun startGame() {
        startActivity(Intent(this, MainActivity::class.java))
        finish()

        // This activity has its own process and the game runs in the main one,
        // so ending it costs the game nothing and hands back everything the
        // launcher touched — after an extraction, Torch still holding the ROM
        // and every decoded asset. startActivity() has already reached the
        // activity manager, so the game starts either way.
        Runtime.getRuntime().exit(0)
    }

    /** Spelled out from the real path so debug builds don't point at the release one. */
    private val romInstructions: String
        get() = "Select your own Paper Mario (N64) ROM (.z64, .v64 or .n64). It is verified, kept in this app's " +
            "private storage and converted into the game's asset archive on this device — no " +
            "game data ships with the app.\n\n" +
            "Mods go in ${GameAssets.modsDir(this)}."

    private companion object {
        const val COPY_BUFFER_BYTES = 1 shl 17
    }
}

/** The picked document's file name, for messages. */
private fun ComponentActivity.displayNameOf(uri: Uri): String =
    contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { cursor ->
        if (cursor.moveToFirst()) cursor.getString(0) else null
    } ?: "The file"
