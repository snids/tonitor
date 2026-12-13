// StripCard.kt
// One strip on page 1: its channel (a MIDI channel, or KEYS: the keyboard under the strips), octave and path; its
// engine, kind and NEW; the four macros, two effect faders (FX switches which two), level and pan; RST; HOLD; MUTE; a meter,
// and a readout of the fader under the finger.
package com.example.tonitor

import android.content.Context
import android.graphics.Color
import android.os.SystemClock
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.TextView

// The path's symbols: OPEN, AMBIENT, EXPERIMENTAL.
val PATH_SYMBOLS = listOf("○", "≈", "✱")

class StripCard(context: Context, val strip: Int, private val onSelect: (Int) -> Unit) : LinearLayout(context) {

    private val colour = STRIP_COLOURS[strip]
    private var model: StripModel? = null

    private val number = context.text("${strip + 1}", 22f, colour, bold = true)
    // KEYS (the keyboard under the strips) first, then off and MIDI 1-16: menu item 0 is channel KEYS, item i the
    // channel value i - 1.
    private val channel = ChoiceButton(context, 14f).apply {
        choices = listOf("KEYS", "MIDI OFF") + (1..16).map { "MIDI $it" }
        labels = listOf("KEYS", "CH –") + (1..16).map { "CH $it" }     // short on the strip, full in the menu
        arrow = false
        setPadding(context.dp(7), context.dp(4), context.dp(7), context.dp(4))
        onChoose = { i ->
            set(TonitorBridge.P_CHANNEL, if (i == 0) TonitorBridge.KEYS else i - 1)
            if (i == 0) onSelect(strip)                      // (KEYS: the keyboard plays the strip chosen)
        }
    }
    // The octave between − and +: a small OCT over the value, large, in the strip's colour when away from 0.
    private val octave = context.text("0", 17f, Color.WHITE, bold = true).apply { gravity = Gravity.CENTER }
    private val octaveBox = LinearLayout(context).apply {
        orientation = VERTICAL
        gravity = Gravity.CENTER
        addView(context.text("OCT", 9f, TEXT_DIM).apply {
            gravity = Gravity.CENTER
            includeFontPadding = false
        })
        addView(octave.apply { includeFontPadding = false })
    }

    // The path as a symbol: ○ open, ≈ ambient, ✱ experimental (the names in its menu).
    private val path = ChoiceButton(context, 18f).apply {
        choices = Params.choices(TonitorBridge.P_PATH).mapIndexed { i, n -> "${PATH_SYMBOLS.getOrElse(i) { "?" }}   $n" }
        labels = PATH_SYMBOLS
        arrow = false
        gravity = Gravity.CENTER
        setPadding(0, context.dp(2), 0, context.dp(2))
        setTextColor(colour)
        onChoose = { i -> set(TonitorBridge.P_PATH, i) }
    }
    private val engine = ChoiceButton(context, 16f).apply {
        choices = TonitorBridge.ENGINE_NAMES.toList()
        arrow = false
        onChoose = { e -> Engine.post { TonitorBridge.setEngine(strip, e) } }
    }
    private val kind = ChoiceButton(context, 16f).apply { arrow = false }
    private val readout = context.text("", 12f, Color.WHITE)
    private val mute = ToggleButton(context, "MUTE", Color.WHITE)
    private val hold = ToggleButton(context, "HOLD", colour)      // notes let go sound on, until HOLD is off

    // RST: the strip's settings to zero (macros, pan, effects, sends, envelope, modulation); not its level or sound.
    private val reset = context.button("RST", 13f) {
        Engine.post { TonitorBridge.stripReset(strip) }
        readout.text = "RESET · all to zero but the level"
        noteUntil = SystemClock.uptimeMillis() + 1500    // (shown a moment before the idle text returns)
    }
    private var noteUntil = 0L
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

    // Every strip has an outline (so all are drawn the same size); the chosen one's is bright.
    var selectedStrip = false
        set(v) {
            field = v
            val edge = if (v) colour else (colour and 0x00FFFFFF) or 0x33000000
            background = rounded(PANEL, context.dp(6).toFloat(), edge, context.dp(2))
        }

    init {
        orientation = VERTICAL
        setPadding(context.dp(10), context.dp(8), context.dp(10), context.dp(8))
        selectedStrip = false

        // Header: number (tap: choose this strip for page 2), channel, octave. (The path is at the right, over NEW.)
        val header = LinearLayout(context).apply {
            orientation = HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        number.setPadding(context.dp(2), 0, context.dp(6), 0)
        number.setOnClickListener { onSelect(strip) }
        header.addView(number)
        header.addView(channel)
        header.addView(spacer(), LayoutParams(0, 1, 1f))
        header.addView(stepButton("−") { set(TonitorBridge.P_OCTAVE, octaveValue() - 1) })
        header.addView(octaveBox, LayoutParams(context.dp(46), LayoutParams.WRAP_CONTENT).apply {
            marginStart = context.dp(3)
            marginEnd = context.dp(3)
        })
        header.addView(stepButton("+") { set(TonitorBridge.P_OCTAVE, octaveValue() + 1) })

        // Under the header the sound (engine, kind); under it RST, HOLD and MUTE; under them the FX button. At the
        // right of all four rows, one column: the path over NEW (another sound of the same kind, in the strip's
        // colour), the same width and height each.
        val sound = LinearLayout(context).apply {
            orientation = HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        sound.addView(engine, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f))
        sound.addView(kind, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1.15f).apply { marginStart = context.dp(6) })
        kind.onChoose = { i ->
            val k = model?.kinds?.getOrNull(i)?.first
            if (k != null) Engine.post { TonitorBridge.newSound(strip, k) }   // a new sound of that kind
        }

        // RST, HOLD and MUTE, side by side, a third of the row each.
        val buttons = LinearLayout(context).apply {
            orientation = HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        buttons.addView(reset, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f).apply { marginEnd = context.dp(6) })
        mute.setOnClickListener {
            val on = !mute.on
            mute.on = on                                     // (at once; the synth confirms it)
            set(TonitorBridge.P_MUTE, if (on) 1 else 0)
        }
        hold.setOnClickListener {
            val on = !hold.on
            hold.on = on                                     // (at once; the synth confirms it)
            set(TonitorBridge.P_HOLD, if (on) 1 else 0)
        }
        buttons.addView(hold, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f).apply { marginEnd = context.dp(6) })
        buttons.addView(mute, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f))

        val left = LinearLayout(context).apply { orientation = VERTICAL }
        left.addView(header)
        left.addView(sound, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply { topMargin = context.dp(6) })
        left.addView(buttons, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply { topMargin = context.dp(6) })
        left.addView(fxButton, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply { topMargin = context.dp(6) })

        val newButton = context.button("NEW", 14f) {
            val k = model?.kind ?: -1
            Engine.post { TonitorBridge.newSound(strip, k) }
        }.apply {
            background = rounded(colour, context.dp(4).toFloat())
            setTextColor(Color.BLACK)
        }
        val right = LinearLayout(context).apply { orientation = VERTICAL }
        right.addView(path, LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f))
        right.addView(newButton, LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f).apply { topMargin = context.dp(6) })
        val block = LinearLayout(context).apply { orientation = HORIZONTAL }
        block.addView(left, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f))
        block.addView(right, LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.MATCH_PARENT).apply {
            marginStart = context.dp(6)
        })
        addView(block)
        addView(readout, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply { topMargin = context.dp(4) })
        addView(meter, LayoutParams(LayoutParams.MATCH_PARENT, context.dp(8)).apply { topMargin = context.dp(4) })

        // The faders.
        val row = LinearLayout(context).apply { orientation = HORIZONTAL }
        macros.forEachIndexed { j, f ->
            setupFader(f, TonitorBridge.P_MACRO1 + j)
            row.addView(f, faderParams())
        }
        row.addView(spacer(), LayoutParams(context.dp(6), 1))
        fx.forEach { row.addView(it, faderParams()) }
        row.addView(spacer(), LayoutParams(context.dp(6), 1))
        setupFader(level, TonitorBridge.P_LEVEL)
        setupFader(pan, TonitorBridge.P_PAN)
        row.addView(level, faderParams())
        row.addView(pan, faderParams())
        addView(row, LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f).apply { topMargin = context.dp(6) })
        showFxPage()
    }

    private fun spacer() = TextView(context)

    // The octave − and +: narrower than the other buttons, so the header keeps a gap between its parts.
    private fun stepButton(label: String, onClick: () -> Unit) = context.button(label, 15f, onClick).apply {
        setPadding(context.dp(9), context.dp(4), context.dp(9), context.dp(4))
    }

    private fun faderParams() = LayoutParams(0, LayoutParams.MATCH_PARENT, 1f)

    private fun octaveValue() = model?.value(TonitorBridge.P_OCTAVE) ?: 0

    private fun set(p: Int, v: Int) {
        val c = v.coerceIn(Params.min(p), Params.max(p))
        Engine.post { TonitorBridge.set(strip, p, c) }
    }

    // A fader bound to parameter p: its range, its label, what moving it does.
    private fun setupFader(f: ParamFader, p: Int) {
        val name = Params.stripName[p]
        f.setup(name, Params.short3(name), Params.min(p), Params.max(p), Params.def(p), Params.bipolar(p))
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

    // What the readout shows with no finger on a fader.
    private fun idleText(): String {
        val m = model ?: return ""
        return listOfNotNull(
            if (m.value(TonitorBridge.P_MUTE) != 0) "MUTED" else null,
            if (m.value(TonitorBridge.P_HOLD) != 0) "HOLD" else null,
            if (m.value(TonitorBridge.P_CHANNEL) == 0) "MIDI off" else null,
            if (m.value(TonitorBridge.P_CHANNEL) == TonitorBridge.KEYS) "played from the keys below" else null
        ).joinToString("   ·   ")
    }

    // Shows the strip as the synth has it.
    fun show(m: StripModel) {
        model = m
        val ch = m.value(TonitorBridge.P_CHANNEL)
        channel.show(if (ch == TonitorBridge.KEYS) 0 else ch + 1)
        val o = m.value(TonitorBridge.P_OCTAVE)
        octave.text = if (o > 0) "+$o" else if (o < 0) "−${-o}" else "0"
        octave.setTextColor(if (o == 0) Color.WHITE else colour)
        path.show(m.value(TonitorBridge.P_PATH))
        mute.on = m.value(TonitorBridge.P_MUTE) != 0
        hold.on = m.value(TonitorBridge.P_HOLD) != 0
        engine.show(m.engine)
        kind.choices = m.kinds.map { it.second }
        kind.show(m.kinds.indexOfFirst { it.first == m.kind })
        macros.forEachIndexed { j, f ->
            val name = m.macroNames[j].ifEmpty { "MACRO ${j + 1}" }
            f.name = name
            f.label.text = Params.short3(name)
            f.show(m.value(TonitorBridge.P_MACRO1 + j))
        }
        fx.forEach { f -> f.show(m.value(f.tag as Int)) }
        level.show(m.value(TonitorBridge.P_LEVEL))
        pan.show(m.value(TonitorBridge.P_PAN))
        if (macros.none { it.fader.touching } && fx.none { it.fader.touching } &&
            !level.fader.touching && !pan.fader.touching && SystemClock.uptimeMillis() >= noteUntil) {
            readout.text = idleText()
        }
    }

    fun showMeter(fraction: Float) {
        meter.value = fraction
    }
}
