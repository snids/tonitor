// MainActivity.kt
// The screen: a top bar (pages, PERF FX, volume, all notes off) over page 1 (four strips at a time -- STRIPS 1-4 or
// STRIPS 5-8 -- over a keyboard of pads), page 2 (the chosen strip's envelope, LFOs and modulation, and the master
// effects), page 3 (the monitor and the master EQ) or page 4 (saved patches). It follows the synth: whatever changes a
// setting (the screen, a MIDI CC, a new sound) shows within a tenth of a second.
package com.example.tonitor

import android.annotation.SuppressLint
import android.graphics.Color
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import kotlin.math.log10

class MainActivity : AppCompatActivity() {

    private lateinit var midiInput: MidiInputManager
    private lateinit var volume: ParamFader
    private lateinit var pageStrips: LinearLayout
    private lateinit var keyboard: Keyboard
    private val bankRows = ArrayList<LinearLayout>()     // strips 1-4, strips 5-8: one shown at a time
    private var bank = 0
    private val channels = IntArray(TonitorBridge.STRIPS) { -1 }   // each strip's channel, as last read
    private lateinit var pageDetail: DetailPage
    private lateinit var pageOutput: OutputPage
    private lateinit var pagePatches: PatchPage
    private lateinit var tabs: List<TextView>
    private val cards = ArrayList<StripCard>()
    private val handler = Handler(Looper.getMainLooper())

    private var selected = 0
    private val seen = IntArray(TonitorBridge.STRIPS) { -1 }   // the change counts last shown
    private var masterSeen = -1
    private var ticks = 0

    private val refresh = object : Runnable {
        override fun run() {
            // Meters, every tick.
            for (c in cards) {
                c.showMeter(meterFraction(TonitorBridge.meter(c.strip)))
            }
            // Settings, when they have changed (every other tick).
            if (ticks++ % 2 == 0) {
                for (i in 0 until TonitorBridge.STRIPS) {
                    val n = TonitorBridge.changes(i)
                    if (n != seen[i]) {
                        seen[i] = n
                        readStrip(i)
                    }
                }
                val m = TonitorBridge.masterChanges()
                if (m != masterSeen) {
                    masterSeen = m
                    Engine.post({ MasterModel.read() }) { mm ->
                        pageDetail.showMaster(mm)
                        volume.show(mm.values[TonitorBridge.M_VOLUME])
                    }
                }
                showStatus()
            }
            handler.postDelayed(this, 50)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        KeyVelocity.load(this)
        midiInput = MidiInputManager(this)
        val screen = buildScreen()
        // The status and navigation bars are hidden (hideSystemBars): the controls take the whole screen. A swipe in
        // from the edge shows the bars for a moment, over the controls. Only a camera cutout is kept clear of.
        ViewCompat.setOnApplyWindowInsetsListener(screen) { v, insets ->
            val cut = insets.getInsets(WindowInsetsCompat.Type.displayCutout())
            v.setPadding(cut.left + dp(10), cut.top + dp(6), cut.right + dp(10), cut.bottom + dp(6))
            insets
        }
        setContentView(screen)
        hideSystemBars()
        showPage(0, 0)
        select(0)
    }

    override fun onStart() {
        super.onStart()
        Engine.acquire(this)
        midiInput.start()
        seen.fill(-1)          // read everything again
        masterSeen = -1
        handler.post(refresh)
    }

    // Full screen: no status bar, no navigation bar. Swipe in from an edge to show them briefly.
    private fun hideSystemBars() {
        val controller = WindowInsetsControllerCompat(window, window.decorView)
        controller.systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        controller.hide(WindowInsetsCompat.Type.systemBars())
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) hideSystemBars()      // hidden again after a menu, a dialog or another app
    }

    override fun onStop() {
        keyboard.releaseAll()
        handler.removeCallbacks(refresh)
        midiInput.stop()
        Engine.release(this)
        super.onStop()
    }

    // ---- building ----

    private fun buildScreen(): View {
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(0xFF0E0E0E.toInt())
        }
        root.addView(buildTopBar())

        val pages = FrameLayout(this)
        // Page 1: one row of four strips (the bank shown), the keyboard under it.
        pageStrips = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        val banks = FrameLayout(this)
        for (row in 0 until 2) {
            val line = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
            for (col in 0 until 4) {
                val card = StripCard(this, row * 4 + col) { i -> select(i) }
                cards.add(card)
                line.addView(card, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 1f).apply {
                    setMargins(dp(4), dp(4), dp(4), dp(4))
                })
            }
            bankRows.add(line)
            banks.addView(line)
        }
        pageStrips.addView(banks, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f))
        keyboard = Keyboard(this)
        pageStrips.addView(keyboard, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT).apply { setMargins(dp(4), dp(4), dp(4), 0) })
        pageDetail = DetailPage(this) { i -> select(i) }
        pageOutput = OutputPage(this)
        pagePatches = PatchPage(this) { i -> select(i) }
        pages.addView(pageStrips)
        pages.addView(pageDetail)
        pages.addView(pageOutput)
        pages.addView(pagePatches)
        root.addView(pages, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f))
        return root
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun buildTopBar(): View {
        val top = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(dp(4), 0, dp(4), dp(4))
        }
        top.addView(text("TONITOR", 20f, Color.WHITE, bold = true).apply { setPadding(0, 0, dp(16), 0) })
        // STRIPS 1-4 and STRIPS 5-8 both show page 1, each with its four strips; then the other pages.
        tabs = listOf("STRIPS 1-4", "STRIPS 5-8", "MOD · FX", "EQ · MONITOR", "PATCHES").mapIndexed { i, name ->
            button(name, 14f) { if (i < 2) showPage(0, i) else showPage(i - 1) }
        }
        tabs.forEachIndexed { i, t ->
            top.addView(t, LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT).apply {
                if (i > 0) marginStart = dp(6)
            })
        }
        top.addView(TextView(this), LinearLayout.LayoutParams(0, 1, 1f))

        // PERF FX, held: on the chosen strip (or all, as set on page 2).
        val perf = button("PERF", 12f) {}.apply {
            background = rounded(PERF_COLOUR, dp(4).toFloat())
            maxLines = 1
            setOnTouchListener { v, e ->
                when (e.actionMasked) {
                    MotionEvent.ACTION_DOWN -> {
                        v.background = rounded(PERF_HELD, dp(4).toFloat())
                        (v as TextView).setTextColor(Color.BLACK)
                        val s = selected
                        Engine.post { TonitorBridge.perf(s, true) }
                    }
                    MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                        v.background = rounded(PERF_COLOUR, dp(4).toFloat())
                        (v as TextView).setTextColor(Color.WHITE)
                        val s = selected
                        Engine.post { TonitorBridge.perf(s, false) }
                    }
                }
                true
            }
        }
        top.addView(perf, LinearLayout.LayoutParams(dp(84), LinearLayout.LayoutParams.WRAP_CONTENT).apply { marginEnd = dp(12) })

        volume = ParamFader(this, false, Color.WHITE).apply {
            setup("VOLUME", "VOLUME", 0, 100, 70, false)
            formatter = { "$it" }
            onChange = { v -> Engine.post { TonitorBridge.masterSet(TonitorBridge.M_VOLUME, v) } }
        }
        top.addView(volume, LinearLayout.LayoutParams(dp(230), LinearLayout.LayoutParams.WRAP_CONTENT).apply { marginEnd = dp(12) })
        top.addView(button("ALL OFF", 14f) { TonitorBridge.allNotesOff() })
        return top
    }

    // ---- what is shown ----

    private fun showPage(n: Int, strips: Int = bank) {
        if (n != 0 || strips != bank) keyboard.releaseAll()
        bank = strips
        if (n == 0 && selected / 4 != bank && ::pageDetail.isInitialized) {   // (a strip in view: its first on KEYS)
            val keys = (bank * 4 until bank * 4 + 4).firstOrNull { channels[it] == TonitorBridge.KEYS }
            select(keys ?: bank * 4)
        }
        bankRows.forEachIndexed { i, r -> r.visibility = if (i == bank) View.VISIBLE else View.GONE }
        pageStrips.visibility = if (n == 0) View.VISIBLE else View.GONE
        pageDetail.visibility = if (n == 1) View.VISIBLE else View.GONE
        pageOutput.visibility = if (n == 2) View.VISIBLE else View.GONE
        pagePatches.visibility = if (n == 3) View.VISIBLE else View.GONE
        if (n == 2) pageOutput.showEq()
        if (n == 3) pagePatches.refresh()
        val chosen = if (n == 0) bank else n + 1
        tabs.forEachIndexed { i, t ->
            t.background = rounded(if (chosen == i) Color.WHITE else CONTROL, dp(4).toFloat())
            t.setTextColor(if (chosen == i) Color.BLACK else Color.WHITE)
        }
    }

    // The strip page 2, PERF and the keyboard act on.
    private fun select(i: Int) {
        selected = i
        cards.forEach { it.selectedStrip = it.strip == i }
        keyboard.playStrip(i, channels[i] == TonitorBridge.KEYS)
        pageDetail.select(i)
        pagePatches.select(i)
        readStrip(i)
    }

    private fun readStrip(i: Int) {
        Engine.post({ StripModel.read(i) }) { m ->
            channels[i] = m.value(TonitorBridge.P_CHANNEL)
            if (i == selected) keyboard.playStrip(i, channels[i] == TonitorBridge.KEYS)
            cards[i].show(m)
            pageDetail.show(m)
            pagePatches.show(m)
        }
    }

    private fun showStatus() {
        val rate = TonitorBridge.deviceRate()
        val audio = if (TonitorBridge.isRunning()) "${rate / 100 / 10.0} kHz out (engines at 44.1 kHz)" else "audio off"
        val load = "${TonitorBridge.load()} %   (peak ${TonitorBridge.loadPeak()} %)"
        pageOutput.showStatus(audio, load, TonitorBridge.voices(), midiInput.connected, MidiMonitor.last)
    }

    // The meter: -60 dB .. 0 dB across the strip.
    private fun meterFraction(m: Int): Float {
        if (m <= 0) return 0f
        val db = 20f * log10(m / 32767f)
        return ((db + 60f) / 60f).coerceIn(0f, 1f)
    }
}
