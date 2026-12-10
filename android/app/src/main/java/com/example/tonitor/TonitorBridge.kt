// TonitorBridge.kt
// The calls into the Tonitor core (native-lib.cpp, firmware/port/tonitor_core.h).
// Numbers here must match the enums in tonitor_core.h.
package com.example.tonitor

object TonitorBridge {
    const val STRIPS = 8
    const val ENGINES = 8
    const val RATE = 44100

    val ENGINE_NAMES = arrayOf("FM", "ANIMA", "CALIGULA", "RUSSOLO", "DRUID", "BAYAREA", "HIVE", "OBRADOR")

    // A strip's parameters (TN_P_* in tonitor_core.h).
    const val P_LEVEL = 0        // 0 off .. 23 (20 = 0 dB)
    const val P_PAN = 1          // -20 .. 20
    const val P_FILTER = 2       // -64 low-pass .. 0 off .. 64 high-pass
    const val P_GRAIN = 3        // -64 dark .. 0 off .. 64 scattered
    const val P_CRUSH = 4        // -64 fewer bits .. 0 off .. 64 lower rate
    const val P_DRIVE = 5        // 0 .. 100
    const val P_REVERB = 6       // send 0 .. 100
    const val P_DELAY = 7        // send 0 .. 100
    const val P_MACRO1 = 8       // macros 1-4: 8 .. 11, -64 .. 64 (0 = as drawn)
    const val P_ATTACK = 12      // envelope: 12 .. 15, 0 .. 100
    const val P_DECAY = 13
    const val P_SUSTAIN = 14
    const val P_RELEASE = 15
    const val P_ENV_OWN = 16     // 0 the sound's own envelope, 1 the strip's
    const val P_OCTAVE = 17      // -3 .. 3
    const val P_CHANNEL = 18     // MIDI channel 0 off, 1 .. 16, KEYS the keyboard under the strips
    const val P_PATH = 19        // 0 OPEN, 1 AMBIENT, 2 EXPERIMENTAL
    const val P_LFO1_SHAPE = 20  // LFO n (0, 1): shape, rate, mode, fade at P_LFO1_SHAPE + 4n + 0..3
    const val P_LFO2_SHAPE = 24
    const val LFO_SHAPE = 0
    const val LFO_RATE = 1
    const val LFO_MODE = 2
    const val LFO_FADE = 3
    const val P_MOD0 = 28        // mod slot n (0 .. MOD_SLOTS - 1): from, to, amount at P_MOD0 + 3n + 0..2
    const val MOD_SRC = 0
    const val MOD_DST = 1
    const val MOD_AMT = 2
    const val MOD_SLOTS = 70     // one for every square of the matrix (TN_MOD_SLOTS)
    const val MOD_SOURCES = 6    // OFF, LFO 1, LFO 2, VELOCITY, KEY, RANDOM
    const val MOD_DESTS = 14     // the 4 macros, FILTER, GRAINS, CRUSH, DRIVE, REVERB, DELAY, LEVEL, PAN, LFO 1 RATE, LFO 2 RATE
    const val P_MUTE = P_MOD0 + 3 * MOD_SLOTS   // 0 / 1: the strip silent (its level and sends to nothing)
    const val P_HOLD = P_MUTE + 1               // 0 / 1: notes let go keep sounding until HOLD is off
    const val P_COUNT = P_HOLD + 1

    // A strip's channel that is the keyboard under the strips, not MIDI (TN_KEYS).
    const val KEYS = 17

    // The master's (TN_M_*).
    const val M_REV_SIZE = 0
    const val M_REV_DECAY = 1
    const val M_REV_DAMP = 2
    const val M_REV_MIX = 3
    const val M_DLY_TIME = 4
    const val M_DLY_REPEATS = 5
    const val M_DLY_DAMP = 6
    const val M_DLY_MIX = 7
    const val M_PERF_MIX = 8
    const val M_PERF_ALL = 9
    const val M_PERF_TRACK = 10
    const val M_PERF_MASTER = 11
    const val M_VOLUME = 12
    const val M_COUNT = 13

    init {
        System.loadLibrary("tonitor")
    }

    // Life. start() is safe to call again; it opens the audio stream if it is closed.
    external fun start()
    external fun stop()
    external fun isRunning(): Boolean
    external fun deviceRate(): Int

    // MIDI in: one complete channel message. data2 is -1 for one-byte messages.
    external fun midi(status: Int, data1: Int, data2: Int)
    external fun allNotesOff()

    // The keyboard under the strips: a note to strip (the one chosen) if it is on KEYS, no other; velocity 0 lets go
    // on every strip on KEYS. Any thread.
    external fun keys(strip: Int, note: Int, velocity: Int)

    // The CC that sets a strip parameter on the strip's channel, -1 if none.
    external fun paramCc(param: Int): Int

    // Count the changes to a strip's settings (and the master's): when the count moves, read them again.
    external fun changes(strip: Int): Int
    external fun masterChanges(): Int

    // Sounds. newSound, setEngine and loadState take tens of milliseconds: call them off the UI thread.
    external fun engine(strip: Int): Int
    external fun setEngine(strip: Int, engine: Int)
    external fun kinds(engine: Int): Int
    external fun kindName(engine: Int, kind: Int): String
    external fun kindHidden(engine: Int, kind: Int): Boolean
    external fun kind(strip: Int): Int
    external fun newSound(strip: Int, kind: Int): Boolean
    external fun macroName(strip: Int, macro: Int): String
    external fun modRandom(strip: Int)

    // RST: the strip's settings to zero (macros, pan, effects, sends, envelope, matrix, LFOs); not its level, sound,
    // channel, octave, path or mute.
    external fun stripReset(strip: Int)

    // Parameters. paramRange returns [min, max, default].
    external fun paramRange(param: Int, master: Boolean): IntArray
    external fun paramName(param: Int, master: Boolean): String
    external fun valueName(param: Int, value: Int): String?
    external fun modDestName(strip: Int, value: Int): String
    external fun get(strip: Int, param: Int): Int
    external fun getAll(strip: Int): IntArray     // every parameter of the strip at once (P_COUNT)
    external fun set(strip: Int, param: Int, value: Int)
    external fun masterGet(param: Int): Int
    external fun masterSet(param: Int, value: Int)
    external fun perf(strip: Int, down: Boolean)
    external fun tick()

    // The master EQ at the end of the chain: band 0-7 (60 Hz .. 8 kHz), gain in half decibels -24 .. 24 (0 flat).
    const val EQ_BANDS = 8
    val EQ_BAND_NAMES = arrayOf("60", "125", "250", "500", "1k", "2k", "4k", "8k")
    external fun setEq(band: Int, halfDb: Int)

    // What to show. meter: 0 .. 32767. load: percent of real time.
    external fun meter(strip: Int): Int
    external fun load(): Int
    external fun loadPeak(): Int
    external fun voices(): Int

    // The whole state, for saving to a file.
    external fun saveState(): ByteArray?
    external fun loadState(data: ByteArray): Boolean

    // One strip as a patch (its sounds and settings, not its MIDI channel or mute). Loading takes tens of
    // milliseconds: call it off the UI thread.
    external fun stripPatchSave(strip: Int): ByteArray?
    external fun stripPatchLoad(strip: Int, data: ByteArray): Boolean

    // The kinds an engine offers, in alphabetical order (as the FM-1 steps through them), retired ones left out.
    fun kindsSorted(engine: Int): List<Pair<Int, String>> =
        (0 until kinds(engine))
            .filter { !kindHidden(engine, it) }
            .map { it to kindName(engine, it) }
            .sortedWith(compareBy({ it.second }, { it.first }))
}
