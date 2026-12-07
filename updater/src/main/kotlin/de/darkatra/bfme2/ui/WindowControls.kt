package de.darkatra.bfme2.ui

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsHoveredAsState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp

private val closeHoverColor = Color(0xFFC42B1C)
private val windowControlShape = RoundedCornerShape(6.dp)

@Composable
fun WindowControls(
    tint: Color,
    onMinimize: () -> Unit,
    onClose: () -> Unit,
) {
    Row(
        horizontalArrangement = Arrangement.spacedBy(2.dp),
        modifier = Modifier.padding(end = 6.dp),
    ) {
        WindowControlButton(
            label = "Minimize",
            tint = tint,
            hoverColor = tint.copy(alpha = 0.3f),
            onClick = onMinimize,
        ) { color ->
            val y = size.height / 2
            drawLine(color, Offset(0f, y), Offset(size.width, y), strokeWidth = 1.5.dp.toPx(), cap = StrokeCap.Round)
        }
        WindowControlButton(
            label = "Close",
            tint = tint,
            hoverColor = closeHoverColor,
            onClick = onClose,
        ) { color ->
            val stroke = 1.5.dp.toPx()
            drawLine(color, Offset.Zero, Offset(size.width, size.height), strokeWidth = stroke, cap = StrokeCap.Round)
            drawLine(color, Offset(size.width, 0f), Offset(0f, size.height), strokeWidth = stroke, cap = StrokeCap.Round)
        }
    }
}

@Composable
private fun WindowControlButton(
    label: String,
    tint: Color,
    hoverColor: Color,
    onClick: () -> Unit,
    icon: DrawScope.(Color) -> Unit,
) {

    val interactionSource = remember { MutableInteractionSource() }
    val hovered by interactionSource.collectIsHoveredAsState()
    // only the strength is animated: the tint changes every frame during a background transition, and fading from transparent
    // black darkened the fill
    val hoverStrength by animateFloatAsState(
        targetValue = if (hovered) 1f else 0f,
        animationSpec = tween(durationMillis = 120),
    )
    val background = hoverColor.copy(alpha = hoverColor.alpha * hoverStrength)
    val iconColor = if (hovered) Color.White else panelTextColor(tint)

    Box(
        contentAlignment = Alignment.Center,
        modifier = Modifier
            .size(width = 40.dp, height = 28.dp)
            .clip(windowControlShape)
            .background(background)
            .clickable(
                interactionSource = interactionSource,
                indication = null,
                role = Role.Button,
                onClick = onClick,
            )
            .semantics {
                contentDescription = label
            },
    ) {
        Canvas(modifier = Modifier.size(10.dp)) {
            icon(iconColor)
        }
    }
}
