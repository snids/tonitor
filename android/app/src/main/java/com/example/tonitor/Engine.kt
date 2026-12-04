// Engine.kt
// Starts and stops the synth, keeps its state in a file, and runs the slow calls on a thread of their own.
package com.example.tonitor

import android.content.Context
import android.os.Handler
import android.os.Looper
import android.util.Log
import java.io.File
import java.util.concurrent.Executors
import java.util.concurrent.ScheduledFuture
import java.util.concurrent.TimeUnit

object Engine {
    private const val TAG = "Tonitor"
    private const val STATE_FILE = "state.bin"

    // One thread for every call that can take a while (new sounds, engines, the state), in the order they were asked.
    private val control = Executors.newSingleThreadScheduledExecutor { r -> Thread(r, "tonitor-control") }
    private val main = Handler(Looper.getMainLooper())
    private var ticker: ScheduledFuture<*>? = null

    // Who needs the sound: the screen, and the MIDI service while another app is connected to it.
    private var users = 0
    private var loaded = false

    // Runs on the control thread.
    fun post(task: () -> Unit) {
        control.execute {
            try {
                task()
            } catch (e: Throwable) {
                Log.e(TAG, "control task failed", e)
            }
        }
    }

    // Runs on the control thread, then hands its result to the UI thread.
    fun <T> post(task: () -> T, then: (T) -> Unit) {
        post {
            val result = task()
            main.post { then(result) }
        }
    }

    // A user needs the sound: start it (the first time, with the state left last time).
    @Synchronized
    fun acquire(context: Context) {
        users++
        if (users > 1) {
            return
        }
        val dir = context.applicationContext.filesDir
        Eq.load(context)
        post {
            TonitorBridge.start()
            if (!loaded) {
                loaded = true
                val f = File(dir, STATE_FILE)
                if (f.exists()) {
                    val ok = TonitorBridge.loadState(f.readBytes())
                    Log.i(TAG, if (ok) "state loaded" else "state file not usable: starting fresh")
                }
            }
        }
        // PERF FX glides in and out on these ticks.
        ticker = control.scheduleWithFixedDelay({ TonitorBridge.tick() }, 10, 10, TimeUnit.MILLISECONDS)
    }

    // A user is done: save, and stop the sound when nobody needs it.
    @Synchronized
    fun release(context: Context) {
        if (users == 0) {
            return
        }
        users--
        save(context)
        if (users == 0) {
            ticker?.cancel(false)
            ticker = null
            post { TonitorBridge.stop() }
        }
    }

    fun save(context: Context) {
        val dir = context.applicationContext.filesDir
        post {
            val data = TonitorBridge.saveState() ?: return@post
            val tmp = File(dir, "$STATE_FILE.tmp")
            tmp.writeBytes(data)
            tmp.renameTo(File(dir, STATE_FILE))
        }
    }
}

// The master EQ's gains, kept in the app's preferences (the synth's state file holds only what the FM-1 has).
object Eq {
    private const val PREFS = "eq"
    val gains = IntArray(TonitorBridge.EQ_BANDS)   // half decibels

    fun load(context: Context) {
        val p = context.applicationContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
        for (b in gains.indices) {
            gains[b] = p.getInt("band$b", 0)
            TonitorBridge.setEq(b, gains[b])
        }
    }

    fun set(context: Context, band: Int, halfDb: Int) {
        gains[band] = halfDb
        TonitorBridge.setEq(band, halfDb)
        context.applicationContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putInt("band$band", halfDb).apply()
    }
}
