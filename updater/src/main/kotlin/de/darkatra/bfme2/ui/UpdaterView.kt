package de.darkatra.bfme2.ui

import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.window.WindowDraggableArea
import androidx.compose.material.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.window.ApplicationScope
import androidx.compose.ui.window.WindowScope
import de.darkatra.bfme2.UpdaterContext
import de.darkatra.bfme2.game.Game
import de.darkatra.bfme2.game.OptionFileService
import de.darkatra.bfme2.patch.Feature
import de.darkatra.bfme2.patch.PatchService
import de.darkatra.bfme2.selfupdate.SelfUpdateService
import de.darkatra.bfme2.ui.UpdaterModel.State.ErrorDetails
import de.darkatra.bfme2.ui.UpdaterModel.State.SelfUpdateState
import de.darkatra.bfme2.updater.generated.resources.Res
import de.darkatra.bfme2.updater.generated.resources.splash14_1920x1080
import de.darkatra.bfme2.updater.generated.resources.splash15_1920x1080
import de.darkatra.bfme2.updater.generated.resources.splash19_1500x1200
import de.darkatra.bfme2.updater.generated.resources.splash24_1536x1024
import de.darkatra.bfme2.updater.generated.resources.splash25_1536x1024
import de.darkatra.bfme2.updater.generated.resources.splash27_1536x1024
import de.darkatra.bfme2.updater.generated.resources.splash2_1920x1080
import de.darkatra.bfme2.updater.generated.resources.splash8_2560x1600
import de.darkatra.bfme2.util.GameUtils
import kotlinx.coroutines.launch
import kotlin.io.path.notExists
import kotlin.time.Duration.Companion.seconds

private val imagePaths = arrayOf(
    BackgroundImage(Res.drawable.splash24_1536x1024, Color(0xFFB9AA60)),
    BackgroundImage(Res.drawable.splash2_1920x1080, Color(0xFFD8A85F)),
    BackgroundImage(Res.drawable.splash27_1536x1024, Color(0xFFCF806B)),
    BackgroundImage(Res.drawable.splash8_2560x1600, Color(0xFF8295C8)),
    BackgroundImage(Res.drawable.splash14_1920x1080, Color(0xFF8FA6A2)),
    BackgroundImage(Res.drawable.splash15_1920x1080, Color(0xFFC79B89)),
    BackgroundImage(Res.drawable.splash19_1500x1200, Color(0xFFAAB1BC)),
    BackgroundImage(Res.drawable.splash25_1536x1024, Color(0xFF587FD0)),
)

@Composable
fun UpdaterView(
    updaterModel: UpdaterModel,
    applicationScope: ApplicationScope,
    windowScope: WindowScope,
    onMinimize: () -> Unit,
    onClose: () -> Unit
) {

    val rotwkHomeDir = UpdaterContext.context.getRotwkHomeDir()

    val patchScope = rememberCoroutineScope()
    val state by updaterModel.state.collectAsState()

    val [isSelfUpdateDialogVisible, setSelfUpdateDialogVisible] = remember { mutableStateOf(false) }
    val [isStartupFixSuggestionVisible, setStartupFixSuggestionVisible] = remember { mutableStateOf(false) }

    fun performSelfUpdate() {
        updaterModel.setSelfUpdateInProgress(true)
        updaterModel.setProgress(INDETERMINATE_PROGRESS, "Performing self update...")
        patchScope.launch {
            try {
                SelfUpdateService.downloadLatestUpdaterVersion()
                SelfUpdateService.applyUpdate()
                applicationScope.exitApplication()
            } finally {
                updaterModel.setSelfUpdateInProgress(false)
            }
        }
    }

    CompositionLocalProvider(LocalSoundVolume provides state.soundVolume) {
        FadingBackground(
            images = imagePaths,
            transitionDelay = 10.seconds,
            transitionDuration = 2.seconds
        ) { tint ->

            UpdaterViewLayout(
                menuBarSlot = {
                    Toolbar(
                        updaterModel = updaterModel,
                        tint = tint,
                        onCheckForUpdates = {
                            patchScope.launch {
                                updaterModel.setSelfUpdateState(SelfUpdateState.UNKNOWN)
                                when (SelfUpdateService.isNewVersionAvailable()) {
                                    true -> updaterModel.setSelfUpdateState(SelfUpdateState.OUTDATED)
                                    false -> updaterModel.setSelfUpdateState(SelfUpdateState.UP_TO_DATE)
                                }
                                if (state.selfUpdateState == SelfUpdateState.OUTDATED || state.selfUpdateState == SelfUpdateState.UP_TO_DATE) {
                                    setSelfUpdateDialogVisible(true)
                                }
                            }
                        },
                        dragArea = { modifier ->
                            with(windowScope) {
                                WindowDraggableArea(modifier = modifier)
                            }
                        },
                    ) {
                        Spacer(modifier = Modifier.weight(1f))
                        WindowControls(tint = tint, onMinimize = onMinimize, onClose = onClose)
                    }
                },
                statusSlot = {
                    UpdateStatusBadge(
                        selfUpdateState = state.selfUpdateState,
                        tint = tint,
                        updateEnabled = !state.gameRunning && !state.selfUpdateInProgress && !state.patchInProgress,
                        onUpdate = { performSelfUpdate() },
                    )
                },
                progressBarSlot = {
                    ProgressBar(
                        progress = state.progress,
                        text = state.progressText,
                        tint = tint,
                    )
                },
                leftButtonSlot = {
                    NinePatchButton(
                        enabled = state.requirementsMet && !state.gameRunning && !state.selfUpdateInProgress && !state.patchInProgress,
                        modifier = Modifier.weight(1f),
                        tint = tint,
                        onClick = {
                            // the game does not start without an options.ini, even when it is patched correctly
                            if (OptionFileService.getOptionsFile(Game.BFME2EP1).notExists()) {
                                setStartupFixSuggestionVisible(true)
                            }
                            updaterModel.setPatchInProgress(true)
                            patchScope.launch {
                                try {
                                    PatchService.patch(updaterModel, UpdaterContext.applicationVersion, buildSet {
                                        if (state.timerEnabled) {
                                            add(Feature.TIMER)
                                        }
                                        if (state.newMusicEnabled) {
                                            add(Feature.NEW_MUSIC)
                                        }
                                        if (state.skipIntroEnabled) {
                                            add(Feature.SKIP_INTRO)
                                        }
                                        if (state.patch202Enabled) {
                                            add(Feature.PATCH_202)
                                        }
                                        if (state.modEnabled) {
                                            add(Feature.PATCH_202)
                                            add(Feature.MOD)
                                        }
                                        // the Random faction pool's movies need game-patcher.dll, and their labels are in the mod's strings
                                        if (state.hookEnabled && state.modEnabled) {
                                            add(Feature.RANDOM_POOL)
                                        }
                                    })
                                } catch (e: Exception) {
                                    updaterModel.setPatchInProgress(false)
                                    updaterModel.setErrorDetails(
                                        ErrorDetails(
                                            message = "An unexpected error occurred updating the game: ${e.message}",
                                            cause = e
                                        )
                                    )
                                }
                            }
                        }
                    ) {
                        Text(text = "Check for Updates".uppercase())
                    }
                },
                rightButtonSlot = {
                    NinePatchButton(
                        enabled = state.requirementsMet && !state.gameRunning && !state.selfUpdateInProgress && !state.patchInProgress && state.patchedOnce,
                        modifier = Modifier.weight(1f),
                        tint = tint,
                        onClick = {
                            updaterModel.setGameRunning(true)
                            patchScope.launch {
                                runCatching {
                                    when (state.hookEnabled) {
                                        true -> GameUtils.launchGameBypassingDebugger(rotwkHomeDir, state.debugModeEnabled, state.modEnabled, state.borderlessEnabled)
                                        false -> GameUtils.launchGame(rotwkHomeDir)
                                    }
                                }.also {
                                    updaterModel.setGameRunning(false)
                                    updaterModel.setVisible(true)
                                }.onFailure { e ->
                                    updaterModel.setErrorDetails(
                                        ErrorDetails(
                                            message = "An unexpected error occurred launching the game: ${e.message}",
                                            cause = e
                                        )
                                    )
                                }
                            }
                        }
                    ) {
                        Text(text = "Start Game".uppercase())
                    }
                }
            )

            if (isSelfUpdateDialogVisible) {
                when (state.selfUpdateState) {
                    SelfUpdateState.OUTDATED -> ConfirmationDialog(
                        title = "Update available",
                        text = "Do you want to proceed and update to the latest version?",
                        tint = tint,
                        onConfirm = {
                            if (!state.gameRunning && !state.selfUpdateInProgress && !state.patchInProgress) {
                                performSelfUpdate()
                            }
                        },
                        onDismiss = {
                            setSelfUpdateDialogVisible(false)
                        }
                    )

                    SelfUpdateState.UP_TO_DATE -> MessageDialog(
                        title = "No Update available.",
                        text = "You're already using the latest version of the updater. Good Job!",
                        tint = tint,
                        onConfirm = {
                            setSelfUpdateDialogVisible(false)
                        }
                    )

                    else -> Unit
                }
            }

            if (isStartupFixSuggestionVisible) {
                ConfirmationDialog(
                    title = "Startup Fix",
                    text = "${Game.BFME2EP1.displayName} has no options.ini yet and will not start without one. Do you want to apply the startup fix now?",
                    tint = tint,
                    onConfirm = {
                        setStartupFixSuggestionVisible(false)
                        try {
                            OptionFileService.writeDefaultOptionsFile(Game.BFME2EP1)
                        } catch (e: Exception) {
                            updaterModel.setErrorDetails(
                                ErrorDetails(
                                    message = "An unexpected error occurred applying the startup fix: ${e.message}",
                                    cause = e
                                )
                            )
                        }
                    },
                    onDismiss = {
                        setStartupFixSuggestionVisible(false)
                    }
                )
            }

            val errorDetails = state.errorDetails
            if (errorDetails != null) {
                MessageDialog(
                    title = errorDetails.title,
                    text = errorDetails.message,
                    tint = tint,
                    onConfirm = {
                        updaterModel.setErrorDetails(null)
                    }
                )
            }
        }
    }

    LaunchedEffect(Unit) {
        updaterModel.setSelfUpdateState(SelfUpdateState.UNKNOWN)
        when (SelfUpdateService.isNewVersionAvailable()) {
            true -> updaterModel.setSelfUpdateState(SelfUpdateState.OUTDATED)
            false -> updaterModel.setSelfUpdateState(SelfUpdateState.UP_TO_DATE)
        }
    }
}
