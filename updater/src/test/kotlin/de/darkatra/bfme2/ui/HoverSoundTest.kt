package de.darkatra.bfme2.ui

import kotlin.test.Test
import kotlin.test.assertEquals

class HoverSoundTest {

    @Test
    fun shouldKeepFullVolumeAtZeroDecibels() {
        assertEquals(0f, volumeToDecibels(1f))
    }

    @Test
    fun shouldScaleTheAmplitudeLinearly() {
        assertEquals(-20f, volumeToDecibels(0.1f), absoluteTolerance = 0.001f)
        assertEquals(-6.0206f, volumeToDecibels(0.5f), absoluteTolerance = 0.001f)
    }
}
