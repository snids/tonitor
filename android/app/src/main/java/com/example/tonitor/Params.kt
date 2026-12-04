// Params.kt
// The parameters' ranges and names (read once from the synth), how values are shown, and a strip's state as read
// from the synth.
package com.example.tonitor

import kotlin.math.abs

object Params {
    private val stripRange = Array(TonitorBridge.P_COUNT) { TonitorBridge.paramRange(it, false) }
    private val masterRange = Array(TonitorBridge.M_COUNT) { TonitorBridge.paramRange(it, true) }
    val stripName = Array(TonitorBridge.P_COUNT) { TonitorBridge.paramName(it, false) }
    val masterName = Array(TonitorBridge.M_COUNT) { TonitorBridge.paramName(it, true) }

    fun min(p: Int) = stripRange[p][0]
    fun max(p: Int) = stripRange[p][1]
    fun def(p: Int) = stripRange[p][2]
    fun masterMin(p: Int) = masterRange[p][0]
    fun masterMax(p: Int) = masterRange[p][1]
    fun masterDef(p: Int) = masterRange[p][2]

    // Centred parameters (filter, macros, pan ...): their fader fills from the middle.
    fun bipolar(p: Int) = min(p) < 0 && min(p) == -max(p)

    // The names of an enumerated parameter's values (LFO shape, mode, mod source, path).
    fun choices(p: Int): List<String> = (min(p)..max(p)).map { TonitorBridge.valueName(p, it) ?: "$it" }

    // A value as the screen shows it.
    fun format(p: Int, v: Int): String = when (p) {
        TonitorBridge.P_LEVEL -> if (v == 0) "OFF" else "%+.1f dB".format((v - 20) * 1.5)
        TonitorBridge.P_PAN -> if (v == 0) "C" else if (v < 0) "L${-v}" else "R$v"
        TonitorBridge.P_FILTER -> if (v == 0) "OFF" else if (v < 0) "LP ${-v}" else "HP $v"
        TonitorBridge.P_GRAIN -> if (v == 0) "OFF" else if (v < 0) "DARK ${-v}" else "SCATTER $v"
        TonitorBridge.P_CRUSH -> if (v == 0) "OFF" else if (v < 0) "BITS ${-v}" else "RATE $v"
        TonitorBridge.P_DRIVE -> if (v == 0) "OFF" else "$v"
        else -> if (bipolar(p) && v > 0) "+$v" else "$v"
    }

    // Short labels under the faders; the full name shows while the fader is touched.
    private val SHORT = mapOf(
        "FILTER" to "FILT", "GRAINS" to "GRAN", "CRUSH" to "CRSH", "DRIVE" to "DRIV", "REVERB" to "REV",
        "DELAY" to "DLY", "LEVEL" to "LVL", "PAN" to "PAN", "LFO 1 RATE" to "L1 RT", "LFO 2 RATE" to "L2 RT",
        "ATTACK" to "A", "DECAY" to "D", "SUSTAIN" to "S", "RELEASE" to "R"
    )

    // Three letters at most, for the narrow faders on the strips: the fixed ones, else the name's first three letters.
    private val SHORT3 = mapOf(
        "FILTER" to "FLT", "GRAINS" to "GRN", "CRUSH" to "CRS", "DRIVE" to "DRV", "REVERB" to "REV", "DELAY" to "DLY",
        "LEVEL" to "LVL", "PAN" to "PAN", "RANDOMNESS" to "RND", "GATE RATE" to "GRT", "MOD DEPTH" to "MOD"
    )

    fun short3(name: String): String = SHORT3[name]
        ?: if (name.startsWith("MACRO ")) "M" + name.removePrefix("MACRO ").take(2)   // (before the names are read)
        else name.filter { it != ' ' }.take(3)

    fun abbreviate(name: String): String {
        SHORT[name]?.let { return it }
        if (name.length <= 5) return name
        val words = name.split(' ').filter { it.isNotEmpty() }
        return if (words.size >= 2) (words[0].take(3) + " " + words[1].take(2)).trim() else name.take(4)
    }
}

// A strip, as read from the synth (on the control thread).
data class StripModel(
    val strip: Int,
    val engine: Int,
    val kind: Int,
    val kinds: List<Pair<Int, String>>,
    val macroNames: List<String>,
    val values: IntArray
) {
    fun value(p: Int) = values[p]

    // The modulation slot that routes source to destination, or -1.
    fun slotFor(source: Int, dest: Int): Int =
        (0 until TonitorBridge.MOD_SLOTS).firstOrNull { s ->
            values[TonitorBridge.P_MODA_SRC + 3 * s + TonitorBridge.MOD_SRC] == source &&
                values[TonitorBridge.P_MODA_SRC + 3 * s + TonitorBridge.MOD_DST] == dest
        } ?: -1

    // The first slot not in use, or -1.
    fun freeSlot(): Int =
        (0 until TonitorBridge.MOD_SLOTS).firstOrNull { s ->
            values[TonitorBridge.P_MODA_SRC + 3 * s + TonitorBridge.MOD_SRC] == 0
        } ?: -1

    fun amount(slot: Int) = values[TonitorBridge.P_MODA_SRC + 3 * slot + TonitorBridge.MOD_AMT]

    // A destination's name: the macros by the sound's own names.
    fun destName(d: Int): String = if (d < 4) macroNames[d] else TonitorBridge.modDestName(strip, d)

    companion object {
        private val kindCache = HashMap<Int, List<Pair<Int, String>>>()

        // Reads strip i from the synth. Call on the control thread (Engine.post).
        fun read(i: Int): StripModel {
            val engine = TonitorBridge.engine(i)
            val kinds = synchronized(kindCache) { kindCache.getOrPut(engine) { TonitorBridge.kindsSorted(engine) } }
            return StripModel(
                strip = i,
                engine = engine,
                kind = TonitorBridge.kind(i),
                kinds = kinds,
                macroNames = (0 until 4).map { TonitorBridge.macroName(i, it) },
                values = IntArray(TonitorBridge.P_COUNT) { TonitorBridge.get(i, it) }
            )
        }
    }

    override fun equals(other: Any?): Boolean = other is StripModel && strip == other.strip && engine == other.engine &&
        kind == other.kind && macroNames == other.macroNames && values.contentEquals(other.values)

    override fun hashCode(): Int = values.contentHashCode() * 31 + strip
}

// The master's settings, as read from the synth.
class MasterModel(val values: IntArray) {
    companion object {
        fun read() = MasterModel(IntArray(TonitorBridge.M_COUNT) { TonitorBridge.masterGet(it) })
    }
}

fun signed(v: Int) = if (v > 0) "+$v" else if (v < 0) "−${abs(v)}" else "0"
