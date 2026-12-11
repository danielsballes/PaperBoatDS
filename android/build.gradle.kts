plugins {
    id("com.android.application") version "9.5.3" apply false
    id("org.jetbrains.kotlin.android") version "2.5.0" apply false
    // Code quality: ktlint for style, detekt for static analysis.
    id("org.jlleitschuh.gradle.ktlint") version "15.0.0" apply false
    id("io.gitlab.arturbosch.detekt") version "1.23.8" apply false
}
