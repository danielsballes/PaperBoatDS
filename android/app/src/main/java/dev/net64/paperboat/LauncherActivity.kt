package dev.net64.paperboat

import android.content.Intent
import android.graphics.Color
import android.net.Uri
import android.os.Bundle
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
 * First-run flow: unpack the bundled files, take a ROM from the user, let them
 * pick the text language if the ROM has more than one, and turn it into
 * pm64.o2r before handing off to the game. Nothing about the game ships
 * in the APK; the ROM stays on the device and the extraction runs here.
 */
class LauncherActivity : ComponentActivity() {

    private lateinit var status: TextView
    private lateinit var chooseButton: Button
    private lateinit var progress: ProgressBar
    private lateinit var languages: RadioGroup
    private lateinit var playButton: Button

    private val pickRom =
        registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->
            if (uri != null) importRom(uri)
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

                    GameAssets.isExtracted(this) -> startGame()

                    GameAssets.romFile(this).isFile -> chooseLanguageOrExtract()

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
        progress = ProgressBar(this).apply { visibility = View.GONE }
        languages = RadioGroup(this).apply {
            orientation = RadioGroup.VERTICAL
            visibility = View.GONE
        }
        playButton = Button(this).apply {
            text = getString(R.string.launcher_play)
            visibility = View.GONE
            setOnClickListener { playInChosenLanguage() }
        }

        // Failure messages run long and the launcher is landscape-only, so let
        // the text scroll rather than push the button off-screen.
        val scroller = ScrollView(this).apply {
            addView(
                status,
                ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT),
            )
        }

        root.addView(scroller, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        root.addView(languages)
        root.addView(playButton)
        root.addView(chooseButton)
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
        hideLanguagePicker()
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
                version
            }

            runOnUiThread {
                result.fold(
                    onSuccess = { chooseLanguageOrExtract() },
                    onFailure = {
                        setBusy(false, "${it.message ?: it}\n\n$romInstructions")
                    },
                )
            }
        }
    }

    /**
     * Before the first extraction, a ROM with several languages shows them
     * with a Play button; the choice goes to the engine's config file. A ROM
     * with English only extracts straight away.
     */
    private fun chooseLanguageOrExtract() {
        val region = RomRegion.of(GameAssets.romFile(this))
        val options = region?.let { GameLanguage.available(it) }.orEmpty()
        if (options.size < 2) {
            extractRom()
            return
        }

        val current = LanguageSetting.read(GameAssets.configFile(this))
        languages.removeAllViews()
        options.forEach { language ->
            val button = RadioButton(this).apply {
                id = View.generateViewId()
                tag = language
                text = language.displayName
                setTextColor(Color.WHITE)
                textSize = 18f
            }
            languages.addView(button)
            if (language == (current ?: GameLanguage.ENGLISH)) languages.check(button.id)
        }

        setBusy(false, getString(R.string.launcher_choose_language))
        languages.visibility = View.VISIBLE
        playButton.visibility = View.VISIBLE
        languages.findViewById<View>(languages.checkedRadioButtonId)?.requestFocus()
    }

    private fun playInChosenLanguage() {
        val language = languages.findViewById<View>(languages.checkedRadioButtonId)?.tag as? GameLanguage
            ?: return
        val stored = runCatching { LanguageSetting.write(GameAssets.configFile(this), language) }
        stored.exceptionOrNull()?.let {
            setBusy(false, "${it.message ?: it}\n\n$romInstructions")
            return
        }
        hideLanguagePicker()
        extractRom()
    }

    private fun hideLanguagePicker() {
        languages.visibility = View.GONE
        playButton.visibility = View.GONE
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
