package de.darkatra.bfme2.ui

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.drag
import androidx.compose.foundation.focusable
import androidx.compose.foundation.hoverable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsFocusedAsState
import androidx.compose.foundation.interaction.collectIsHoveredAsState
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawWithContent
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.drawscope.clipRect
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.KeyEventType
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.onKeyEvent
import androidx.compose.ui.input.key.type
import androidx.compose.ui.input.pointer.PointerIcon
import androidx.compose.ui.input.pointer.pointerHoverIcon
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.layout
import androidx.compose.ui.semantics.ProgressBarRangeInfo
import androidx.compose.ui.semantics.disabled
import androidx.compose.ui.semantics.progressBarRangeInfo
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.setProgress
import androidx.compose.ui.unit.dp
import de.darkatra.bfme2.updater.generated.resources.Res
import de.darkatra.bfme2.updater.generated.resources.progress_indicator_9
import de.darkatra.bfme2.updater.generated.resources.spinner
import org.jetbrains.compose.resources.imageResource
import org.jetbrains.compose.resources.painterResource
import kotlin.math.roundToInt

private val sliderThumbSize = 20.dp
private val sliderTrackHeight = 10.dp

@Composable
fun GameSlider(
    value: Float,
    onValueChange: (Float) -> Unit,
    tint: Color,
    modifier: Modifier = Modifier,
    enabled: Boolean = true,
    steps: Int = 10,
) {

    val indicatorTexture = imageResource(Res.drawable.progress_indicator_9)
    val interactionSource = remember { MutableInteractionSource() }
    val hovered by interactionSource.collectIsHoveredAsState()
    val focused by interactionSource.collectIsFocusedAsState()
    val focusVisible = isFocusVisible(focused)
    var dragging by remember { mutableStateOf(false) }
    val currentValue by rememberUpdatedState(value)
    val currentOnValueChange by rememberUpdatedState(onValueChange)
    val fraction = value.coerceIn(0f, 1f)

    val highlight by animateFloatAsState(
        targetValue = if (enabled && (hovered || dragging || focusVisible)) 1f else 0f,
        animationSpec = tween(durationMillis = 120),
    )
    val baseColor = lerp(Color.White, tint.copy(alpha = 1f), 0.3f)
    val thumbColor = lerp(baseColor, Color.White, highlight)
    val alpha = when (enabled) {
        true -> 1f
        false -> 0.5f
    }

    Box(
        contentAlignment = Alignment.CenterStart,
        modifier = modifier
            .height(sliderThumbSize)
            .graphicsLayer { this.alpha = alpha }
            .semantics {
                progressBarRangeInfo = ProgressBarRangeInfo(fraction, 0f..1f, (steps - 1).coerceAtLeast(0))
                when (enabled) {
                    true -> setProgress { target ->
                        val newValue = snapSliderValue(target, steps)
                        if (newValue != currentValue) {
                            currentOnValueChange(newValue)
                        }
                        true
                    }

                    false -> disabled()
                }
            }
            .hoverable(interactionSource = interactionSource, enabled = enabled)
            .focusable(enabled = enabled, interactionSource = interactionSource)
            .onKeyEvent { event ->
                val target = when {
                    event.type != KeyEventType.KeyDown -> null
                    event.key == Key.DirectionLeft || event.key == Key.DirectionDown -> currentValue - 1f / steps
                    event.key == Key.DirectionRight || event.key == Key.DirectionUp -> currentValue + 1f / steps
                    event.key == Key.MoveHome -> 0f
                    event.key == Key.MoveEnd -> 1f
                    else -> null
                }
                when (target) {
                    null -> false
                    else -> {
                        val newValue = snapSliderValue(target, steps)
                        if (newValue != currentValue) {
                            currentOnValueChange(newValue)
                        }
                        true
                    }
                }
            }
            .then(
                when (enabled) {
                    true -> Modifier.pointerHoverIcon(PointerIcon.Hand)
                    false -> Modifier
                }
            )
            .pointerInput(enabled, steps) {
                if (!enabled) {
                    return@pointerInput
                }
                val thumbRadius = sliderThumbSize.toPx() / 2

                fun update(x: Float) {
                    val newValue = sliderValueAt(x, size.width.toFloat(), thumbRadius, steps)
                    if (newValue != currentValue) {
                        currentOnValueChange(newValue)
                    }
                }

                awaitEachGesture {
                    val down = awaitFirstDown()
                    dragging = true
                    try {
                        down.consume()
                        update(down.position.x)
                        drag(down.id) { change ->
                            change.consume()
                            update(change.position.x)
                        }
                    } finally {
                        dragging = false
                    }
                }
            },
    ) {

        Box(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = sliderThumbSize / 2 - 2.dp)
                .height(sliderTrackHeight)
                .background(Color.Black.copy(alpha = 0.6f), CutCornerShape(2.dp))
                .border(1.dp, lerp(Color.Black, baseColor, 0.55f), CutCornerShape(2.dp))
                .padding(2.dp),
        ) {
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .drawWithContent {
                        clipRect(right = size.width * fraction) {
                            this@drawWithContent.drawContent()
                        }
                    }
                    .ninePatch(
                        image = indicatorTexture,
                        insets = NinePatchInsets(left = 4, top = 0, right = 4, bottom = 0),
                        colorFilter = ColorFilter.tint(tint.copy(alpha = 1f), BlendMode.Modulate),
                    ),
            )
        }

        Image(
            painter = painterResource(Res.drawable.spinner),
            contentDescription = null,
            colorFilter = ColorFilter.tint(thumbColor, BlendMode.Modulate),
            modifier = Modifier
                .layout { measurable, constraints ->
                    val placeable = measurable.measure(constraints.copy(minWidth = 0))
                    layout(placeable.width, placeable.height) {
                        placeable.place(((constraints.maxWidth - placeable.width) * fraction).roundToInt(), 0)
                    }
                }
                .size(sliderThumbSize),
        )
    }
}

internal fun sliderValueAt(x: Float, width: Float, thumbRadius: Float, steps: Int): Float {
    val travel = width - 2 * thumbRadius
    if (travel <= 0f || steps <= 0) {
        return 0f
    }
    return snapSliderValue((x - thumbRadius) / travel, steps)
}

internal fun snapSliderValue(value: Float, steps: Int): Float {
    if (steps <= 0 || !value.isFinite()) {
        return 0f
    }
    return (value.coerceIn(0f, 1f) * steps).roundToInt() / steps.toFloat()
}
