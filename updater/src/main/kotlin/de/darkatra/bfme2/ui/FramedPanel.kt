package de.darkatra.bfme2.ui

import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawWithCache
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.ImageShader
import androidx.compose.ui.graphics.ShaderBrush
import androidx.compose.ui.graphics.TileMode
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.clipRect
import androidx.compose.ui.text.TextLayoutResult
import androidx.compose.ui.text.TextMeasurer
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Constraints
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.dp
import de.darkatra.bfme2.updater.generated.resources.Res
import de.darkatra.bfme2.updater.generated.resources.frame_background
import de.darkatra.bfme2.updater.generated.resources.frame_bottom
import de.darkatra.bfme2.updater.generated.resources.frame_left
import de.darkatra.bfme2.updater.generated.resources.frame_right
import de.darkatra.bfme2.updater.generated.resources.frame_top
import org.jetbrains.compose.resources.imageResource
import kotlin.math.ceil
import kotlin.math.roundToInt

private const val FRAME_PIXEL_SCALE = 1.4f

private const val SIDE_OFFSET_PX = 6
private const val BACKGROUND_INSET_LEFT_PX = 31
private const val BACKGROUND_INSET_TOP_PX = 35
private const val BACKGROUND_INSET_BOTTOM_PX = 28
private const val PLAQUE_CENTER_Y_PX = 36
private const val PLAQUE_TEXT_PADDING_PX = 28

// the dark interior of the plaque reaches this far into the fixed plaque ends
private const val PLAQUE_END_INTERIOR_PX = 24

private enum class SliceMode {
    FIXED,
    TILED,
    STRETCHED,
}

private class Slice(
    val start: Int,
    val end: Int,
    val mode: SliceMode,
    val alignEnd: Boolean = false,
) {
    val size: Int get() = end - start
}

private val topSlices = listOf(
    Slice(0, 60, SliceMode.FIXED),
    Slice(60, 318, SliceMode.TILED),
    Slice(318, 380, SliceMode.FIXED),
    Slice(380, 610, SliceMode.STRETCHED),
    Slice(610, 672, SliceMode.FIXED),
    Slice(672, 928, SliceMode.TILED, alignEnd = true),
    Slice(928, 988, SliceMode.FIXED),
)

private val bottomSlices = listOf(
    Slice(0, 58, SliceMode.FIXED),
    Slice(58, 930, SliceMode.TILED),
    Slice(930, 988, SliceMode.FIXED),
)

private val framedPanelContentPadding = PaddingValues(
    start = 40.dp,
    top = 52.dp,
    end = 40.dp,
    bottom = 40.dp,
)

private class FrameTextures(
    val top: ImageBitmap,
    val bottom: ImageBitmap,
    val left: ImageBitmap,
    val right: ImageBitmap,
    val background: ImageBitmap,
)

@Composable
fun FramedPanel(
    tint: Color,
    modifier: Modifier = Modifier,
    title: String? = null,
    content: @Composable ColumnScope.() -> Unit,
) {

    val textures = FrameTextures(
        top = imageResource(Res.drawable.frame_top),
        bottom = imageResource(Res.drawable.frame_bottom),
        left = imageResource(Res.drawable.frame_left),
        right = imageResource(Res.drawable.frame_right),
        background = imageResource(Res.drawable.frame_background),
    )

    Column(
        modifier = modifier
            .frame(
                textures = textures,
                tint = tint,
                title = title,
                titleStyle = panelTitleTextStyle(tint),
                textMeasurer = rememberTextMeasurer(),
            )
            .padding(framedPanelContentPadding),
        content = content,
    )
}

private fun Modifier.frame(
    textures: FrameTextures,
    tint: Color,
    title: String?,
    titleStyle: TextStyle,
    textMeasurer: TextMeasurer,
): Modifier {
    return drawWithCache {

        val scale = density / FRAME_PIXEL_SCALE
        val colorFilter = ColorFilter.tint(tint, BlendMode.Modulate)
        val backgroundBrush = ShaderBrush(ImageShader(textures.background, TileMode.Repeated, TileMode.Repeated))

        val fixedTopWidth = topSlices.filter { it.mode == SliceMode.FIXED }.sumOf { it.size } * scale
        val titlePadding = PLAQUE_TEXT_PADDING_PX * scale
        val titleLayout = title?.let {
            textMeasurer.measure(
                text = it.uppercase(),
                style = titleStyle,
                overflow = TextOverflow.Ellipsis,
                maxLines = 1,
                constraints = Constraints(
                    maxWidth = (size.width - fixedTopWidth - 2 * titlePadding).roundToInt().coerceAtLeast(0)
                ),
            )
        }
        val plaqueBodyWidth = when (titleLayout) {
            null -> 0f
            else -> (titleLayout.size.width + 2 * titlePadding - 2 * PLAQUE_END_INTERIOR_PX * scale).coerceAtLeast(0f)
        }

        onDrawBehind {
            val topHeight = textures.top.height * scale
            val bottomHeight = textures.bottom.height * scale

            drawRect(
                brush = backgroundBrush,
                topLeft = Offset(BACKGROUND_INSET_LEFT_PX * scale, BACKGROUND_INSET_TOP_PX * scale),
                size = Size(
                    width = size.width - 2 * BACKGROUND_INSET_LEFT_PX * scale,
                    height = size.height - (BACKGROUND_INSET_TOP_PX + BACKGROUND_INSET_BOTTOM_PX) * scale,
                ),
                colorFilter = colorFilter,
            )

            drawVerticallyTiled(
                image = textures.left,
                left = SIDE_OFFSET_PX * scale,
                top = topHeight,
                bottom = size.height - bottomHeight,
                scale = scale,
                colorFilter = colorFilter,
            )
            drawVerticallyTiled(
                image = textures.right,
                left = size.width - (textures.right.width + SIDE_OFFSET_PX) * scale,
                top = topHeight,
                bottom = size.height - bottomHeight,
                scale = scale,
                colorFilter = colorFilter,
            )

            drawHorizontalSlices(
                image = textures.bottom,
                slices = bottomSlices,
                top = size.height - bottomHeight,
                scale = scale,
                stretchedWidth = 0f,
                colorFilter = colorFilter,
            )
            drawHorizontalSlices(
                image = textures.top,
                slices = topSlices,
                top = 0f,
                scale = scale,
                stretchedWidth = plaqueBodyWidth,
                colorFilter = colorFilter,
            )

            if (titleLayout != null) {
                drawTitle(titleLayout, centerY = PLAQUE_CENTER_Y_PX * scale)
            }
        }
    }
}

private fun DrawScope.drawTitle(titleLayout: TextLayoutResult, centerY: Float) {
    drawText(
        textLayoutResult = titleLayout,
        topLeft = Offset(
            x = (size.width - titleLayout.size.width) / 2,
            y = centerY - titleLayout.size.height / 2,
        ),
    )
}

private fun DrawScope.drawHorizontalSlices(
    image: ImageBitmap,
    slices: List<Slice>,
    top: Float,
    scale: Float,
    stretchedWidth: Float,
    colorFilter: ColorFilter,
) {

    val fixedWidth = slices.filter { it.mode == SliceMode.FIXED }.sumOf { it.size } * scale
    val stretchedCount = slices.count { it.mode == SliceMode.STRETCHED }
    val tiledCount = slices.count { it.mode == SliceMode.TILED }
    val tiledWidth = when (tiledCount) {
        0 -> 0f
        else -> ((size.width - fixedWidth - stretchedCount * stretchedWidth) / tiledCount).coerceAtLeast(0f)
    }
    val height = (image.height * scale).roundToInt()
    val dstTop = top.roundToInt()

    var x = 0f
    slices.forEach { slice ->
        val width = when (slice.mode) {
            SliceMode.FIXED -> slice.size * scale
            SliceMode.TILED -> tiledWidth
            SliceMode.STRETCHED -> stretchedWidth
        }
        val dstLeft = x.roundToInt()
        val dstRight = (x + width).roundToInt()

        when (slice.mode) {
            SliceMode.TILED -> {
                val tileWidth = slice.size * scale
                val tileCount = ceil(width / tileWidth).toInt()
                val firstTileLeft = when (slice.alignEnd) {
                    true -> x + width - tileCount * tileWidth
                    false -> x
                }
                clipRect(left = dstLeft.toFloat(), top = top, right = dstRight.toFloat(), bottom = top + height) {
                    repeat(tileCount) { index ->
                        val tileLeft = (firstTileLeft + index * tileWidth).roundToInt()
                        val tileRight = (firstTileLeft + (index + 1) * tileWidth).roundToInt()
                        drawSlice(image, slice, IntOffset(tileLeft, dstTop), IntSize(tileRight - tileLeft, height), colorFilter)
                    }
                }
            }

            else -> drawSlice(image, slice, IntOffset(dstLeft, dstTop), IntSize(dstRight - dstLeft, height), colorFilter)
        }
        x += width
    }
}

private fun DrawScope.drawSlice(
    image: ImageBitmap,
    slice: Slice,
    dstOffset: IntOffset,
    dstSize: IntSize,
    colorFilter: ColorFilter,
) {
    if (dstSize.width <= 0 || dstSize.height <= 0) {
        return
    }
    drawImage(
        image = image,
        srcOffset = IntOffset(slice.start, 0),
        srcSize = IntSize(slice.size, image.height),
        dstOffset = dstOffset,
        dstSize = dstSize,
        colorFilter = colorFilter,
        filterQuality = FilterQuality.Medium,
    )
}

private fun DrawScope.drawVerticallyTiled(
    image: ImageBitmap,
    left: Float,
    top: Float,
    bottom: Float,
    scale: Float,
    colorFilter: ColorFilter,
) {

    if (bottom <= top) {
        return
    }

    val width = (image.width * scale).roundToInt()
    val tileHeight = image.height * scale
    val dstLeft = left.roundToInt()

    clipRect(left = left, top = top, right = left + width, bottom = bottom) {
        var y = top
        while (y < bottom) {
            val tileTop = y.roundToInt()
            val tileBottom = (y + tileHeight).roundToInt()
            drawImage(
                image = image,
                dstOffset = IntOffset(dstLeft, tileTop),
                dstSize = IntSize(width, tileBottom - tileTop),
                colorFilter = colorFilter,
                filterQuality = FilterQuality.Medium,
            )
            y += tileHeight
        }
    }
}
