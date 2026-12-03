// DetailPage.kt
// Page 2: for the strip chosen, its envelope, its two LFOs and its modulation matrix; for all, the master delay,
// reverb and PERF FX.
package com.example.tonitor

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Color
import android.view.Gravity
import android.view.MotionEvent
import android.widget.GridLayout
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast

@SuppressLint("ViewConstructor")
class DetailPage(context: Context, private val onSelect: (Int) -> Unit) : LinearLayout(context) {

    var strip = 0
        private set
    private var model: StripModel? = null
    private var colour = STRIP_COLOURS[0]

    private val tabs = List(TonitorBridge.STRIPS) { i ->
        context.text("${i + 1}", 18f, STRIP_COLOURS[i], bold = true).apply {
            gravity = Gravity.CENTER
            setOnClickListener { onSelect(i) }
        }
    }
    private val title = context.text("", 16f, Color.WHITE, bold = true)
    private val readout = context.text("", 14f, Color.WHITE)

    // Every fader that belongs to the strip (recoloured when the strip changes).
    private val stripFaders = ArrayList<ParamFader>()

    // Envelope.
    private val envOwn = ToggleButton(context, "OWN ENVELOPE", colour)
    private val env = List(4) { ParamFader(context, true, colour) }

    // LFOs.
    private val lfoShape = List(2) { ChoiceButton(context, 14f) }
    private val lfoMode = List(2) { ChoiceButton(context, 14f) }
    private val lfoRate = List(2) { ParamFader(context, false, colour) }
    private val lfoFade = List(2) { ParamFader(context, false, colour) }

    // Modulation matrix: sources (rows) by destinations (columns); four routes at most.
    private val sources = (1 until TonitorBridge.MOD_SOURCES).toList()   // (0 is OFF)
    private val cells = Array(sources.size) { arrayOfNulls<TextView>(TonitorBridge.MOD_DESTS) }
    private val destHeads = arrayOfNulls<TextView>(TonitorBridge.MOD_DESTS)
    private var slot = -1                                                // the route chosen
    private val route = context.text("tap a square to route a source to a destination", 13f, TEXT_DIM)
    private val amount = ParamFader(context, false, colour)

    // Master.
    private val delay = List(4) { ParamFader(context, true, Color.WHITE) }
    private val reverb = List(4) { ParamFader(context, true, Color.WHITE) }
    private val perfMix = ParamFader(context, false, PERF_COLOUR)
    private val perfAll = ToggleButton(context, "ALL STRIPS", PERF_COLOUR)
    private val perfTrack = ToggleButton(context, "STRIP FX", PERF_COLOUR)
    private val perfMaster = ToggleButton(context, "MASTER FX", PERF_COLOUR)
    private var master: MasterModel? = null

    init {
        orientation = VERTICAL

        // The strips to choose from, and what is chosen.
        val top = LinearLayout(context).apply {
            orientation = HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        top.addView(context.text("STRIP", 13f, TEXT_DIM).apply { setPadding(0, 0, context.dp(8), 0) })
        tabs.forEach { top.addView(it, LayoutParams(context.dp(44), context.dp(40))) }
        top.addView(title.apply { setPadding(context.dp(16), 0, context.dp(16), 0) })
        top.addView(readout, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f))
        addView(top)

        val upper = LinearLayout(context).apply { orientation = HORIZONTAL }
        upper.addView(buildEnvelope().weight(1.1f, marginDp = 4))
        upper.addView(buildLfo(0).weight(1.2f, marginDp = 4))
        upper.addView(buildLfo(1).weight(1.2f, marginDp = 4))
        upper.addView(buildMatrix().weight(3.0f, marginDp = 4))
        addView(upper, LayoutParams(LayoutParams.MATCH_PARENT, 0, 1.25f))

        val lower = LinearLayout(context).apply { orientation = HORIZONTAL }
        lower.addView(buildMasterFaders("DELAY", delay, TonitorBridge.M_DLY_TIME).weight(1f, marginDp = 4))
        lower.addView(buildMasterFaders("REVERB", reverb, TonitorBridge.M_REV_SIZE).weight(1f, marginDp = 4))
        lower.addView(buildPerf().weight(1.3f, marginDp = 4))
        addView(lower, LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f))

        select(0)
    }

    // ---- building ----

    private fun bindStrip(f: ParamFader, p: Int, short: String = Params.abbreviate(Params.stripName[p])) {
        f.setup(Params.stripName[p], short, Params.min(p), Params.max(p), Params.def(p), Params.bipolar(p))
        f.formatter = { v -> Params.format(p, v) }
        f.onChange = { v -> Engine.post { TonitorBridge.set(strip, p, v) } }
        f.onReadout = { t -> readout.text = t ?: "" }
        stripFaders.add(f)
    }

    private fun buildEnvelope(): LinearLayout {
        val box = context.panel("ENVELOPE")
        envOwn.setOnClickListener {
            val on = !envOwn.on
            Engine.post { TonitorBridge.set(strip, TonitorBridge.P_ENV_OWN, if (on) 1 else 0) }
        }
        box.addView(envOwn)
        val row = LinearLayout(context).apply { orientation = HORIZONTAL }
        env.forEachIndexed { j, f ->
            bindStrip(f, TonitorBridge.P_ATTACK + j)
            row.addView(f, LayoutParams(0, LayoutParams.MATCH_PARENT, 1f))
        }
        box.addView(row, LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f).apply { topMargin = context.dp(6) })
        return box
    }

    private fun buildLfo(n: Int): LinearLayout {
        val base = TonitorBridge.P_LFO1_SHAPE + 4 * n
        val box = context.panel("LFO ${n + 1}")
        lfoShape[n].apply {
            choices = Params.choices(base + TonitorBridge.LFO_SHAPE)
            onChoose = { i -> Engine.post { TonitorBridge.set(strip, base + TonitorBridge.LFO_SHAPE, i) } }
        }
        lfoMode[n].apply {
            choices = Params.choices(base + TonitorBridge.LFO_MODE)
            onChoose = { i -> Engine.post { TonitorBridge.set(strip, base + TonitorBridge.LFO_MODE, i) } }
        }
        box.addView(context.text("SHAPE", 11f, TEXT_DIM))
        box.addView(lfoShape[n], LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT))
        box.addView(context.text("MODE", 11f, TEXT_DIM).apply { setPadding(0, context.dp(6), 0, 0) })
        box.addView(lfoMode[n], LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT))
        bindStrip(lfoRate[n], base + TonitorBridge.LFO_RATE, "RATE")
        bindStrip(lfoFade[n], base + TonitorBridge.LFO_FADE, "FADE")
        box.addView(lfoRate[n], LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f))
        box.addView(lfoFade[n], LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f))
        return box
    }

    private fun buildMatrix(): LinearLayout {
        val box = context.panel("MODULATION")
        val grid = GridLayout(context).apply {
            rowCount = sources.size + 1
            columnCount = TonitorBridge.MOD_DESTS + 1
        }
        fun cellParams(row: Int, col: Int, weighted: Boolean) = GridLayout.LayoutParams(
            GridLayout.spec(row, 1f), GridLayout.spec(col, if (weighted) 1f else 0f)
        ).apply {
            width = 0
            height = 0
            setMargins(context.dp(1), context.dp(1), context.dp(1), context.dp(1))
        }
        grid.addView(TextView(context), cellParams(0, 0, false).apply { width = context.dp(70) })
        for (d in 0 until TonitorBridge.MOD_DESTS) {
            val head = context.text("", 10f, TEXT_DIM).apply { gravity = Gravity.CENTER }
            destHeads[d] = head
            grid.addView(head, cellParams(0, d + 1, true))
        }
        sources.forEachIndexed { r, src ->
            grid.addView(context.text(TonitorBridge.valueName(TonitorBridge.P_MODA_SRC, src) ?: "", 11f, TEXT_DIM).apply {
                gravity = Gravity.CENTER_VERTICAL
            }, cellParams(r + 1, 0, false).apply { width = context.dp(70) })
            for (d in 0 until TonitorBridge.MOD_DESTS) {
                val cell = TextView(context).apply {
                    gravity = Gravity.CENTER
                    textSize = 11f
                    setTextColor(Color.WHITE)
                    setOnClickListener { tapCell(src, d) }
                }
                cells[r][d] = cell
                grid.addView(cell, cellParams(r + 1, d + 1, true))
            }
        }
        box.addView(grid, LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f))

        val under = LinearLayout(context).apply {
            orientation = HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(0, context.dp(6), 0, 0)
        }
        under.addView(route, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1.2f))
        amount.setup("AMOUNT", "AMOUNT", -100, 100, 0, true)
        amount.formatter = { signed(it) }
        amount.onChange = { v ->
            val s = slot
            if (s >= 0) Engine.post { TonitorBridge.set(strip, TonitorBridge.P_MODA_SRC + 3 * s + TonitorBridge.MOD_AMT, v) }
        }
        amount.onReadout = { t -> readout.text = t ?: "" }
        stripFaders.add(amount)
        under.addView(amount, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1.6f))
        under.addView(context.button("CLEAR", 12f) { clearRoute() }, LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT).apply {
            marginStart = context.dp(8)
        })
        under.addView(context.button("RANDOM", 12f) {
            slot = -1
            Engine.post { TonitorBridge.modRandom(strip) }
        }, LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT).apply { marginStart = context.dp(6) })
        box.addView(under)
        return box
    }

    private fun buildMasterFaders(name: String, faders: List<ParamFader>, first: Int): LinearLayout {
        val box = context.panel(name)
        val row = LinearLayout(context).apply { orientation = HORIZONTAL }
        faders.forEachIndexed { j, f -> bindMaster(f, first + j); row.addView(f, LayoutParams(0, LayoutParams.MATCH_PARENT, 1f)) }
        box.addView(row, LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f))
        return box
    }

    private fun bindMaster(f: ParamFader, p: Int) {
        val n = Params.masterName[p]
        f.setup(n, Params.abbreviate(n), Params.masterMin(p), Params.masterMax(p), Params.masterDef(p), false)
        f.formatter = { "$it" }
        f.onChange = { v -> Engine.post { TonitorBridge.masterSet(p, v) } }
        f.onReadout = { t -> readout.text = t ?: "" }
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun buildPerf(): LinearLayout {
        val box = context.panel("PERF FX")
        val hold = context.button("HOLD", 18f) {}.apply {
            background = rounded(PERF_COLOUR, context.dp(4).toFloat())
            setOnTouchListener { v, e ->
                when (e.actionMasked) {
                    MotionEvent.ACTION_DOWN -> {
                        v.background = rounded(PERF_HELD, context.dp(4).toFloat())
                        (v as TextView).setTextColor(Color.BLACK)
                        val s = strip
                        Engine.post { TonitorBridge.perf(s, true) }
                    }
                    MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                        v.background = rounded(PERF_COLOUR, context.dp(4).toFloat())
                        (v as TextView).setTextColor(Color.WHITE)
                        val s = strip
                        Engine.post { TonitorBridge.perf(s, false) }
                    }
                }
                true
            }
        }
        val row = LinearLayout(context).apply { orientation = HORIZONTAL }
        row.addView(hold, LayoutParams(0, LayoutParams.MATCH_PARENT, 1f))
        val right = LinearLayout(context).apply {
            orientation = VERTICAL
            setPadding(context.dp(10), 0, 0, 0)
        }
        bindMaster(perfMix, TonitorBridge.M_PERF_MIX)
        right.addView(perfMix)
        val toggles = LinearLayout(context).apply { orientation = HORIZONTAL }
        listOf(perfAll to TonitorBridge.M_PERF_ALL, perfTrack to TonitorBridge.M_PERF_TRACK, perfMaster to TonitorBridge.M_PERF_MASTER)
            .forEach { (b, p) ->
                b.setOnClickListener {
                    val on = !b.on
                    Engine.post { TonitorBridge.masterSet(p, if (on) 1 else 0) }
                }
                toggles.addView(b, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f).apply { marginEnd = context.dp(4) })
            }
        right.addView(toggles)
        right.addView(context.text("Hold: the effects jump to values drawn at random, after the strip's path. Let go: back.", 11f, TEXT_DIM).apply {
            maxLines = 3
            setPadding(0, context.dp(6), 0, 0)
        })
        row.addView(right, LayoutParams(0, LayoutParams.MATCH_PARENT, 2f))
        box.addView(row, LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f))
        return box
    }

    // ---- the matrix ----

    private fun tapCell(src: Int, dest: Int) {
        val m = model ?: return
        val s = m.slotFor(src, dest)
        if (s >= 0) {
            slot = s
            showMatrix(m)
            return
        }
        val free = m.freeSlot()
        if (free < 0) {
            Toast.makeText(context, "All four routes are in use: CLEAR one first", Toast.LENGTH_SHORT).show()
            return
        }
        slot = free
        val base = TonitorBridge.P_MODA_SRC + 3 * free
        val i = strip
        Engine.post {
            TonitorBridge.set(i, base + TonitorBridge.MOD_DST, dest)
            TonitorBridge.set(i, base + TonitorBridge.MOD_AMT, 50)
            TonitorBridge.set(i, base + TonitorBridge.MOD_SRC, src)
        }
    }

    private fun clearRoute() {
        val s = slot
        if (s < 0) return
        val base = TonitorBridge.P_MODA_SRC + 3 * s
        val i = strip
        slot = -1
        Engine.post {
            TonitorBridge.set(i, base + TonitorBridge.MOD_SRC, 0)
            TonitorBridge.set(i, base + TonitorBridge.MOD_AMT, 0)
        }
    }

    private fun showMatrix(m: StripModel) {
        if (slot >= 0 && m.values[TonitorBridge.P_MODA_SRC + 3 * slot] == 0) slot = -1
        for (d in 0 until TonitorBridge.MOD_DESTS) {
            destHeads[d]?.text = Params.abbreviate(m.destName(d))
        }
        sources.forEachIndexed { r, src ->
            for (d in 0 until TonitorBridge.MOD_DESTS) {
                val cell = cells[r][d] ?: continue
                val s = m.slotFor(src, d)
                if (s < 0) {
                    cell.text = ""
                    cell.background = rounded(CONTROL, context.dp(3).toFloat())
                } else {
                    val a = m.amount(s)
                    cell.text = signed(a)
                    val alpha = (60 + 195 * kotlin.math.abs(a) / 100).coerceIn(60, 255)
                    val fill = (alpha shl 24) or (colour and 0xFFFFFF)
                    cell.background = rounded(fill, context.dp(3).toFloat(), Color.WHITE, if (s == slot) context.dp(2) else 0)
                    cell.setTextColor(if (alpha > 150) Color.BLACK else Color.WHITE)
                }
            }
        }
        if (slot >= 0) {
            val base = TonitorBridge.P_MODA_SRC + 3 * slot
            val src = TonitorBridge.valueName(base, m.values[base]) ?: ""
            route.text = "$src  →  ${m.destName(m.values[base + 1])}"
            route.setTextColor(Color.WHITE)
            amount.isEnabled = true
            amount.alpha = 1f
            amount.show(m.amount(slot))
        } else {
            route.text = "tap a square to route a source to a destination"
            route.setTextColor(TEXT_DIM)
            amount.alpha = 0.4f
            amount.show(0)
        }
    }

    // ---- showing ----

    fun select(i: Int) {
        strip = i
        colour = STRIP_COLOURS[i]
        slot = -1
        tabs.forEachIndexed { j, t ->
            t.background = if (j == i) rounded(STRIP_COLOURS[j], context.dp(4).toFloat()) else null
            t.setTextColor(if (j == i) Color.BLACK else STRIP_COLOURS[j])
        }
        stripFaders.forEach { it.fader.accentColor = colour }
        title.setTextColor(colour)
        envOwn.background = rounded(if (envOwn.on) colour else CONTROL, context.dp(4).toFloat())
        model = null
    }

    fun show(m: StripModel) {
        if (m.strip != strip) return
        model = m
        title.text = "${TonitorBridge.ENGINE_NAMES[m.engine]} · ${m.kinds.firstOrNull { it.first == m.kind }?.second ?: ""}"
        val own = m.value(TonitorBridge.P_ENV_OWN) == 1
        envOwn.on = own
        envOwn.background = rounded(if (own) colour else CONTROL, context.dp(4).toFloat())
        env.forEachIndexed { j, f ->
            f.show(m.value(TonitorBridge.P_ATTACK + j))
            f.alpha = if (own) 1f else 0.6f                    // (dimmed: the sound's own, as drawn)
        }
        for (n in 0 until 2) {
            val base = TonitorBridge.P_LFO1_SHAPE + 4 * n
            lfoShape[n].show(m.value(base + TonitorBridge.LFO_SHAPE))
            lfoMode[n].show(m.value(base + TonitorBridge.LFO_MODE))
            lfoRate[n].show(m.value(base + TonitorBridge.LFO_RATE))
            lfoFade[n].show(m.value(base + TonitorBridge.LFO_FADE))
        }
        showMatrix(m)
    }

    fun showMaster(m: MasterModel) {
        master = m
        delay.forEachIndexed { j, f -> f.show(m.values[TonitorBridge.M_DLY_TIME + j]) }
        reverb.forEachIndexed { j, f -> f.show(m.values[TonitorBridge.M_REV_SIZE + j]) }
        perfMix.show(m.values[TonitorBridge.M_PERF_MIX])
        perfAll.on = m.values[TonitorBridge.M_PERF_ALL] == 1
        perfTrack.on = m.values[TonitorBridge.M_PERF_TRACK] == 1
        perfMaster.on = m.values[TonitorBridge.M_PERF_MASTER] == 1
    }
}
