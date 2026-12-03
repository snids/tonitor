// MidiSynthService.kt
// The synth as a MIDI device other apps (MidiSeq) can play. Each strip listens on its own channel (1-8 at first).
package com.example.tonitor

import android.media.midi.MidiDeviceService
import android.media.midi.MidiReceiver

class MidiSynthService : MidiDeviceService() {

    private val receiver = object : MidiReceiver() {
        private val parser = MidiParser { status, data1, data2 -> MidiMonitor.receive("app", status, data1, data2) }

        override fun onSend(msg: ByteArray, offset: Int, count: Int, timestamp: Long) {
            parser.feedAll(msg, offset, count)
        }
    }

    override fun onCreate() {
        super.onCreate()
        Engine.acquire(this)
    }

    override fun onDestroy() {
        TonitorBridge.allNotesOff()
        Engine.release(this)
        super.onDestroy()
    }

    override fun onGetInputPortReceivers(): Array<MidiReceiver> = arrayOf(receiver)
}
