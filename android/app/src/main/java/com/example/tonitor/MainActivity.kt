// MainActivity.kt
// Phase 2's test screen: eight strips, each with its engine, its kind, NEW, a test note, its level and a meter.
// The real two-page interface comes in phase 3.
package com.example.tonitor

import android.annotation.SuppressLint
import android.graphics.Color
import android.graphics.Typeface
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.WindowManager
import android.widget.AdapterView
import android.widget.ArrayAdapter
import android.widget.Button
import android.widget.LinearLayout
import android.widget.Spinner
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import kotlin.math.log10
import kotlin.math.roundToInt

class MainActivity : AppCompatActivity() {

    // One colour per strip.
    private val stripColours = intArrayOf(
        0xFFFFD600.toInt(), 0xFF00D6FF.toInt(), 0xFFFF5CD2.toInt(), 0xFF60FF60.toInt(),
        0xFFFF8C00.toInt(), 0xFFBEA0FF.toInt(), 0xFFFF6060.toInt(), 0xFFB0E0B0.toInt()
    )

    // What a strip shows, read from the synth on the control thread.
    private data class StripInfo(
        val engine: Int,
        val kind: Int,
        val kinds: List<Pair<Int, String>>,
        val level: Int,
        val channel: Int,
        val macros: List<String>
    )

    private inner class StripView(val index: Int) {
        val header = TextView(this@MainActivity)
        val engineSpinner = Spinner(this@MainActivity)
        val kindSpinner = Spinner(this@MainActivity)
        val newButton = Button(this@MainActivity)
        val playButton = Button(this@MainActivity)
        val level = Fader(this@MainActivity)
        val meter = Fader(this@MainActivity)
        val macros = TextView(this@MainActivity)
        var info: StripInfo? = null

        // Set while the spinners are filled in from the synth, so that does not count as a choice.
        var updating = false
    }

    private val strips = ArrayList<StripView>()
    private lateinit var status: TextView
    private lateinit var midiInput: MidiInputManager
    private val handler = Handler(Looper.getMainLooper())
    private var levelMax = 23

    private val refresh = object : Runnable {
        override fun run() {
            for (s in strips) {
                s.meter.value = meterFraction(TonitorBridge.meter(s.index))
                // The strip's label is bright while notes arrive on its channel, dimmed otherwise.
                val ch = s.info?.channel ?: 0
                s.header.alpha = if (ch == 0 || MidiMonitor.recent(ch)) 1f else 0.55f
            }
            val rate = TonitorBridge.deviceRate()
            val audio = if (TonitorBridge.isRunning()) "audio 44.1 kHz → ${rate / 100 / 10.0} kHz" else "audio off"
            val midi = midiInput.connected.let { if (it.isEmpty()) "no controller" else it.joinToString() }
            status.text = "$audio   ·   load ${TonitorBridge.load()} % (peak ${TonitorBridge.loadPeak()} %)   ·   ${TonitorBridge.voices()} voices   ·   $midi\n" +
                "last MIDI in: ${MidiMonitor.last}"
            handler.postDelayed(this, 50)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        midiInput = MidiInputManager(this)
        levelMax = TonitorBridge.paramRange(TonitorBridge.P_LEVEL, false)[1]
        val screen = buildScreen()
        // The app draws behind the status and navigation bars (Android 15 and later): keep clear of them.
        ViewCompat.setOnApplyWindowInsetsListener(screen) { v, insets ->
            val bars = insets.getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout())
            v.setPadding(bars.left + dp(16), bars.top + dp(12), bars.right + dp(16), bars.bottom + dp(12))
            insets
        }
        setContentView(screen)
    }

    override fun onStart() {
        super.onStart()
        Engine.acquire(this)
        midiInput.start()
        for (s in strips) {
            readStrip(s)
        }
        Engine.post({ TonitorBridge.masterGet(TonitorBridge.M_VOLUME) }) { v -> volume.value = v / 100f }
        handler.post(refresh)
    }

    override fun onStop() {
        handler.removeCallbacks(refresh)
        midiInput.stop()
        Engine.release(this)
        super.onStop()
    }

    // ---- the screen ----

    private lateinit var volume: Fader

    private fun dp(v: Int): Int = (v * resources.displayMetrics.density).roundToInt()

    private fun label(text: String, sizeSp: Float = 14f, colour: Int = Color.LTGRAY): TextView =
        TextView(this).apply {
            this.text = text
            textSize = sizeSp
            setTextColor(colour)
        }

    private fun buildScreen(): View {
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(0xFF111111.toInt())
            setPadding(dp(16), dp(12), dp(16), dp(12))
        }

        // Top: the name, the status, the volume, and a panic button.
        val top = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        top.addView(label("TONITOR", 24f, Color.WHITE).apply { typeface = Typeface.DEFAULT_BOLD })
        status = label("", 14f).apply { setPadding(dp(24), 0, dp(24), 0) }
        top.addView(status, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))
        top.addView(label("VOLUME"))
        volume = Fader(this).apply {
            accentColor = Color.WHITE
            defaultValue = 0.7f
            onValueChanged = { v ->
                val n = (v * 100).roundToInt()
                Engine.post { TonitorBridge.masterSet(TonitorBridge.M_VOLUME, n) }
            }
        }
        top.addView(volume, LinearLayout.LayoutParams(dp(220), LinearLayout.LayoutParams.WRAP_CONTENT).apply {
            marginStart = dp(8)
            marginEnd = dp(16)
        })
        top.addView(Button(this).apply {
            text = "ALL OFF"
            setOnClickListener { Engine.post { TonitorBridge.allNotesOff() } }
        })
        root.addView(top)

        // Two rows of four strips.
        for (row in 0 until 2) {
            val line = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
            for (col in 0 until 4) {
                val s = StripView(row * 4 + col)
                strips.add(s)
                line.addView(buildStrip(s), LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 1f).apply {
                    setMargins(dp(6), dp(6), dp(6), dp(6))
                })
            }
            root.addView(line, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f))
        }
        return root
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun buildStrip(s: StripView): View {
        val colour = stripColours[s.index]
        val card = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(0xFF1C1C1C.toInt())
            setPadding(dp(12), dp(10), dp(12), dp(10))
        }

        s.header.apply {
            textSize = 18f
            typeface = Typeface.DEFAULT_BOLD
            setTextColor(colour)
            text = "${s.index + 1}"
        }
        card.addView(s.header)

        s.engineSpinner.adapter = ArrayAdapter(this, android.R.layout.simple_spinner_item, TonitorBridge.ENGINE_NAMES).apply {
            setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item)
        }
        s.engineSpinner.onItemSelectedListener = object : AdapterView.OnItemSelectedListener {
            override fun onItemSelected(parent: AdapterView<*>?, view: View?, position: Int, id: Long) {
                if (s.updating || s.info?.engine == position) return
                Engine.post { TonitorBridge.setEngine(s.index, position) }
                readStrip(s)
            }

            override fun onNothingSelected(parent: AdapterView<*>?) {}
        }
        card.addView(s.engineSpinner)

        s.kindSpinner.onItemSelectedListener = object : AdapterView.OnItemSelectedListener {
            override fun onItemSelected(parent: AdapterView<*>?, view: View?, position: Int, id: Long) {
                val info = s.info ?: return
                if (s.updating || position >= info.kinds.size) return
                val kind = info.kinds[position].first
                if (kind == info.kind) return
                Engine.post { TonitorBridge.newSound(s.index, kind) }   // a new sound of that kind
                readStrip(s)
            }

            override fun onNothingSelected(parent: AdapterView<*>?) {}
        }
        card.addView(s.kindSpinner)

        val buttons = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        s.newButton.apply {
            text = "NEW"
            // Another sound of the same kind.
            setOnClickListener {
                val kind = s.info?.kind ?: -1
                Engine.post { TonitorBridge.newSound(s.index, kind) }
                readStrip(s)
            }
        }
        s.playButton.apply {
            text = "PLAY"
            // A test note while held: C3 on the strip's channel.
            setOnTouchListener { v, e ->
                val channel = s.info?.channel ?: 0
                if (channel > 0) {
                    when (e.actionMasked) {
                        MotionEvent.ACTION_DOWN -> {
                            v.isPressed = true
                            Engine.post { TonitorBridge.midi(0x90 or (channel - 1), 48, 100) }
                        }
                        MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                            v.isPressed = false
                            Engine.post { TonitorBridge.midi(0x80 or (channel - 1), 48, 0) }
                        }
                    }
                }
                true
            }
        }
        buttons.addView(s.newButton, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))
        buttons.addView(s.playButton, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))
        card.addView(buttons)

        card.addView(label("LEVEL", 12f).apply { setPadding(0, dp(8), 0, 0) })
        s.level.apply {
            accentColor = colour
            defaultValue = 20f / levelMax
            onValueChanged = { v ->
                val n = (v * levelMax).roundToInt()
                Engine.post { TonitorBridge.set(s.index, TonitorBridge.P_LEVEL, n) }
            }
        }
        card.addView(s.level)

        s.meter.apply {
            isEnabled = false
            stripDp = 6
            accentColor = colour
            value = 0f
        }
        card.addView(s.meter)

        s.macros.apply {
            textSize = 12f
            setTextColor(Color.GRAY)
            setPadding(0, dp(6), 0, 0)
        }
        card.addView(s.macros)
        return card
    }

    // Reads a strip from the synth (on the control thread, after anything asked before it) and shows it.
    private fun readStrip(s: StripView) {
        val i = s.index
        Engine.post({
            val engine = TonitorBridge.engine(i)
            StripInfo(
                engine = engine,
                kind = TonitorBridge.kind(i),
                kinds = TonitorBridge.kindsSorted(engine),
                level = TonitorBridge.get(i, TonitorBridge.P_LEVEL),
                channel = TonitorBridge.get(i, TonitorBridge.P_CHANNEL),
                macros = (0 until 4).map { TonitorBridge.macroName(i, it) }
            )
        }) { info -> showStrip(s, info) }
    }

    private fun showStrip(s: StripView, info: StripInfo) {
        s.updating = true
        val kindsChanged = s.info?.kinds != info.kinds
        s.info = info
        s.header.text = if (info.channel > 0) "${s.index + 1}   ·   MIDI ${info.channel}" else "${s.index + 1}   ·   MIDI OFF"
        s.engineSpinner.setSelection(info.engine, false)
        if (kindsChanged) {
            s.kindSpinner.adapter = ArrayAdapter(this, android.R.layout.simple_spinner_item, info.kinds.map { it.second }).apply {
                setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item)
            }
        }
        val at = info.kinds.indexOfFirst { it.first == info.kind }
        if (at >= 0) {
            s.kindSpinner.setSelection(at, false)
        }
        s.level.value = info.level / levelMax.toFloat()
        s.macros.text = info.macros.joinToString("  ·  ")
        // The spinners report a selection set here a moment later: count it as ours.
        s.kindSpinner.post { s.updating = false }
    }

    // The meter: -60 dB .. 0 dB across the strip.
    private fun meterFraction(m: Int): Float {
        if (m <= 0) return 0f
        val db = 20f * log10(m / 32767f)
        return ((db + 60f) / 60f).coerceIn(0f, 1f)
    }
}
