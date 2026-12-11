package de.darkatra.bfme2.ui

import androidx.compose.foundation.layout.RowScope
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import de.darkatra.bfme2.UpdaterContext
import de.darkatra.bfme2.game.Game
import de.darkatra.bfme2.game.OptionFileService
import de.darkatra.bfme2.patch.PatchConstants
import de.darkatra.bfme2.patch.PatchService
import de.darkatra.bfme2.registry.RegistryService
import de.darkatra.bfme2.ui.UpdaterModel.State.ErrorDetails
import kotlinx.coroutines.launch
import java.awt.Desktop
import kotlin.io.path.exists

@Composable
fun Toolbar(
    updaterModel: UpdaterModel,
    tint: Color,
    onCheckForUpdates: () -> Unit,
    dragArea: @Composable (Modifier) -> Unit,
    trailingContent: @Composable RowScope.() -> Unit
) {

    val state by updaterModel.state.collectAsState()
    val soundPreviewScope = rememberCoroutineScope()

    val [gameToFix, setGameToFix] = remember { mutableStateOf<Game?>(null) }
    val [isFixConfirmationDialogVisible, setFixConfirmationDialogVisible] = remember { mutableStateOf(false) }
    val [isFixSuccessDialogVisible, setFixSuccessDialogVisible] = remember { mutableStateOf(false) }

    fun fixGame(gameToFix: Game, force: Boolean = false) {

        setGameToFix(gameToFix)

        if (!force && OptionFileService.getOptionsFile(gameToFix).exists()) {
            setFixConfirmationDialogVisible(true)
            return
        }

        OptionFileService.writeDefaultOptionsFile(gameToFix)
        setFixSuccessDialogVisible(true)
    }

    GameMenuBar(tint = tint, dragArea = dragArea, trailingContent = trailingContent) {

        Menu(text = "Startup Fix") {
            Item(
                text = "Fix ${Game.BFME2.displayName}",
                enabled = state.errorDetails == null,
                onClick = { fixGame(Game.BFME2) }
            )
            Item(
                text = "Fix ${Game.BFME2EP1.displayName}",
                enabled = state.errorDetails == null,
                onClick = { fixGame(Game.BFME2EP1) }
            )
        }

        Menu(text = "Game Settings") {
            CheckboxItem(
                text = "Timer",
                enabled = !state.patchInProgress && state.errorDetails == null,
                checked = state.timerEnabled,
                onCheckedChange = { timerEnabled ->
                    updaterModel.setTimerEnabled(timerEnabled)
                }
            )
            CheckboxItem(
                text = "New Music",
                enabled = !state.patchInProgress && state.errorDetails == null,
                checked = state.newMusicEnabled,
                onCheckedChange = { newMusicEnabled ->
                    updaterModel.setNewMusicEnabled(newMusicEnabled)
                }
            )
            CheckboxItem(
                text = "Skip Intro",
                enabled = !state.patchInProgress && state.errorDetails == null,
                checked = state.skipIntroEnabled,
                onCheckedChange = { skipIntroEnabled ->
                    updaterModel.setSkipIntroEnabled(skipIntroEnabled)
                }
            )
            CheckboxItem(
                text = "Patch 2.02",
                enabled = !state.patchInProgress && state.errorDetails == null,
                checked = state.patch202Enabled,
                onCheckedChange = { patch202Enabled ->
                    updaterModel.setPatch202Enabled(patch202Enabled)
                }
            )
            CheckboxItem(
                text = "Mod",
                enabled = !state.patchInProgress && state.errorDetails == null,
                checked = state.modEnabled,
                onCheckedChange = { modEnabled ->
                    updaterModel.setModEnabled(modEnabled)
                }
            )
            CheckboxItem(
                text = "Borderless Window",
                enabled = state.hookEnabled && !state.patchInProgress && state.errorDetails == null,
                checked = state.borderlessEnabled,
                onCheckedChange = { borderlessEnabled ->
                    updaterModel.setBorderlessEnabled(borderlessEnabled)
                }
            )
        }

        Menu(text = "Updater Settings") {
            CheckboxItem(
                text = "Tray Icon",
                enabled = state.errorDetails == null,
                checked = state.trayIconEnabled,
                onCheckedChange = { trayIconEnabled ->
                    updaterModel.setTrayIconEnabled(trayIconEnabled)
                }
            )
            CheckboxItem(
                text = "Hook Game",
                enabled = !state.patchInProgress && state.errorDetails == null,
                checked = state.hookEnabled,
                onCheckedChange = { hookEnabled ->
                    try {
                        when {
                            hookEnabled -> RegistryService.setExpansionDebugger(UpdaterContext.applicationHome)
                            else -> RegistryService.resetExpansionDebugger()
                        }
                        PatchService.configureCompatModeIfNecessary(hookEnabled)
                    } catch (e: Exception) {
                        updaterModel.setErrorDetails(
                            ErrorDetails(
                                message = "An unexpected error occurred enabling the hook: ${e.message}",
                                cause = e
                            )
                        )
                    }
                    updaterModel.setHookEnabled(hookEnabled)
                }
            )
            CheckboxItem(
                text = "Debug Mode",
                enabled = state.errorDetails == null,
                checked = state.debugModeEnabled,
                onCheckedChange = { debugModeEnabled ->
                    updaterModel.setDebugModeEnabled(debugModeEnabled)
                }
            )
            SliderItem(
                text = "Sound Volume",
                value = state.soundVolume,
                enabled = state.errorDetails == null,
                onValueChange = { soundVolume ->
                    updaterModel.setSoundVolume(soundVolume)
                    soundPreviewScope.launch {
                        HoverSound.play(soundVolume)
                    }
                }
            )
        }

        Menu(text = "Version") {
            Item(text = "Version ${UpdaterContext.applicationVersion}", onClick = {
                if (Desktop.isDesktopSupported()) {
                    val desktop = Desktop.getDesktop()
                    if (desktop.isSupported(Desktop.Action.BROWSE)) {
                        desktop.browse(PatchConstants.SOURCE_URL)
                    }
                }
            })
            Item(
                text = "Check Updates",
                enabled = state.errorDetails == null,
                onClick = onCheckForUpdates
            )
        }

        Menu(text = "Credits") {
            Item(text = "Third Party Notices", onClick = {
                if (Desktop.isDesktopSupported()) {
                    val desktop = Desktop.getDesktop()
                    if (desktop.isSupported(Desktop.Action.BROWSE)) {
                        desktop.browse(PatchConstants.THIRD_PARTY_NOTICES_URL)
                    }
                }
            })
        }
    }

    if (isFixConfirmationDialogVisible && gameToFix != null) {
        ConfirmationDialog(
            title = "Startup Fix",
            text = "${gameToFix.displayName} seems to be working just fine. Trying to fix the game again could result in the loss of settings. Are you sure that you want to continue?",
            tint = tint,
            onConfirm = {
                setFixConfirmationDialogVisible(false)
                fixGame(gameToFix, true)
            },
            onDismiss = {
                setFixConfirmationDialogVisible(false)
                setGameToFix(null)
            }
        )
    }

    if (isFixSuccessDialogVisible && gameToFix != null) {
        MessageDialog(
            title = "Startup Fix",
            text = "Fixed ${gameToFix.displayName}. The options.ini file was created successfully.",
            tint = tint,
            onConfirm = {
                setFixSuccessDialogVisible(false)
                setGameToFix(null)
            }
        )
    }
}
