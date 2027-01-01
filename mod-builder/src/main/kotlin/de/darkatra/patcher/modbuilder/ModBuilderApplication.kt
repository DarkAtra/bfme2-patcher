package de.darkatra.patcher.modbuilder

import de.darkatra.bfme2.big.BigArchive
import de.darkatra.bfme2.big.BigArchiveVersion
import java.nio.file.Files
import java.nio.file.Path
import java.util.stream.Collectors
import kotlin.io.path.copyTo
import kotlin.io.path.pathString

private const val OUTPUT_FILE_NAME = "update-builder/rotwk/!mod.big"
private const val OUTPUT_FILE_RANDOM_POOL_NAME = "update-builder/rotwk/!randompool.big"
private const val OUTPUT_FILE_LANG_EN_NAME = "update-builder/rotwk/lang/englishstringsmod.big"
private const val OUTPUT_FILE_LANG_DE_NAME = "update-builder/rotwk/lang/germanstringsmod.big"
private const val MOD_DIR = "bfme2-ep1-mod"
private const val ENGLISH_TRANSLATION_FILE = "data/english-lotr.str"
private const val GERMAN_TRANSLATION_FILE = "data/german-lotr.str"
private const val LOTR_STR_NAME = "data/lotr.str"
private const val ASSET_BUILDER_NAME = "bfme2-ep1-mod-assets/asset-builder.bat"
private const val ASSET_FILE_NAME = "update-builder/bfme2/asset.dat"

// the Random faction pool's lobby movies (game-patcher/tools/apt/random_pool_panel.py): they only work with game-patcher.dll, so
// they ship in their own archive the updater leaves out while the hook is off
private val RANDOM_POOL_FILES = listOf(
    "MpGameSetup.apt",
    "MpGameSetup.const",
    "MpGameSetup_geometry/363.ru",
    "MpGameSetup_geometry/286.ru",
    "SkirmishOpenPlay.apt",
    "SkirmishOpenPlay.const",
    "LanOpenPlay.apt",
    "LanOpenPlay.const",
    "OnlineOpenPlay.apt",
    "OnlineOpenPlay.const",
    "OnlineStrategic.apt",
    "OnlineStrategic.const",
    "SkirmishStrategic.apt",
    "SkirmishStrategic.const",
    "LanStrategic.apt",
    "LanStrategic.const",
)

fun main(args: Array<String>) {
    ModBuilderApplication.build("debug" in args, "withAssets" in args)
}

object ModBuilderApplication {

    private val bfmeLocationService = BfmeLocationService
    private val excludedDirs = listOf(".git", ".gitignore", ".idea", "docs", ENGLISH_TRANSLATION_FILE, GERMAN_TRANSLATION_FILE)

    fun build(debug: Boolean, withAssets: Boolean) {

        println("Building mod archives...")

        val inputDir = Path.of(MOD_DIR)
        println("Reading files from: ${inputDir.pathString}")
        val randomPoolFiles = RANDOM_POOL_FILES.map { name -> inputDir.resolve(name).normalize() }.toSet()

        val outFile = Path.of(OUTPUT_FILE_NAME)
        outFile.toFile().also {
            it.mkdirs()
            it.delete()
        }

        println("* Main archive: ${outFile.pathString}")
        val bigArchive = BigArchive(BigArchiveVersion.BIG_F, outFile)
        readFilesInDirectory(inputDir)
            .filter { file -> excludedDirs.none { prefix -> file.startsWith("$MOD_DIR/$prefix") } }
            .filter { file -> file.normalize() !in randomPoolFiles }
            .forEach { file ->
                println("** Adding file to archive: ${inputDir.relativize(file).pathString}")
                bigArchive.createEntry(inputDir.relativize(file).toString()).outputStream().use {
                    it.write(Files.readAllBytes(file))
                }
            }
        bigArchive.writeToDisk()

        println("** Completed Main archive!")

        buildRandomPool(inputDir, randomPoolFiles)
        buildTranslation(inputDir, ENGLISH_TRANSLATION_FILE, OUTPUT_FILE_LANG_EN_NAME)
        buildTranslation(inputDir, GERMAN_TRANSLATION_FILE, OUTPUT_FILE_LANG_DE_NAME)

        println("Success! Output: ${outFile.pathString}")

        val assetBuilder = Path.of(ASSET_BUILDER_NAME)
        val assetBuilderWorkingDirectory = assetBuilder.parent

        if (withAssets) {
            println("Building asset.dat...")

            val assetBuilderProcess = ProcessUtils.runBatchFile(assetBuilder, assetBuilderWorkingDirectory, debug)
            println("* AssetBuilderProcess started: ${assetBuilderProcess.pid()}")
            val assetBuilderExitCode = assetBuilderProcess.waitFor()
            if (assetBuilderExitCode != 0) {
                throw IllegalStateException("Could not build asset.dat. asset-builder returned with exit code: $assetBuilderExitCode")
            }

            println("Successfully built asset.dat.")
        }

        println("Installing mod...")
        val bfme2HomeDir = bfmeLocationService.findBfME2HomeDirectory().orElseThrow()
        val rotwkHomeDir = bfmeLocationService.findBfME2RotWKHomeDirectory().orElseThrow()

        if (withAssets) {
            // copy asset.dat from asset-builder to update-builder and local game directory
            val assetBuilderOutput = assetBuilderWorkingDirectory.resolve("asset.dat")
            val assetOutputLocation = Path.of(ASSET_FILE_NAME)
            assetBuilderOutput.copyTo(assetOutputLocation, true)
            val assetLocalLocation = bfme2HomeDir.resolve("asset.dat")
            assetBuilderOutput.copyTo(assetLocalLocation, true)
            println("* Moved asset.dat to ${assetOutputLocation.pathString} and ${assetLocalLocation.pathString}")
        }

        // copy mod.big
        val modFinalLocation = rotwkHomeDir.resolve("!mod.big")
        Path.of(OUTPUT_FILE_NAME).copyTo(modFinalLocation, true)
        println("* Moved !mod.big to ${modFinalLocation.pathString}")

        // copy randompool.big
        val randomPoolFinalLocation = rotwkHomeDir.resolve("!randompool.big")
        Path.of(OUTPUT_FILE_RANDOM_POOL_NAME).copyTo(randomPoolFinalLocation, true)
        println("* Moved !randompool.big to ${randomPoolFinalLocation.pathString}")

        // copy englishstringsmod.big
        val enStringsLocation = rotwkHomeDir.resolve("lang/englishstringsmod.big")
        Path.of(OUTPUT_FILE_LANG_EN_NAME).copyTo(enStringsLocation, true)
        println("* Moved englishstringsmod.big to ${enStringsLocation.pathString}")

        // copy germanstringsmod.big
        val deStringsLocation = rotwkHomeDir.resolve("lang/germanstringsmod.big")
        Path.of(OUTPUT_FILE_LANG_DE_NAME).copyTo(deStringsLocation, true)
        println("* Moved germanstringsmod.big to ${deStringsLocation.pathString}")

        println("Installed mod.")
    }

    private fun buildRandomPool(inputDir: Path, randomPoolFiles: Set<Path>) {

        val outFile = Path.of(OUTPUT_FILE_RANDOM_POOL_NAME)
        println("* Random pool archive: ${outFile.pathString}")
        outFile.toFile().also {
            it.mkdirs()
            it.delete()
        }

        val bigArchive = BigArchive(BigArchiveVersion.BIG_F, outFile)
        randomPoolFiles.sorted().forEach { file ->
            if (!Files.isRegularFile(file)) {
                throw IllegalStateException("Random pool file is missing: ${file.pathString}")
            }
            println("** Adding file to archive: ${inputDir.relativize(file).pathString}")
            bigArchive.createEntry(inputDir.relativize(file).toString()).outputStream().use {
                it.write(Files.readAllBytes(file))
            }
        }
        bigArchive.writeToDisk()

        println("** Completed Random pool archive!")
    }

    private fun buildTranslation(inputDir: Path, translationFile: String, outputFile: String) {

        val resolvedTranslationFile = inputDir.resolve(translationFile)
        println("* Translation archive: ${resolvedTranslationFile.pathString}")
        val outFile = Path.of(outputFile)
        outFile.toFile().also {
            it.mkdirs()
            it.delete()
        }

        BigArchive(BigArchiveVersion.BIG_F, outFile).also { bigArchive ->
            println("** Adding file to archive: ${resolvedTranslationFile.pathString}")
            bigArchive.createEntry(LOTR_STR_NAME).outputStream().use {
                it.write(Files.readAllBytes(resolvedTranslationFile))
            }
        }.also {
            it.writeToDisk()
        }
        println("** Completed Translation archive!")
    }

    private fun readFilesInDirectory(directory: Path): Set<Path> {
        return Files.walk(directory).use { stream ->
            stream
                .filter { path: Path -> Files.isRegularFile(path) }
                .collect(Collectors.toSet())
        }
    }
}
