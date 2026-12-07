package de.darkatra.bfme2.ui

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsFocusedAsState
import androidx.compose.foundation.interaction.collectIsHoveredAsState
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.selection.toggleable
import androidx.compose.material.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.CompositingStrategy
import androidx.compose.ui.graphics.ImageShader
import androidx.compose.ui.graphics.Shadow
import androidx.compose.ui.graphics.ShaderBrush
import androidx.compose.ui.graphics.TileMode
import androidx.compose.ui.graphics.drawscope.inset
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.KeyEventType
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.input.key.type
import androidx.compose.ui.input.pointer.PointerIcon
import androidx.compose.ui.input.pointer.pointerHoverIcon
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.IntRect
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Popup
import androidx.compose.ui.window.PopupPositionProvider
import androidx.compose.ui.window.PopupProperties
import de.darkatra.bfme2.updater.generated.resources.Res
import de.darkatra.bfme2.updater.generated.resources.frame_background
import de.darkatra.bfme2.updater.generated.resources.menu_frame_9
import org.jetbrains.compose.resources.imageResource
import kotlin.math.roundToInt

private val menuFrameInsets = NinePatchInsets(
    left = 40,
    top = 40,
    right = 40,
    bottom = 40,
)
private const val MENU_FRAME_PIXEL_SCALE = 2f

private val menuOpenKeys = setOf(Key.Enter, Key.NumPadEnter, Key.Spacebar, Key.DirectionDown)

@Composable
fun GameMenuBar(
    tint: Color,
    modifier: Modifier = Modifier,
    dragArea: @Composable (Modifier) -> Unit = {},
    trailingContent: @Composable RowScope.() -> Unit = {},
    content: @Composable GameMenuBarScope.() -> Unit,
) {

    val scope = remember(tint) { GameMenuBarScope(tint) }

    Box(
        modifier = modifier
            .fillMaxWidth()
            .background(
                Brush.verticalGradient(
                    0f to Color.Black.copy(alpha = 0.85f),
                    1f to Color.Transparent,
                )
            ),
    ) {
        dragArea(Modifier.matchParentSize())
        Row(
            verticalAlignment = Alignment.CenterVertically,
            modifier = Modifier
                .fillMaxWidth()
                .padding(start = 4.dp, top = 6.dp, bottom = 8.dp),
        ) {
            scope.content()
            trailingContent()
        }
    }
}

class GameMenuBarScope internal constructor(
    private val tint: Color,
) {

    @Composable
    fun Menu(
        text: String,
        content: @Composable GameMenuScope.() -> Unit,
    ) {

        var expanded by remember { mutableStateOf(false) }
        // a popup that takes the focus swallows the click on another menu title, so only keyboard users get one
        var openedWithKeyboard by remember { mutableStateOf(false) }
        val interactionSource = remember { MutableInteractionSource() }
        val hovered by interactionSource.collectIsHoveredAsState()
        val focused by interactionSource.collectIsFocusedAsState()
        val focusVisible = isFocusVisible(focused)
        val menuScope = remember(tint) { GameMenuScope(tint, onDismiss = { expanded = false }) }

        HoverSoundEffect(hovered = hovered)
        val clickSound = rememberClickSound()

        Box {
            Text(
                text = text.uppercase(),
                style = menuTextStyle(tint, enabled = true, highlighted = hovered || expanded || focusVisible),
                modifier = Modifier
                    .pointerHoverIcon(PointerIcon.Hand)
                    .onPreviewKeyEvent { event ->
                        when {
                            event.type == KeyEventType.KeyDown && event.key in menuOpenKeys -> {
                                openedWithKeyboard = true
                                expanded = !expanded
                                true
                            }

                            else -> false
                        }
                    }
                    .clickable(
                        interactionSource = interactionSource,
                        indication = null,
                        onClick = {
                            clickSound()
                            openedWithKeyboard = false
                            expanded = !expanded
                        },
                    )
                    .padding(horizontal = 10.dp, vertical = 8.dp),
            )

            if (expanded) {
                Popup(
                    popupPositionProvider = BelowAnchorPositionProvider,
                    onDismissRequest = {
                        // a click on the title toggles the menu by itself
                        if (!hovered) {
                            expanded = false
                        }
                    },
                    properties = PopupProperties(focusable = openedWithKeyboard),
                ) {
                    GameMenuPanel(tint = tint) {
                        menuScope.content()
                    }
                }
            }
        }
    }
}

class GameMenuScope internal constructor(
    private val tint: Color,
    private val onDismiss: () -> Unit,
) {

    @Composable
    fun Item(
        text: String,
        enabled: Boolean = true,
        onClick: () -> Unit,
    ) {
        GameMenuRow(
            enabled = enabled,
            onClick = {
                onDismiss()
                onClick()
            },
        ) {
            Text(
                text = text.uppercase(),
                style = menuTextStyle(tint, enabled, highlighted = false),
            )
        }
    }

    @Composable
    fun CheckboxItem(
        text: String,
        checked: Boolean,
        enabled: Boolean = true,
        onCheckedChange: (Boolean) -> Unit,
    ) {
        GameMenuRow(
            enabled = enabled,
            checked = checked,
            onClick = { onCheckedChange(!checked) },
        ) {
            GameCheckbox(checked = checked, tint = tint, enabled = enabled)
            Spacer(modifier = Modifier.width(10.dp))
            Text(
                text = text.uppercase(),
                style = menuTextStyle(tint, enabled, highlighted = false),
            )
        }
    }

    @Composable
    fun SliderItem(
        text: String,
        value: Float,
        enabled: Boolean = true,
        onValueChange: (Float) -> Unit,
    ) {

        val valueStyle = menuTextStyle(tint, enabled, highlighted = false)
        val textMeasurer = rememberTextMeasurer()
        // reserves the width of the widest value so that the menu keeps its width while the slider moves
        val valueWidth = with(LocalDensity.current) {
            textMeasurer.measure(text = "100%", style = valueStyle).size.width.toDp()
        }

        Column(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 12.dp, vertical = 6.dp),
        ) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(
                    text = text.uppercase(),
                    style = menuTextStyle(tint, enabled, highlighted = false),
                    modifier = Modifier.weight(1f),
                )
                Spacer(modifier = Modifier.width(10.dp))
                Text(
                    text = "${(value * 100).roundToInt()}%",
                    style = valueStyle,
                    textAlign = TextAlign.End,
                    maxLines = 1,
                    modifier = Modifier.width(valueWidth),
                )
            }
            Spacer(modifier = Modifier.height(4.dp))
            GameSlider(
                value = value,
                onValueChange = onValueChange,
                tint = tint,
                enabled = enabled,
                modifier = Modifier.fillMaxWidth(),
            )
        }
    }

    @Composable
    private fun GameMenuRow(
        enabled: Boolean,
        onClick: () -> Unit,
        checked: Boolean? = null,
        content: @Composable RowScope.() -> Unit,
    ) {

        val interactionSource = remember { MutableInteractionSource() }
        val hovered by interactionSource.collectIsHoveredAsState()
        val focused by interactionSource.collectIsFocusedAsState()
        val focusVisible = isFocusVisible(focused)
        val highlightAlpha by animateFloatAsState(
            targetValue = if ((hovered || focusVisible) && enabled) 1f else 0f,
            animationSpec = tween(durationMillis = 120),
        )

        HoverSoundEffect(hovered = hovered && enabled)
        val clickSound = rememberClickSound()

        Row(
            verticalAlignment = Alignment.CenterVertically,
            modifier = Modifier
                .fillMaxWidth()
                .menuRowHighlight(tint, highlightAlpha)
                .then(
                    when (enabled) {
                        true -> Modifier.pointerHoverIcon(PointerIcon.Hand)
                        false -> Modifier
                    }
                )
                .then(
                    when (checked) {
                        null -> Modifier.clickable(
                            enabled = enabled,
                            interactionSource = interactionSource,
                            indication = null,
                            role = Role.Button,
                            onClick = {
                                clickSound()
                                onClick()
                            },
                        )

                        else -> Modifier.toggleable(
                            value = checked,
                            enabled = enabled,
                            interactionSource = interactionSource,
                            indication = null,
                            role = Role.Checkbox,
                            onValueChange = {
                                clickSound()
                                onClick()
                            },
                        )
                    }
                )
                .padding(horizontal = 12.dp, vertical = 6.dp),
            content = content,
        )
    }
}

@Composable
private fun GameMenuPanel(
    tint: Color,
    content: @Composable ColumnScope.() -> Unit,
) {

    val frame = imageResource(Res.drawable.menu_frame_9)
    val background = imageResource(Res.drawable.frame_background)
    val colorFilter = ColorFilter.tint(tint, BlendMode.Modulate)
    val appearance = remember { Animatable(0f) }

    LaunchedEffect(Unit) {
        appearance.animateTo(1f, tween(durationMillis = 140))
    }

    Column(
        modifier = Modifier
            .graphicsLayer {
                alpha = appearance.value
                translationY = (appearance.value - 1f) * 6.dp.toPx()
            }
            .width(IntrinsicSize.Max)
            .widthIn(min = 180.dp)
            .drawBehind {
                inset(3.dp.toPx()) {
                    drawRect(
                        brush = ShaderBrush(ImageShader(background, TileMode.Repeated, TileMode.Repeated)),
                        colorFilter = colorFilter,
                    )
                }
            }
            .ninePatch(
                image = frame,
                insets = menuFrameInsets,
                pixelScale = MENU_FRAME_PIXEL_SCALE,
                colorFilter = colorFilter,
            )
            .padding(10.dp),
        content = content,
    )
}

@Composable
internal fun menuTextStyle(tint: Color, enabled: Boolean, highlighted: Boolean): TextStyle {
    val color = when {
        !enabled -> panelTextColor(tint).copy(alpha = 0.45f)
        highlighted -> Color.White
        else -> panelTextColor(tint)
    }
    return TextStyle(
        color = color,
        fontFamily = gameFontFamily(),
        fontSize = 14.sp,
        shadow = when (highlighted) {
            true -> Shadow(color = tint.copy(alpha = 1f), offset = Offset.Zero, blurRadius = 8f)
            false -> null
        },
        platformStyle = smoothTextPlatformStyle,
    )
}

private fun Modifier.menuRowHighlight(tint: Color, alpha: Float): Modifier {
    return this
        .graphicsLayer(compositingStrategy = CompositingStrategy.Offscreen)
        .drawBehind {
            if (alpha <= 0f) {
                return@drawBehind
            }
            drawRect(
                brush = Brush.horizontalGradient(
                    0f to Color.Transparent,
                    0.15f to tint.copy(alpha = 0.3f),
                    0.85f to tint.copy(alpha = 0.3f),
                    1f to Color.Transparent,
                ),
                alpha = alpha,
            )
            drawRect(
                brush = Brush.verticalGradient(
                    0f to Color.Transparent,
                    0.3f to Color.Black,
                    0.7f to Color.Black,
                    1f to Color.Transparent,
                ),
                blendMode = BlendMode.DstIn,
            )
        }
}

private object BelowAnchorPositionProvider : PopupPositionProvider {
    override fun calculatePosition(
        anchorBounds: IntRect,
        windowSize: IntSize,
        layoutDirection: LayoutDirection,
        popupContentSize: IntSize,
    ): IntOffset {
        return IntOffset(
            x = anchorBounds.left.coerceAtMost(windowSize.width - popupContentSize.width).coerceAtLeast(0),
            y = anchorBounds.bottom,
        )
    }
}
