package de.darkatra.bfme2.ui

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.tween
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.width
import androidx.compose.material.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties

private val dialogScrimColor = Color.Black.copy(alpha = 0.6f)

@Composable
fun GameDialog(
    title: String,
    text: String,
    tint: Color,
    buttons: @Composable RowScope.() -> Unit,
) {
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
        val [windowMargin, windowCornerRadius] = LocalWindowFrame.current

        LaunchedEffect(Unit) {
            appearance.animateTo(1f, tween(durationMillis = 180))
        }

        // the scrim only covers the visible window, not the transparent margin of a rounded window
        Box(
            contentAlignment = Alignment.Center,
            modifier = Modifier
                .fillMaxSize()
                .drawBehind {
                    val margin = windowMargin.toPx()
                    drawRoundRect(
                        color = dialogScrimColor,
                        topLeft = Offset(margin, margin),
                        size = Size(size.width - 2 * margin, size.height - 2 * margin),
                        cornerRadius = CornerRadius(windowCornerRadius.toPx()),
                        alpha = appearance.value,
                    )
                },
        ) {
            FramedPanel(
                tint = tint,
                title = title,
                modifier = Modifier
                    .width(520.dp)
                    .graphicsLayer {
                        alpha = appearance.value
                        scaleX = 0.94f + 0.06f * appearance.value
                        scaleY = 0.94f + 0.06f * appearance.value
                    },
            ) {
                Text(
                    text = text,
                    style = panelTextStyle(tint),
                    textAlign = TextAlign.Center,
                    modifier = Modifier.fillMaxWidth(),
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
