package de.darkatra.bfme2.persistence

import de.darkatra.bfme2.LOGGER
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import java.util.logging.Level
import kotlin.time.Duration
import kotlin.time.Duration.Companion.milliseconds

class PersistentStateWriter(
    private val scope: CoroutineScope = CoroutineScope(SupervisorJob() + Dispatchers.IO),
    private val saveDelay: Duration = DEFAULT_SAVE_DELAY,
    private val write: (PersistentState) -> Unit = PersistenceService::savePersistentState
) {

    private val pendingLock = Any()
    private val writeLock = Any()
    private var pending: PersistentState? = null
    private var scheduledWrite: Job? = null

    fun save(persistentState: PersistentState) {
        synchronized(pendingLock) {
            pending = persistentState
            scheduledWrite?.cancel()
            scheduledWrite = scope.launch {
                delay(saveDelay)
                flush()
            }
        }
    }

    // also called from the shutdown hook: waits for a write in progress so that the file is never left half written
    fun flush() {
        synchronized(writeLock) {
            val persistentState = synchronized(pendingLock) {
                pending.also { pending = null }
            } ?: return
            try {
                write(persistentState)
            } catch (e: Exception) {
                LOGGER.log(Level.WARNING, "Could not save patcher state. Message: ${e.message}", e)
            }
        }
    }

    companion object {
        val DEFAULT_SAVE_DELAY = 500.milliseconds
    }
}
