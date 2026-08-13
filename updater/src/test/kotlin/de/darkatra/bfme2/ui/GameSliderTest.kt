package de.darkatra.bfme2.ui

import kotlin.test.Test
import kotlin.test.assertEquals

class GameSliderTest {

    @Test
    fun shouldMapTheTrackEndsToTheValueRange() {
        assertEquals(0f, sliderValueAt(x = 10f, width = 120f, thumbRadius = 10f, steps = 10))
        assertEquals(1f, sliderValueAt(x = 110f, width = 120f, thumbRadius = 10f, steps = 10))
    }

    @Test
    fun shouldClampPositionsOutsideTheTrack() {
        assertEquals(0f, sliderValueAt(x = -50f, width = 120f, thumbRadius = 10f, steps = 10))
        assertEquals(1f, sliderValueAt(x = 500f, width = 120f, thumbRadius = 10f, steps = 10))
    }

    @Test
    fun shouldSnapToTheNearestStep() {
        assertEquals(0.3f, sliderValueAt(x = 44f, width = 120f, thumbRadius = 10f, steps = 10))
        assertEquals(0.4f, sliderValueAt(x = 46f, width = 120f, thumbRadius = 10f, steps = 10))
    }

    @Test
    fun shouldReturnZeroWithoutRoomToSlide() {
        assertEquals(0f, sliderValueAt(x = 10f, width = 20f, thumbRadius = 10f, steps = 10))
    }
}
