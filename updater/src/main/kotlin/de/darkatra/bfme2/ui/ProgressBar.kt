package de.darkatra.bfme2.ui

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.progressSemantics
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.material.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawWithContent
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.clipRect
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import de.darkatra.bfme2.updater.generated.resources.Res
import de.darkatra.bfme2.updater.generated.resources.progress_bar_9
import de.darkatra.bfme2.updater.generated.resources.progress_indicator_9
import org.jetbrains.compose.resources.imageResource
import kotlin.math.roundToInt

const val INDETERMINATE_PROGRESS = -1f
private const val INDETERMINATE_INDICATOR_FRACTION = 0.35f
private const val PROGRESS_BAR_PIXEL_SCALE = 1.3f

// the cut corners of the fill hide anything narrower than this
private val PROGRESS_BAR_MINIMUM_FILL = 8.dp

private val progressBarFrameInsets = NinePatchInsets(
    left = 14,
    top = 0,
    right = 14,
    bottom = 0,
)

@Composable
fun ProgressBar(
    progress: Float,
    text: String,
    tint: Color = Color.White,
) {

    val frameTexture = imageResource(Res.drawable.progress_bar_9)
    val indicatorTexture = imageResource(Res.drawable.progress_indicator_9)
    val fontFamily = gameFontFamily()
    val indicatorModifier = Modifier
        .fillMaxSize()
        .padding(5.dp)
        .clip(CutCornerShape(3.dp))

    Box(
        contentAlignment = Alignment.Center,
        modifier = Modifier
            .height(40.dp)
            .ninePatch(
                image = frameTexture,
                insets = progressBarFrameInsets,
                pixelScale = PROGRESS_BAR_PIXEL_SCALE,
                colorFilter = ColorFilter.tint(tint, BlendMode.Modulate),
            ),
    ) {

        TexturedProgressIndicator(
            progress = progress,
            texture = indicatorTexture,
            tint = tint,
            modifier = indicatorModifier,
        )

        Text(
            text = text.uppercase(),
            maxLines = 1,
            style = progressBarTextStyle(tint).copy(fontFamily = fontFamily, platformStyle = smoothTextPlatformStyle),
        )
    }
}

@Composable
private fun TexturedProgressIndicator(
    progress: Float,
    texture: ImageBitmap,
    tint: Color,
    modifier: Modifier = Modifier,
) {

    val colorFilter = ColorFilter.tint(tint.copy(alpha = 1f), BlendMode.Modulate)
    val semanticsModifier = when {
        progress == INDETERMINATE_PROGRESS -> Modifier.progressSemantics()
        else -> Modifier.progressSemantics(progressBarIndicatorFraction(progress))
    }

    BoxWithConstraints(
        modifier = modifier.then(semanticsModifier),
    ) {
        if (progress == INDETERMINATE_PROGRESS) {
            val transition = rememberInfiniteTransition()
            val animationProgress by transition.animateFloat(
                initialValue = 0f,
                targetValue = 1f,
                animationSpec = infiniteRepeatable(
                    animation = tween(durationMillis = 1_200, easing = LinearEasing),
                    repeatMode = RepeatMode.Restart,
                ),
            )
            val trackWidth = with(LocalDensity.current) { maxWidth.toPx() }
            val indicatorWidth = trackWidth * INDETERMINATE_INDICATOR_FRACTION

            Box(
                modifier = Modifier
                    .fillMaxHeight()
                    .fillMaxWidth(INDETERMINATE_INDICATOR_FRACTION)
                    .offset {
                        IntOffset(
                            x = ((trackWidth + indicatorWidth) * animationProgress - indicatorWidth).roundToInt(),
                            y = 0,
                        )
                    }
                    .texturedProgressIndicator(texture, colorFilter)
            )
        } else {
            val fraction = progressBarIndicatorFraction(progress)
            val animatedFraction = remember { Animatable(fraction) }
            val shimmer by rememberInfiniteTransition().animateFloat(
                initialValue = 0f,
                targetValue = 1f,
                animationSpec = infiniteRepeatable(
                    animation = tween(durationMillis = 2_400, easing = LinearEasing),
                    repeatMode = RepeatMode.Restart,
                ),
            )

            LaunchedEffect(fraction) {
                when {
                    fraction < animatedFraction.value -> animatedFraction.snapTo(fraction)
                    else -> animatedFraction.animateTo(fraction, tween(durationMillis = 400))
                }
            }

            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .drawWithContent {
                        val filledWidth = progressBarFilledWidth(
                            totalWidth = size.width,
                            fraction = animatedFraction.value,
                            minimumWidth = PROGRESS_BAR_MINIMUM_FILL.toPx(),
                        )
                        clipRect(right = filledWidth) {
                            this@drawWithContent.drawContent()
                            if (animatedFraction.value in 0f..<1f) {
                                drawShimmer(filledWidth, shimmer)
                            }
                        }
                    }
                    .texturedProgressIndicator(texture, colorFilter)
            )
        }
    }
}

private fun DrawScope.drawShimmer(filledWidth: Float, progress: Float) {
    val bandWidth = size.height * 4
    val left = (filledWidth + bandWidth) * progress - bandWidth
    drawRect(
        brush = Brush.horizontalGradient(
            0f to Color.Transparent,
            0.5f to Color.White.copy(alpha = 0.25f),
            1f to Color.Transparent,
            startX = left,
            endX = left + bandWidth,
        ),
        topLeft = Offset(left, 0f),
        size = Size(bandWidth, size.height),
    )
}

private fun Modifier.texturedProgressIndicator(
    texture: ImageBitmap,
    colorFilter: ColorFilter,
): Modifier {
    return ninePatch(
        image = texture,
        insets = NinePatchInsets(
            left = 4,
            top = 0,
            right = 4,
            bottom = 0,
        ),
        pixelScale = 1f,
        colorFilter = colorFilter,
    )
}

internal fun progressBarFilledWidth(totalWidth: Float, fraction: Float, minimumWidth: Float): Float {
    if (fraction <= 0f) {
        return 0f
    }
    val visibleMinimum = minimumWidth.coerceAtMost(totalWidth)
    return visibleMinimum + (totalWidth - visibleMinimum) * fraction.coerceAtMost(1f)
}

internal fun progressBarIndicatorFraction(progress: Float): Float {
    return when {
        !progress.isFinite() -> 0f
        else -> progress.coerceIn(0f, 1f)
    }
}

internal fun progressBarTextStyle(tint: Color): TextStyle {
    return TextStyle(
        color = buttonTextColor(tint, enabled = true),
        fontSize = 15.sp,
        fontWeight = FontWeight.W400,
        lineHeight = 15.sp,
        textAlign = TextAlign.Center,
        shadow = buttonTextShadow,
    )
}
