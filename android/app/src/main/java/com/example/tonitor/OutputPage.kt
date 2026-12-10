// OutputPage.kt
// Page 3: the monitor (audio, load, voices, the MIDI ports and what arrives on them), the CCs a strip answers to, and
// the master EQ, eight bands at
// the very end of the chain, after the master effects and the volume.
package com.example.tonitor

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Color
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.TextView

@SuppressLint("ViewConstructor")
class OutputPage(context: Context) : LinearLayout(context) {

    private val audio = context.text("", 16f, Color.WHITE)
    private val load = context.text("", 16f, Color.WHITE)
    private val voices = context.text("", 16f, Color.WHITE)
    private val ports = context.text("", 16f, Color.WHITE).apply { maxLines = 3 }
    private val lastMidi = context.text("", 16f, Color.WHITE).apply { maxLines = 2 }

    // A light per MIDI channel, lit while notes arrive on it.
    private val channelLights = List(16) { i ->
        context.text("${i + 1}", 14f, TEXT_DIM, bold = true).apply {
            gravity = Gravity.CENTER
            background = rounded(CONTROL, context.dp(4).toFloat())
        }
    }

    private val lit = BooleanArray(16)

    private val eqReadout = context.text("double-tap a band: flat", 14f, TEXT_DIM)
    private val bands = List(TonitorBridge.EQ_BANDS) { ParamFader(context, true, EQ_COLOUR) }

    init {
        orientation = HORIZONTAL
        addView(buildMonitor().weight(1.25f, marginDp = 4))
        addView(buildEq().weight(1.8f, marginDp = 4))
    }

    private fun buildMonitor(): LinearLayout {
        val box = context.panel("MONITOR")
        // One line each: the name at the left, the value beside it.
        fun line(name: String, value: TextView) {
            val row = LinearLayout(context).apply {
                orientation = HORIZONTAL
                setPadding(0, context.dp(4), 0, 0)
            }
            row.addView(context.text(name, 13f, TEXT_DIM), LayoutParams(context.dp(104), LayoutParams.WRAP_CONTENT))
            row.addView(value, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f))
            box.addView(row)
        }
        line("AUDIO", audio)
        line("LOAD", load)
        line("VOICE POOL", voices)
        line("MIDI PORTS", ports)
        line("LAST MIDI IN", lastMidi)
        box.addView(context.text("MIDI CHANNELS", 13f, TEXT_DIM).apply { setPadding(0, context.dp(10), 0, context.dp(4)) })
        for (r in 0 until 2) {
            val row = LinearLayout(context).apply { orientation = HORIZONTAL }
            for (c in 0 until 8) {
                row.addView(channelLights[r * 8 + c], LayoutParams(0, context.dp(32), 1f).apply {
                    setMargins(context.dp(2), context.dp(2), context.dp(2), context.dp(2))
                })
            }
            box.addView(row)
        }
        // How hard the keyboard under the strips plays (the app's setting, kept by KeyVelocity).
        val keyVelocity = ParamFader(context, false, Color.WHITE).apply {
            setup("KEYS VELOCITY", "KEYS VEL", 1, 127, KeyVelocity.DEFAULT, false)
            formatter = { "$it" }
            onChange = { v -> KeyVelocity.set(v) }
            show(KeyVelocity.value)
        }
        box.addView(keyVelocity, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply {
            topMargin = context.dp(10)
        })
        buildCcGuide(box)
        // The credit, at the foot of the panel.
        box.addView(TextView(context), LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f))
        box.addView(context.text("Tonitor engines by Nuno Zimas (nunozimas.com), from his FM-1 firmware. " +
            "Free software under the GNU GPL v3.", 12f, TEXT_DIM).apply {
            maxLines = 2
            setPadding(0, context.dp(8), 0, 0)
        })
        return box
    }

    // The CCs on a strip's channel, as the synth maps them (TonitorBridge.paramCc), in two columns.
    private fun buildCcGuide(box: LinearLayout) {
        val b = TonitorBridge
        val entries = listOf(
            "LEVEL" to listOf(b.P_LEVEL),
            "PAN" to listOf(b.P_PAN),
            "MACROS 1–4" to (0 until 4).map { b.P_MACRO1 + it },
            "FILTER" to listOf(b.P_FILTER),
            "GRAINS" to listOf(b.P_GRAIN),
            "CRUSH" to listOf(b.P_CRUSH),
            "DRIVE" to listOf(b.P_DRIVE),
            "REVERB SEND" to listOf(b.P_REVERB),
            "DELAY SEND" to listOf(b.P_DELAY),
            "ENVELOPE A D S R" to (0 until 4).map { b.P_ATTACK + it },
            "LFO 1, 2 RATE" to listOf(b.P_LFO1_SHAPE + b.LFO_RATE, b.P_LFO2_SHAPE + b.LFO_RATE),
            "MOD 1–4 AMOUNT" to (0 until b.MOD_SLOTS).map { b.P_MOD0 + 3 * it + b.MOD_AMT }
        ).mapNotNull { (name, params) ->
            val numbers = params.map { b.paramCc(it) }.filter { it >= 0 }
            if (numbers.isEmpty()) null else ccText(numbers) to name
        } + ("120, 123" to "NOTES OFF")

        box.addView(context.text("MIDI CC  (on the strip's channel)", 13f, TEXT_DIM).apply {
            setPadding(0, context.dp(12), 0, context.dp(4))
        })
        val half = (entries.size + 1) / 2
        val cols = LinearLayout(context).apply { orientation = HORIZONTAL }
        for (c in 0 until 2) {
            val col = LinearLayout(context).apply { orientation = VERTICAL }
            for ((cc, name) in entries.drop(c * half).take(half)) {
                val row = LinearLayout(context).apply { orientation = HORIZONTAL }
                row.addView(context.text(cc, 13f, Color.WHITE, bold = true), LayoutParams(context.dp(92), LayoutParams.WRAP_CONTENT))
                row.addView(context.text(name, 13f, Color.LTGRAY), LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f))
                col.addView(row)
            }
            cols.addView(col, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f))
        }
        box.addView(cols)
    }

    // CC numbers: runs of consecutive numbers as a range ("16–19"), the rest listed ("73, 75, 79, 72").
    private fun ccText(list: List<Int>): String =
        if (list.size > 1 && list.zipWithNext().all { (x, y) -> y == x + 1 }) "${list.first()}–${list.last()}"
        else list.joinToString(", ")

    private fun buildEq(): LinearLayout {
        val box = context.panel("EQ · 8 BANDS   (end of chain)")
        val head = LinearLayout(context).apply {
            orientation = HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        head.addView(eqReadout, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f))
        head.addView(context.button("FLAT", 14f) {
            for (b in bands.indices) {
                Eq.set(context, b, 0)
                bands[b].show(0)
            }
        })
        box.addView(head)

        val row = LinearLayout(context).apply { orientation = HORIZONTAL }
        bands.forEachIndexed { b, f ->
            val name = TonitorBridge.EQ_BAND_NAMES[b]
            f.setup("$name Hz", name, -24, 24, 0, true)
            f.formatter = { v -> "%+.1f dB".format(v * 0.5f) }
            f.onChange = { v -> Eq.set(context, b, v) }
            f.onReadout = { t -> eqReadout.text = t ?: "double-tap a band: flat" }
            f.label.textSize = 14f
            row.addView(f, LayoutParams(0, LayoutParams.MATCH_PARENT, 1f))
        }
        box.addView(row, LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f).apply { topMargin = context.dp(8) })
        return box
    }

    // The EQ as saved (Eq.load has run before the page is shown).
    fun showEq() {
        bands.forEachIndexed { b, f -> f.show(Eq.gains[b]) }
    }

    fun showStatus(audioText: String, loadText: String, voiceCount: Int, portNames: List<String>, last: String) {
        audio.text = audioText
        load.text = loadText
        voices.text = "$voiceCount"
        ports.text = if (portNames.isEmpty()) "none connected" else portNames.joinToString("\n")
        lastMidi.text = last
        channelLights.forEachIndexed { i, v ->
            val on = MidiMonitor.recent(i + 1)
            if (on == lit[i]) return@forEachIndexed
            lit[i] = on
            v.background = rounded(if (on) Color.WHITE else CONTROL, context.dp(4).toFloat())
            v.setTextColor(if (on) Color.BLACK else TEXT_DIM)
        }
    }

    companion object {
        const val EQ_COLOUR = 0xFF3FC6CF.toInt()   // Mutables' aqua
    }
}
