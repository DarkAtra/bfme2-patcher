pluginManagement {
    repositories {
        mavenCentral()
        gradlePluginPortal()
        google()
    }
}

rootProject.name = "bfme2-patcher"
include("asset-builder")
include("game-patcher")
include("map-builder")
include("mod-builder")
include("update-builder")
include("updater")
