package de.darkatra.bfme2.persistence

import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.advanceTimeBy
import kotlinx.coroutines.test.advanceUntilIdle
import kotlinx.coroutines.test.runTest
import org.assertj.core.api.Assertions.assertThat
import org.junit.jupiter.api.Test
import kotlin.time.Duration.Companion.milliseconds

@OptIn(ExperimentalCoroutinesApi::class)
internal class PersistentStateWriterTest {

    @Test
    fun `should write only the latest state once the changes stop`() = runTest {

        val written = mutableListOf<PersistentState>()
        val writer = PersistentStateWriter(this, 500.milliseconds) { written += it }

        writer.save(PersistentState(soundVolume = 0.1f))
        advanceTimeBy(300.milliseconds)
        writer.save(PersistentState(soundVolume = 0.2f))
        advanceTimeBy(300.milliseconds)
        writer.save(PersistentState(soundVolume = 0.3f))
        advanceTimeBy(499.milliseconds)

        assertThat(written).isEmpty()

        advanceUntilIdle()

        assertThat(written).containsExactly(PersistentState(soundVolume = 0.3f))
    }

    @Test
    fun `should write the pending state on flush and not again afterwards`() = runTest {

        val written = mutableListOf<PersistentState>()
        val writer = PersistentStateWriter(this, 500.milliseconds) { written += it }

        writer.save(PersistentState(timerEnabled = true))
        writer.flush()

        assertThat(written).containsExactly(PersistentState(timerEnabled = true))

        advanceUntilIdle()
        writer.flush()

        assertThat(written).containsExactly(PersistentState(timerEnabled = true))
    }

    @Test
    fun `should keep writing after a failed write`() = runTest {

        val written = mutableListOf<PersistentState>()
        var failNext = true
        val writer = PersistentStateWriter(this, 500.milliseconds) {
            if (failNext) {
                failNext = false
                throw IllegalStateException("disk full")
            }
            written += it
        }

        writer.save(PersistentState(timerEnabled = true))
        advanceUntilIdle()
        writer.save(PersistentState(modEnabled = false))
        advanceUntilIdle()

        assertThat(written).containsExactly(PersistentState(modEnabled = false))
    }
}
