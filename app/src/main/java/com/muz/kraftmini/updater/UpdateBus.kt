package com.muz.kraftmini.updater

import android.os.Handler
import android.os.Looper
import java.util.concurrent.CopyOnWriteArraySet

object UpdateBus {
    private val mainHandler = Handler(Looper.getMainLooper())
    private val listeners = CopyOnWriteArraySet<(UpdateState) -> Unit>()

    @Volatile
    var currentState: UpdateState = UpdateState.Idle
        private set

    fun publish(state: UpdateState) {
        currentState = state
        mainHandler.post {
            for (listener in listeners) {
                listener(state)
            }
        }
    }

    fun subscribe(listener: (UpdateState) -> Unit) {
        listeners.add(listener)
        mainHandler.post { listener(currentState) }
    }

    fun unsubscribe(listener: (UpdateState) -> Unit) {
        listeners.remove(listener)
    }
}
