// Keyboard.kt (after Clipper's)
// The keyboard under the strips on page 1: two rows of pads, C3-B3 below and C4-B4 above (C4 = MIDI 60). It plays
// the strip chosen (outlined) if that strip's channel is KEYS, and no other; the strip's OCT moves it. Several pads at
// once (chords). Another strip on KEYS with HOLD on keeps what it holds. How hard it plays is set on page 3
// (KeyVelocity).
package com.example.tonitor

import android.annotation.SuppressLint
import android.content.Context
import android.content.SharedPreferences
import android.graphics.Color
import android.view.Gravity
import android.view.MotionEvent
import android.widget.LinearLayout
import android.widget.TextView

// How hard the pads play (1-127), kept between runs.
object KeyVelocity {
    const val DEFAULT = 100
    var value = DEFAULT
        private set
    private var prefs: SharedPreferences? = null

    fun load(context: Context) {
        prefs = context.applicationContext.getSharedPreferences("keys", Context.MODE_PRIVATE)
        value = prefs?.getInt("velocity", DEFAULT)?.coerceIn(1, 127) ?: DEFAULT
    }

    fun set(v: Int) {
        value = v.coerceIn(1, 127)
        prefs?.edit()?.putInt("velocity", value)?.apply()
    }
}

@SuppressLint("ViewConstructor", "ClickableViewAccessibility")
class Keyboard(context: Context) : LinearLayout(context) {
    private val names = listOf("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")
    private val base = 48                                  // the lower row's C (C3)
    private val pads = ArrayList<TextView>()               // lower row first: pads[row * 12 + key]
    private val playing = BooleanArray(24)

    // The strip the pads play, and whether it is on KEYS (if not, the pads play nothing and are dimmed).
    private var target = 0
    private var accent = Color.WHITE

    fun playStrip(strip: Int, onKeys: Boolean) {
        target = strip
        accent = STRIP_COLOURS[strip]
        alpha = if (onKeys) 1f else 0.4f
        for (i in 0 until 24) if (playing[i]) pads[i].background = rounded(accent, context.dp(4).toFloat())
    }

    init {
        orientation = VERTICAL
        for (i in 0 until 24) pads.add(pad(i))
        for (row in 1 downTo 0) {
            val line = LinearLayout(context).apply { orientation = HORIZONTAL }
            for (k in 0 until 12) {
                line.addView(pads[row * 12 + k], LayoutParams(0, LayoutParams.MATCH_PARENT, 1f).apply {
                    setMargins(context.dp(2), context.dp(2), context.dp(2), context.dp(2))
                })
            }
            addView(line, LayoutParams(LayoutParams.MATCH_PARENT, context.dp(58)))
        }
    }

    private fun pad(i: Int): TextView = TextView(context).apply {
        textSize = 15f
        typeface = if (i % 12 == 0) FONT_BOLD else FONT
        setTextColor(Color.WHITE)
        gravity = Gravity.CENTER
        text = if (i % 12 == 0) "C${(base + i) / 12 - 1}" else names[i % 12]
        background = rounded(padColour(i), context.dp(4).toFloat())
        setOnTouchListener { v, e ->
            when (e.actionMasked) {
                MotionEvent.ACTION_DOWN -> { press(i); v.isPressed = true }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> { release(i); v.isPressed = false }
            }
            true
        }
    }

    private fun padColour(i: Int) = if (i % 12 == 0) 0xFF3A3A3A.toInt() else CONTROL   // the Cs a little lighter

    private fun press(i: Int) {
        if (playing[i]) TonitorBridge.keys(target, base + i, 0)
        playing[i] = true
        TonitorBridge.keys(target, base + i, KeyVelocity.value)
        pads[i].background = rounded(accent, context.dp(4).toFloat())
        pads[i].setTextColor(Color.BLACK)
    }

    private fun release(i: Int) {
        if (playing[i]) TonitorBridge.keys(target, base + i, 0)   // (lets go on every KEYS strip: none sticks)
        playing[i] = false
        pads[i].background = rounded(padColour(i), context.dp(4).toFloat())
        pads[i].setTextColor(Color.WHITE)
    }

    // Everything held let go (the page is left, the app goes to the background).
    fun releaseAll() {
        for (i in 0 until 24) if (playing[i]) release(i)
    }
}
