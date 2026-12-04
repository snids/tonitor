// OutputPage.kt
// Page 3: the monitor (audio, load, voices, the MIDI ports and what arrives on them) and the master EQ, eight bands at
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
    private val ports = context.text("", 16f, Color.WHITE).apply { maxLines = 6 }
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
        addView(buildMonitor().weight(1f, marginDp = 4))
        addView(buildEq().weight(1.8f, marginDp = 4))
    }

    private fun buildMonitor(): LinearLayout {
        val box = context.panel("MONITOR")
        fun line(name: String, value: TextView) {
            box.addView(context.text(name, 12f, TEXT_DIM).apply { setPadding(0, context.dp(10), 0, 0) })
            box.addView(value)
        }
        line("AUDIO", audio)
        line("LOAD", load)
        line("VOICE POOL", voices)
        line("MIDI PORTS", ports)
        line("LAST MIDI IN", lastMidi)
        box.addView(context.text("MIDI CHANNELS", 12f, TEXT_DIM).apply { setPadding(0, context.dp(10), 0, context.dp(4)) })
        for (r in 0 until 2) {
            val row = LinearLayout(context).apply { orientation = HORIZONTAL }
            for (c in 0 until 8) {
                row.addView(channelLights[r * 8 + c], LayoutParams(0, context.dp(36), 1f).apply {
                    setMargins(context.dp(2), context.dp(2), context.dp(2), context.dp(2))
                })
            }
            box.addView(row)
        }
        return box
    }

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
