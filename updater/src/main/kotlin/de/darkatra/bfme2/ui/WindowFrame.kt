package de.darkatra.bfme2.ui

import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.FrameWindowScope
import org.jetbrains.skiko.OS
import org.jetbrains.skiko.hostOs

private val windowCornerRadius = 10.dp
private val windowShadowStyle = WindowShadowStyle(
    margin = 32,
    cornerRadius = 10,
    blurRadius = 30,
    offsetY = 4,
    opacity = 0.26f,
)
// the window is transparent so that its corners can be rounded
@Composable
fun FrameWindowScope.RoundedWindowFrame(content: @Composable () -> Unit) {

    DisposableEffect(window) {
        val shadow = when (hostOs) {
            OS.Windows -> WindowShadow.attach(window, windowShadowStyle)
            else -> null
        }
        onDispose {
            shadow?.dispose()
        }
    }

    Box(
        modifier = Modifier
            .fillMaxSize()
            .clip(RoundedCornerShape(windowCornerRadius)),
    ) {
        DialogScrimHost(content = content)
    }
}
