package de.darkatra.bfme2.ui

import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.compositionLocalOf
import de.darkatra.bfme2.LOGGER
import de.darkatra.bfme2.updater.generated.resources.Res
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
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

// the game plays up to 5 instances of this sound at once
private const val HOVER_SOUND_VOICES = 5

internal val LocalSoundVolume = compositionLocalOf { 1f }

internal object HoverSound {

    private val mutex = Mutex()
    private var clips: List<Clip>? = null
    private var nextClip = 0
    private var unavailable = false

    suspend fun play(volume: Float) = withContext(Dispatchers.IO) {
        if (volume <= 0f) {
            return@withContext
        }
        val clip = mutex.withLock {
            val clips = clips ?: load() ?: return@withLock null
            val clip = clips.firstOrNull { !it.isRunning } ?: clips[nextClip]
            nextClip = (clips.indexOf(clip) + 1) % clips.size
            clip
        } ?: return@withContext
        clip.stop()
        clip.setVolume(volume)
        clip.framePosition = 0
        clip.start()
    }

    private suspend fun load(): List<Clip>? {
        if (unavailable) {
            return null
        }
        return try {
            val bytes = Res.readBytes(HOVER_SOUND_PATH)
            withContext(Dispatchers.IO) {
                AudioSystem.getAudioInputStream(ByteArrayInputStream(bytes)).use { stream ->
                    val data = stream.readAllBytes()
                    scale16BitPcm(data, HOVER_SOUND_VOLUME)
                    List(HOVER_SOUND_VOICES) {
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
            LOGGER.log(Level.WARNING, "Could not load the hover sound: ${e.message}", e)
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
