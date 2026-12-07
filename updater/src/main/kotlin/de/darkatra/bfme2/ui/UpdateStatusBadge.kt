package de.darkatra.bfme2.ui

import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsHoveredAsState
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.material.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.input.pointer.PointerIcon
import androidx.compose.ui.input.pointer.pointerHoverIcon
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import de.darkatra.bfme2.ui.UpdaterModel.State.SelfUpdateState
import de.darkatra.bfme2.updater.generated.resources.Res
import de.darkatra.bfme2.updater.generated.resources.check
import org.jetbrains.compose.resources.painterResource

private val upToDateColor = Color(0xFF8BC34A)

// the plate keeps the status readable on bright backgrounds
private val statusShape = CutCornerShape(4.dp)

@Composable
fun UpdateStatusBadge(
    selfUpdateState: SelfUpdateState,
    tint: Color,
    updateEnabled: Boolean,
    onUpdate: () -> Unit,
) {
    when (selfUpdateState) {
        SelfUpdateState.UNKNOWN -> StatusRow(tint = tint, text = "Checking for Updates...") {
            Spinner(tint = tint, modifier = Modifier.size(16.dp))
        }

        SelfUpdateState.UP_TO_DATE -> StatusRow(tint = tint, text = "Up to Date") {
            Image(
                painter = painterResource(Res.drawable.check),
                contentDescription = null,
                colorFilter = ColorFilter.tint(upToDateColor),
                modifier = Modifier.size(16.dp),
            )
        }

        SelfUpdateState.OUTDATED -> UpdateAvailable(
            tint = tint,
            enabled = updateEnabled,
            onUpdate = onUpdate,
        )
    }
}

@Composable
private fun UpdateAvailable(
    tint: Color,
    enabled: Boolean,
    onUpdate: () -> Unit,
) {

    val interactionSource = remember { MutableInteractionSource() }
    val hovered by interactionSource.collectIsHoveredAsState()
    val pulse by rememberInfiniteTransition().animateFloat(
        initialValue = 0.6f,
        targetValue = 1f,
        animationSpec = infiniteRepeatable(
            animation = tween(durationMillis = 900),
            repeatMode = RepeatMode.Reverse,
        ),
    )

    HoverSoundEffect(hovered = hovered && enabled)
    val clickSound = rememberClickSound()

    StatusRow(
        tint = tint,
        text = "Update available",
        enabled = enabled,
        highlighted = hovered,
        modifier = Modifier
            .then(
                when (enabled) {
                    true -> Modifier.pointerHoverIcon(PointerIcon.Hand)
                    false -> Modifier
                }
            )
            .clickable(
                enabled = enabled,
                interactionSource = interactionSource,
                indication = null,
                onClick = {
                    clickSound()
                    onUpdate()
                },
            ),
    ) {
        Spinner(
            tint = tint,
            spinning = false,
            modifier = Modifier
                .size(16.dp)
                .graphicsLayer { alpha = if (enabled) pulse else 0.5f },
        )
    }
}

// the badge sits on the background picture without a panel behind it
@Composable
private fun statusTextStyle(tint: Color, enabled: Boolean, highlighted: Boolean): TextStyle {
    val style = menuTextStyle(tint, enabled = enabled, highlighted = highlighted)
    return when (highlighted) {
        true -> style
        false -> style.copy(shadow = buttonTextShadow)
    }
}

@Composable
private fun StatusRow(
    tint: Color,
    text: String,
    modifier: Modifier = Modifier,
    enabled: Boolean = true,
    highlighted: Boolean = false,
    icon: @Composable () -> Unit,
) {
    Row(
        verticalAlignment = Alignment.CenterVertically,
        modifier = modifier
            .background(Color.Black.copy(alpha = 0.6f), statusShape)
            .border(1.dp, lerp(Color.Black, panelTextColor(tint), 0.4f), statusShape)
            .padding(horizontal = 12.dp, vertical = 6.dp),
    ) {
        icon()
        Spacer(modifier = Modifier.width(8.dp))
        Text(
            text = text.uppercase(),
            style = statusTextStyle(tint, enabled = enabled, highlighted = highlighted),
            maxLines = 1,
            overflow = TextOverflow.Ellipsis,
        )
    }
}
