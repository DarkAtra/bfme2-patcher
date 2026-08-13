package de.darkatra.bfme2.ui

import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.shadow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.DpSize
import androidx.compose.ui.unit.dp

data class WindowFrame(
    val margin: Dp,
    val cornerRadius: Dp,
)

val LocalWindowFrame = staticCompositionLocalOf { WindowFrame(margin = 0.dp, cornerRadius = 0.dp) }

private val roundedWindowFrame = WindowFrame(margin = 32.dp, cornerRadius = 10.dp)
private val roundedWindowElevation = 20.dp

fun roundedWindowSize(contentSize: DpSize): DpSize {
    return DpSize(
        width = contentSize.width + roundedWindowFrame.margin * 2,
        height = contentSize.height + roundedWindowFrame.margin * 2,
    )
}

// the window itself is transparent, the margin around the content leaves room for the shadow
@Composable
fun RoundedWindowFrame(content: @Composable () -> Unit) {

    val shape = RoundedCornerShape(roundedWindowFrame.cornerRadius)

    CompositionLocalProvider(LocalWindowFrame provides roundedWindowFrame) {
        Box(
            modifier = Modifier
                .fillMaxSize()
                .padding(roundedWindowFrame.margin)
                .shadow(elevation = roundedWindowElevation, shape = shape)
                .clip(shape),
        ) {
            content()
        }
    }
}
