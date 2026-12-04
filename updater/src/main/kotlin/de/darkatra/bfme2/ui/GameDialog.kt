package de.darkatra.bfme2.ui

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.semantics.paneTitle
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties

private val dialogScrimColor = Color.Black.copy(alpha = 0.6f)

class DialogScrimState {

    internal var openDialogs by mutableIntStateOf(0)
}

val LocalDialogScrim = staticCompositionLocalOf { DialogScrimState() }

// dialogs live in their own layer; drawing the scrim in the window below them lets it cover the whole window from the first frame on
@Composable
fun DialogScrimHost(content: @Composable () -> Unit) {

    val dialogScrim = remember { DialogScrimState() }
    val scrimAlpha by animateFloatAsState(
        targetValue = if (dialogScrim.openDialogs > 0) 1f else 0f,
        animationSpec = tween(durationMillis = 180),
    )

    CompositionLocalProvider(LocalDialogScrim provides dialogScrim) {
        Box(modifier = Modifier.fillMaxSize()) {
            content()
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .graphicsLayer { alpha = scrimAlpha }
                    .background(dialogScrimColor),
            )
        }
    }
}

@Composable
fun GameDialog(
    title: String,
    text: String,
    tint: Color,
    buttons: @Composable RowScope.() -> Unit,
) {

    val dialogScrim = LocalDialogScrim.current

    DisposableEffect(dialogScrim) {
        dialogScrim.openDialogs++
        onDispose {
            dialogScrim.openDialogs--
        }
    }

    Dialog(
        onDismissRequest = {},
        properties = DialogProperties(
            dismissOnBackPress = false,
            dismissOnClickOutside = false,
            usePlatformDefaultWidth = false,
            scrimColor = Color.Transparent,
        ),
    ) {
        val appearance = remember { Animatable(0f) }

        LaunchedEffect(Unit) {
            appearance.animateTo(1f, tween(durationMillis = 180))
        }

        Box(
            contentAlignment = Alignment.Center,
            modifier = Modifier
                .fillMaxSize()
                .padding(vertical = 24.dp),
        ) {
            FramedPanel(
                tint = tint,
                title = title,
                modifier = Modifier
                    .width(520.dp)
                    // the panel draws its title onto the frame, so it reaches screen readers through the semantics only
                    .semantics {
                        paneTitle = title
                    }
                    .graphicsLayer {
                        alpha = appearance.value
                        scaleX = 0.94f + 0.06f * appearance.value
                        scaleY = 0.94f + 0.06f * appearance.value
                    },
            ) {
                // a long message scrolls instead of pushing the buttons out of the window
                Text(
                    text = text,
                    style = panelTextStyle(tint),
                    textAlign = TextAlign.Center,
                    modifier = Modifier
                        .fillMaxWidth()
                        .weight(1f, fill = false)
                        .verticalScroll(rememberScrollState()),
                )

                Spacer(modifier = Modifier.height(20.dp))

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(10.dp, Alignment.CenterHorizontally),
                    content = buttons,
                )
            }
        }
    }
}

@Composable
fun GameDialogButton(
    text: String,
    tint: Color,
    onClick: () -> Unit,
) {
    NinePatchButton(
        onClick = onClick,
        tint = tint,
        modifier = Modifier.width(170.dp),
    ) {
        Text(text = text.uppercase())
    }
}
