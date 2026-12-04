package de.darkatra.bfme2.ui

import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.ExitTransition
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.TransformOrigin
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.layout.ContentScale
import kotlinx.coroutines.delay
import org.jetbrains.compose.resources.DrawableResource
import org.jetbrains.compose.resources.painterResource
import kotlin.random.Random
import kotlin.time.Duration

private const val BACKGROUND_ZOOM = 1.08f

private val zoomOrigins = listOf(
    TransformOrigin(0.3f, 0.4f),
    TransformOrigin(0.7f, 0.6f),
    TransformOrigin(0.6f, 0.3f),
    TransformOrigin(0.4f, 0.7f),
)

data class BackgroundImage(
    val image: DrawableResource,
    val accentColor: Color,
)

@Composable
fun FadingBackground(
    images: Array<BackgroundImage>,
    transitionDelay: Duration,
    transitionDuration: Duration,
    randomizeStartingImage: Boolean = true,
    content: @Composable BoxScope.(Color) -> Unit
) {

    require(images.isNotEmpty()) {
        "images must not be empty"
    }

    val [currentImage, setCurrentImage] = remember {
        mutableStateOf(
            when (randomizeStartingImage) {
                true -> Random.nextInt(images.size)
                false -> 0
            }
        )
    }
    val [targetImage, targetAccentColor] = images[currentImage]
    val accentColor by animateColorAsState(
        targetValue = targetAccentColor,
        animationSpec = tween(
            durationMillis = transitionDuration.inWholeMilliseconds.toInt()
        ),
    )

    // the window is transparent: the outgoing image stays opaque below the incoming one, and black covers frames without an image
    Box(modifier = Modifier.fillMaxSize().background(Color.Black)) {
        AnimatedContent(
            targetState = targetImage,
            transitionSpec = {
                fadeIn(
                    animationSpec = tween(
                        durationMillis = transitionDuration.inWholeMilliseconds.toInt()
                    )
                ) togetherWith ExitTransition.KeepUntilTransitionsFinished
            },
        ) { image ->
            val zoom = remember { Animatable(1f) }

            LaunchedEffect(Unit) {
                zoom.animateTo(
                    targetValue = BACKGROUND_ZOOM,
                    animationSpec = tween(
                        durationMillis = (transitionDelay + transitionDuration * 2).inWholeMilliseconds.toInt(),
                        easing = LinearEasing,
                    ),
                )
            }

            Image(
                painter = painterResource(image),
                contentDescription = null,
                contentScale = ContentScale.Crop,
                modifier = Modifier
                    .fillMaxSize()
                    .graphicsLayer {
                        scaleX = zoom.value
                        scaleY = zoom.value
                        transformOrigin = zoomOrigins[images.indexOfFirst { it.image == image }.coerceAtLeast(0) % zoomOrigins.size]
                    }
            )
        }
    }

    Box(modifier = Modifier.fillMaxSize()) {
        content(accentColor)
    }

    LaunchedEffect(currentImage) {
        delay(transitionDelay)
        setCurrentImage((currentImage + 1) % images.size)
    }
}
