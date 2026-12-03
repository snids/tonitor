// MidiMonitor.kt
// What MIDI has arrived, for the screen: the last message, and when each channel last played a note.
package com.example.tonitor

import android.os.SystemClock

object MidiMonitor {
    @Volatile
    var last: String = "nothing yet"
        private set

    // Per channel 0-15: when a note last arrived (ms, uptime). Written on the MIDI threads, read by the screen.
    private val noteAt = LongArray(16)

    // Passes the message on to the synth, and notes it.
    fun receive(source: String, status: Int, data1: Int, data2: Int) {
        TonitorBridge.midi(status, data1, data2)
        val ch = (status and 0x0F) + 1
        last = when (status and 0xF0) {
            0x90 -> if (data2 > 0) "ch $ch note $data1" else "ch $ch note off"
            0x80 -> "ch $ch note off"
            0xB0 -> "ch $ch CC $data1 = $data2"
            0xE0 -> "ch $ch pitch bend"
            else -> "ch $ch"
        } + " ($source)"
        if ((status and 0xF0) == 0x90 && data2 > 0) {
            noteAt[status and 0x0F] = SystemClock.uptimeMillis()
        }
    }

    // A note arrived on channel (1-16) in the last 150 ms.
    fun recent(channel: Int): Boolean =
        channel in 1..16 && SystemClock.uptimeMillis() - noteAt[channel - 1] < 150
}
