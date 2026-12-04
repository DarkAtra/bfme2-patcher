allprojects {
    group = "de.darkatra.bfme2"
    version = "0.46.0"

    repositories {
        mavenCentral()
        google()
    }
}

plugins {
    alias(libs.plugins.kotlin.jvm) apply false
    alias(libs.plugins.kotlin.serialization) apply false
    alias(libs.plugins.compose) apply false
    alias(libs.plugins.compose.compiler) apply false
    alias(libs.plugins.launch4j) apply false
}
