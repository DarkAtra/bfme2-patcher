package de.darkatra.bfme2.ui

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.size
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.drawscope.rotate
import androidx.compose.ui.graphics.drawscope.scale
import androidx.compose.ui.graphics.drawscope.translate
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.unit.dp
import de.darkatra.bfme2.updater.generated.resources.Res
import de.darkatra.bfme2.updater.generated.resources.spinner
import org.jetbrains.compose.resources.imageResource
import kotlin.math.min

@Composable
fun Spinner(
    tint: Color,
    modifier: Modifier = Modifier,
    spinning: Boolean = true,
) {

    val image = imageResource(Res.drawable.spinner)
    val colorFilter = ColorFilter.tint(lerp(Color.White, tint.copy(alpha = 1f), 0.3f), BlendMode.Modulate)
    val transition = rememberInfiniteTransition()
    val rotation by transition.animateFloat(
        initialValue = 0f,
        targetValue = 360f,
        animationSpec = infiniteRepeatable(
            animation = tween(durationMillis = 2_400, easing = LinearEasing),
        ),
    )

    // the texture is not square: an Image would round its fitted offset to whole pixels and move the star off the pivot
    Canvas(modifier = modifier.size(20.dp)) {
        val imageScale = min(size.width / image.width, size.height / image.height)
        rotate(degrees = if (spinning) rotation else 0f) {
            translate(
                left = (size.width - image.width * imageScale) / 2,
                top = (size.height - image.height * imageScale) / 2,
            ) {
                scale(scale = imageScale, pivot = Offset.Zero) {
                    drawImage(image = image, colorFilter = colorFilter)
                }
            }
        }
    }
}
