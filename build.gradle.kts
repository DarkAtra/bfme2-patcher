import org.jetbrains.kotlin.gradle.tasks.KotlinCompilationTask

allprojects {
    group = "de.darkatra.bfme2"
    version = "0.47.0"

    repositories {
        mavenCentral()
        google()
    }
}

subprojects {
    tasks.withType<KotlinCompilationTask<*>>().configureEach {
        compilerOptions {
            // parenthesized destructuring matches property names, square brackets keep the position-based form
            freeCompilerArgs.add("-Xname-based-destructuring=complete")
        }
    }
}

plugins {
    alias(libs.plugins.kotlin.jvm) apply false
    alias(libs.plugins.kotlin.serialization) apply false
    alias(libs.plugins.compose) apply false
    alias(libs.plugins.compose.compiler) apply false
    alias(libs.plugins.launch4j) apply false
}
