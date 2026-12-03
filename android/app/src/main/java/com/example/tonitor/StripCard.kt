// StripCard.kt
// One strip on page 1: its channel, octave and path; its engine, kind and NEW; the four macros, two effect faders
// (FX switches which two), level and pan; a meter, and a readout of the fader under the finger.
package com.example.tonitor

import android.content.Context
import android.graphics.Color
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.TextView

class StripCard(context: Context, val strip: Int, private val onSelect: (Int) -> Unit) : LinearLayout(context) {

    private val colour = STRIP_COLOURS[strip]
    private var model: StripModel? = null

    private val number = context.text("${strip + 1}", 22f, colour, bold = true)
    private val channel = ChoiceButton(context, 14f).apply {
        choices = listOf("MIDI OFF") + (1..16).map { "MIDI $it" }
        onChoose = { i -> set(TonitorBridge.P_CHANNEL, i) }
    }
    private val octave = context.text("OCT 0", 14f, Color.WHITE).apply { gravity = Gravity.CENTER }
    private val path = ChoiceButton(context, 13f).apply {
        choices = Params.choices(TonitorBridge.P_PATH)
        labels = listOf("OPEN", "AMB", "EXP")   // (the full names in its menu)
        onChoose = { i -> set(TonitorBridge.P_PATH, i) }
    }
    private val engine = ChoiceButton(context, 16f).apply {
        choices = TonitorBridge.ENGINE_NAMES.toList()
        onChoose = { e -> Engine.post { TonitorBridge.setEngine(strip, e) } }
    }
    private val kind = ChoiceButton(context, 16f)
    private val readout = context.text("", 12f, Color.WHITE)
    private val meter = Fader(context).apply {
        isEnabled = false
        stripDp = 4
        accentColor = colour
        value = 0f
    }

    // The fader row: four macros, two effects, level, pan.
    private val macros = List(4) { ParamFader(context, true, colour) }
    private val fx = List(2) { ParamFader(context, true, colour) }
    private val level = ParamFader(context, true, colour)
    private val pan = ParamFader(context, true, colour)

    // Which two effects the FX faders show.
    private val fxPages = listOf(
        TonitorBridge.P_FILTER to TonitorBridge.P_GRAIN,
        TonitorBridge.P_CRUSH to TonitorBridge.P_DRIVE,
        TonitorBridge.P_REVERB to TonitorBridge.P_DELAY
    )
    private var fxPage = 0
    private val fxButton = context.button("FILT · GRAN  ▸", 12f) { nextFxPage() }

    var selectedStrip = false
        set(v) {
            field = v
            background = rounded(PANEL, context.dp(6).toFloat(), colour, if (v) context.dp(2) else 0)
        }

    init {
        orientation = VERTICAL
        setPadding(context.dp(10), context.dp(8), context.dp(10), context.dp(8))
        selectedStrip = false

        // Header: number (tap: choose this strip for page 2), channel, octave, path.
        val header = LinearLayout(context).apply {
            orientation = HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        number.setPadding(context.dp(2), 0, context.dp(10), 0)
        number.setOnClickListener { onSelect(strip) }
        header.addView(number)
        header.addView(channel)
        header.addView(spacer(), LayoutParams(0, 1, 1f))
        header.addView(context.button("−", 14f) { set(TonitorBridge.P_OCTAVE, octaveValue() - 1) })
        header.addView(octave, LayoutParams(context.dp(52), LayoutParams.WRAP_CONTENT))
        header.addView(context.button("+", 14f) { set(TonitorBridge.P_OCTAVE, octaveValue() + 1) })
        header.addView(spacer(), LayoutParams(context.dp(6), 1))
        header.addView(path)
        addView(header)

        // The sound: engine, kind, NEW (another sound of the same kind).
        val sound = LinearLayout(context).apply {
            orientation = HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(0, context.dp(6), 0, context.dp(4))
        }
        sound.addView(engine, LayoutParams(context.dp(118), LayoutParams.WRAP_CONTENT))
        sound.addView(kind, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f).apply { marginStart = context.dp(6) })
        sound.addView(context.button("NEW", 14f) {
            val k = model?.kind ?: -1
            Engine.post { TonitorBridge.newSound(strip, k) }
        }, LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT).apply { marginStart = context.dp(6) })
        addView(sound)
        kind.onChoose = { i ->
            val k = model?.kinds?.getOrNull(i)?.first
            if (k != null) Engine.post { TonitorBridge.newSound(strip, k) }   // a new sound of that kind
        }

        // The readout (the fader touched, or the strip's state) and the FX button.
        val info = LinearLayout(context).apply {
            orientation = HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        info.addView(readout, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f))
        info.addView(fxButton)
        addView(info)
        addView(meter, LayoutParams(LayoutParams.MATCH_PARENT, context.dp(8)).apply { topMargin = context.dp(4) })

        // The faders.
        val row = LinearLayout(context).apply { orientation = HORIZONTAL }
        macros.forEachIndexed { j, f ->
            setupFader(f, TonitorBridge.P_MACRO1 + j)
            row.addView(f, faderParams())
        }
        row.addView(spacer(), LayoutParams(context.dp(10), 1))
        fx.forEach { row.addView(it, faderParams()) }
        row.addView(spacer(), LayoutParams(context.dp(10), 1))
        setupFader(level, TonitorBridge.P_LEVEL)
        setupFader(pan, TonitorBridge.P_PAN)
        row.addView(level, faderParams())
        row.addView(pan, faderParams())
        addView(row, LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f).apply { topMargin = context.dp(6) })
        showFxPage()
    }

    private fun spacer() = TextView(context)

    private fun faderParams() = LayoutParams(0, LayoutParams.MATCH_PARENT, 1f)

    private fun octaveValue() = model?.value(TonitorBridge.P_OCTAVE) ?: 0

    private fun set(p: Int, v: Int) {
        val c = v.coerceIn(Params.min(p), Params.max(p))
        Engine.post { TonitorBridge.set(strip, p, c) }
    }

    // A fader bound to parameter p: its range, its label, what moving it does.
    private fun setupFader(f: ParamFader, p: Int) {
        val name = Params.stripName[p]
        f.setup(name, Params.abbreviate(name), Params.min(p), Params.max(p), Params.def(p), Params.bipolar(p))
        f.formatter = { v -> Params.format(p, v) }
        f.onChange = { v -> Engine.post { TonitorBridge.set(strip, p, v) } }
        f.onReadout = { t -> readout.text = t ?: idleText() }
        f.tag = p
    }

    private fun nextFxPage() {
        fxPage = (fxPage + 1) % fxPages.size
        showFxPage()
    }

    private fun showFxPage() {
        val (a, b) = fxPages[fxPage]
        setupFader(fx[0], a)
        setupFader(fx[1], b)
        fxButton.text = "${Params.abbreviate(Params.stripName[a])} · ${Params.abbreviate(Params.stripName[b])}  ▸"
        model?.let {
            fx[0].show(it.value(a))
            fx[1].show(it.value(b))
        }
    }

    private fun idleText(): String {
        val m = model ?: return ""
        val cc = TonitorBridge.paramCc(TonitorBridge.P_MACRO1)
        return if (m.value(TonitorBridge.P_CHANNEL) == 0) "MIDI off" else "macros: CC $cc–${cc + 3}"
    }

    // Shows the strip as the synth has it.
    fun show(m: StripModel) {
        model = m
        channel.show(m.value(TonitorBridge.P_CHANNEL))
        val o = m.value(TonitorBridge.P_OCTAVE)
        octave.text = if (o > 0) "OCT +$o" else "OCT $o"
        path.show(m.value(TonitorBridge.P_PATH))
        engine.show(m.engine)
        kind.choices = m.kinds.map { it.second }
        kind.show(m.kinds.indexOfFirst { it.first == m.kind })
        macros.forEachIndexed { j, f ->
            val name = m.macroNames[j].ifEmpty { "MACRO ${j + 1}" }
            f.name = name
            f.label.text = Params.abbreviate(name)
            f.show(m.value(TonitorBridge.P_MACRO1 + j))
        }
        fx.forEach { f -> f.show(m.value(f.tag as Int)) }
        level.show(m.value(TonitorBridge.P_LEVEL))
        pan.show(m.value(TonitorBridge.P_PAN))
        if (macros.none { it.fader.touching } && fx.none { it.fader.touching } &&
            !level.fader.touching && !pan.fader.touching) {
            readout.text = idleText()
        }
    }

    fun showMeter(fraction: Float) {
        meter.value = fraction
    }
}
