package de.darkatra.bfme2.ui

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsHoveredAsState
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.material.LocalContentColor
import androidx.compose.material.ProvideTextStyle
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.Shadow
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.graphics.luminance
import androidx.compose.ui.input.pointer.PointerIcon
import androidx.compose.ui.input.pointer.pointerHoverIcon
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import de.darkatra.bfme2.updater.generated.resources.Res
import de.darkatra.bfme2.updater.generated.resources.button_9
import de.darkatra.bfme2.updater.generated.resources.button_disabled_9
import de.darkatra.bfme2.updater.generated.resources.button_hover_9
import de.darkatra.bfme2.updater.generated.resources.button_pressed_9
import org.jetbrains.compose.resources.imageResource

private val ninePatchButtonInsets = NinePatchInsets(
    left = 14,
    top = 0,
    right = 14,
    bottom = 0,
)
private const val NINE_PATCH_BUTTON_PIXEL_SCALE = 1.3f

private val ninePatchButtonContentPadding = PaddingValues(horizontal = 18.dp)

internal val buttonTextShadow = Shadow(color = Color.Black, blurRadius = 4f)

@Composable
fun NinePatchButton(
    onClick: (() -> Unit)? = null,
    modifier: Modifier = Modifier,
    enabled: Boolean = true,
    tint: Color = Color.White,
    content: @Composable (RowScope.() -> Unit)
) {

    val interactionSource = remember {
        MutableInteractionSource()
    }

    val hovered by interactionSource.collectIsHoveredAsState()
    val pressed by interactionSource.collectIsPressedAsState()

    val defaultTexture = imageResource(Res.drawable.button_9)
    val hoverTexture = imageResource(Res.drawable.button_hover_9)
    val activeTexture = imageResource(Res.drawable.button_pressed_9)
    val disabledTexture = imageResource(Res.drawable.button_disabled_9)

    val fontFamily = gameFontFamily()
    val fontColor = buttonTextColor(tint, enabled)

    val disabledAlpha by animateFloatAsState(
        targetValue = if (enabled) 0f else 1f,
        animationSpec = tween(durationMillis = 150),
    )
    val hoverAlpha by animateFloatAsState(
        targetValue = if (enabled && hovered) 1f else 0f,
        animationSpec = tween(durationMillis = 150),
    )
    val pressedAlpha by animateFloatAsState(
        targetValue = if (enabled && pressed) 1f else 0f,
        animationSpec = tween(durationMillis = 80),
    )
    val colorFilter = ColorFilter.tint(tint, BlendMode.Modulate)

    HoverSoundEffect(hovered = hovered && enabled && onClick != null)
    val clickSound = rememberClickSound()

    Box(
        modifier = modifier
            .height(40.dp)
            .buttonLayer(defaultTexture, colorFilter, alpha = 1f)
            .buttonLayer(disabledTexture, colorFilter, disabledAlpha)
            .buttonLayer(hoverTexture, colorFilter, hoverAlpha)
            .buttonLayer(activeTexture, colorFilter, pressedAlpha)
            .then(
                when (onClick) {
                    null -> Modifier
                    else -> Modifier
                        .pointerHoverIcon(
                            when (enabled) {
                                true -> PointerIcon.Hand
                                false -> PointerIcon.Default
                            }
                        )
                        .clickable(
                            enabled = enabled,
                            interactionSource = interactionSource,
                            indication = null,
                            onClick = {
                                clickSound()
                                onClick()
                            },
                        )
                }
            ),
        contentAlignment = Alignment.Center,
    ) {
        CompositionLocalProvider(LocalContentColor provides fontColor) {
            ProvideTextStyle(
                value = TextStyle(
                    color = fontColor,
                    fontFamily = fontFamily,
                    fontSize = 16.sp,
                    shadow = buttonTextShadow,
                    platformStyle = smoothTextPlatformStyle,
                )
            ) {
                Row(
                    modifier = Modifier.padding(ninePatchButtonContentPadding),
                    content = content
                )
            }
        }
    }
}

private fun Modifier.buttonLayer(
    texture: ImageBitmap,
    colorFilter: ColorFilter,
    alpha: Float,
): Modifier {
    return ninePatch(
        image = texture,
        insets = ninePatchButtonInsets,
        pixelScale = NINE_PATCH_BUTTON_PIXEL_SCALE,
        colorFilter = colorFilter,
        alpha = alpha,
    )
}

internal fun buttonTextColor(tint: Color, enabled: Boolean): Color {
    val contrastingColor = when {
        tint.luminance() > 0.5f -> Color.Black
        else -> Color.White
    }
    val color = lerp(contrastingColor, tint.copy(alpha = 1f), 0.3f)
    return when {
        enabled -> color
        else -> color.copy(alpha = 0.6f)
    }
}
