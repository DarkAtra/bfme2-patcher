package de.darkatra.bfme2.ui

import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import de.darkatra.bfme2.LOGGER
import de.darkatra.bfme2.updater.generated.resources.Res
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import java.io.ByteArrayInputStream
import java.util.logging.Level
import javax.sound.sampled.AudioSystem
import javax.sound.sampled.Clip
import javax.sound.sampled.FloatControl
import kotlin.math.log10
import kotlin.math.roundToInt

private const val HOVER_SOUND_PATH = "files/hover.wav"
private const val HOVER_SOUND_VOLUME = 0.05f
private const val CLICK_SOUND_PATH = "files/click.wav"

// the game plays the click (Gui_ShellMapSelect) at volume 50 and the hover (Gui_ShellMapMouseOver) at 15
private const val CLICK_SOUND_VOLUME = HOVER_SOUND_VOLUME * 50f / 15f

// the game plays up to 5 instances of the hover sound and 2 of the click sound at once
private const val HOVER_SOUND_VOICES = 5
private const val CLICK_SOUND_VOICES = 2

internal val LocalSoundVolume = compositionLocalOf { 1f }

internal val HoverSound = UiSound(HOVER_SOUND_PATH, HOVER_SOUND_VOLUME, HOVER_SOUND_VOICES)
internal val ClickSound = UiSound(CLICK_SOUND_PATH, CLICK_SOUND_VOLUME, CLICK_SOUND_VOICES)

internal class UiSound(
    private val path: String,
    private val sampleVolume: Float,
    private val voices: Int,
) {

    private val mutex = Mutex()
    private var clips: List<Clip>? = null
    private var nextClip = 0
    private var unavailable = false

    suspend fun play(volume: Float) = withContext(Dispatchers.IO) {
        if (volume <= 0f) {
            return@withContext
        }
        mutex.withLock {
            val clips = clips ?: load() ?: return@withLock
            val clip = clips.firstOrNull { !it.isRunning } ?: clips[nextClip]
            nextClip = (clips.indexOf(clip) + 1) % clips.size
            clip.stop()
            clip.setVolume(volume)
            clip.framePosition = 0
            clip.start()
        }
    }

    private suspend fun load(): List<Clip>? {
        if (unavailable) {
            return null
        }
        return try {
            val bytes = Res.readBytes(path)
            withContext(Dispatchers.IO) {
                AudioSystem.getAudioInputStream(ByteArrayInputStream(bytes)).use { stream ->
                    val data = stream.readAllBytes()
                    scale16BitPcm(data, sampleVolume)
                    List(voices) {
                        AudioSystem.getClip().apply {
                            open(stream.format, data, 0, data.size)
                        }
                    }
                }
            }.also {
                clips = it
            }
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            unavailable = true
            LOGGER.log(Level.WARNING, "Could not load the sound '$path': ${e.message}", e)
            null
        }
    }

    // closing a playing clip blocks for seconds, so the clips are not reopened with rescaled samples
    private fun Clip.setVolume(volume: Float) {
        if (!isControlSupported(FloatControl.Type.MASTER_GAIN)) {
            return
        }
        val gain = getControl(FloatControl.Type.MASTER_GAIN) as FloatControl
        gain.value = volumeToDecibels(volume).coerceIn(gain.minimum, gain.maximum)
    }
}

@Composable
internal fun HoverSoundEffect(hovered: Boolean) {
    val volume = LocalSoundVolume.current
    LaunchedEffect(hovered) {
        if (hovered) {
            HoverSound.play(volume)
        }
    }
}

@Composable
internal fun rememberClickSound(): () -> Unit {
    val volume = LocalSoundVolume.current
    val scope = rememberCoroutineScope()
    return remember(volume, scope) {
        {
            scope.launch {
                ClickSound.play(volume)
            }
        }
    }
}

internal fun volumeToDecibels(volume: Float): Float {
    return 20f * log10(volume)
}

internal fun scale16BitPcm(data: ByteArray, volume: Float) {
    for (index in 0 until data.size - 1 step 2) {
        val sample = (data[index].toInt() and 0xff) or (data[index + 1].toInt() shl 8)
        val scaled = (sample * volume).roundToInt().coerceIn(Short.MIN_VALUE.toInt(), Short.MAX_VALUE.toInt())
        data[index] = scaled.toByte()
        data[index + 1] = (scaled shr 8).toByte()
    }
}
