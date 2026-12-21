package com.tinystudio.app

import android.annotation.SuppressLint
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.os.SystemClock
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.floor
import kotlin.math.roundToInt

object Theme {
    val trackCol = intArrayOf(
        0xFFFF6B5A.toInt(), 0xFFFFA94D.toInt(), 0xFFF5E663.toInt(), 0xFF6FE07A.toInt(),
        0xFF4FD6C8.toInt(), 0xFF5AA9FF.toInt(), 0xFFA884FF.toInt(), 0xFFFF7AC8.toInt()
    )
    const val bg = 0xFF121316.toInt()
    const val panel = 0xFF1D1F24.toInt()
    const val panel2 = 0xFF272A31.toInt()
    const val panel3 = 0xFF30343D.toInt()
    const val dim = 0xFF4A4E58.toInt()
    const val text = 0xFFE6E6E6.toInt()
    const val sub = 0xFF9AA0AA.toInt()
    const val lock = 0xFFFFD34D.toInt()
    const val accent = 0xFF3D7BFF.toInt()
    const val tab = 0xFFDADDE3.toInt()
    /** TinyStudio's own colour (badge, page tabs, icon) so it never looks like TinyWorkshop's amber */
    const val studio = 0xFF2F5FE0.toInt()
    const val studioTab = 0xFF8FB0FF.toInt()
    const val green = 0xFF6FE07A.toInt()
    const val red = 0xFFFF5050.toInt()
    const val blue = 0xFF5AA9FF.toInt()
    const val teal = 0xFF4FD6C8.toInt()
    const val orange = 0xFFFFA94D.toInt()
    const val well = 0xFF0E0F12.toInt()
}

/**
 * A hit region registered while drawing (immediate-mode UI). Every module redraws its controls each
 * frame, so the controls always match what is on screen, and each module is free to lay itself out.
 */
class Ctl(val r: RectF, val id: String) {
    var tap: (() -> Unit)? = null
    var long: (() -> Unit)? = null
    var get: (() -> Float)? = null           // drag: start value
    var set: ((Float) -> Unit)? = null       // drag: new value (start + distance / sens)
    var sens = 0f                            // pixels per unit of value
    var horizontal = false
    var min = Float.NEGATIVE_INFINITY        // the drag value is kept inside min..max (no dead zone past the ends)
    var max = Float.POSITIVE_INFINITY
    var reset: (() -> Unit)? = null          // double tap
    var xy: ((Float, Float) -> Unit)? = null // absolute finger position while held (from touch down)
    var press: ((Float, Float, Long) -> Any?)? = null
    var release: ((Any?, Long, Boolean) -> Unit)? = null
}

/** Something played on a pad / key / slice (kept per finger so recording can store note lengths). */
class Held(val track: Int, val note: Int, val t0: Long) { var recStep = -1; var recPos = 0.0 }

@SuppressLint("ViewConstructor")
class StudioView(val app: MainActivity) : View(app) {

    val proj get() = app.project

    // ---------------------------------------------------------------- shared state (all modules)
    var selTrack = 0
    var curPattern = 0
    var editStep = -1           // step being p-locked (any module's knobs write locks while set)
    var rec = false
    var fillHeld = false
    var octave = 3
    var playing = false
    val status = IntArray(42)
    private val lastTrig = IntArray(TRACKS)
    val flash = LongArray(TRACKS)
    val heldNotes = HashSet<Int>()
    var lastSynthNote = 48
    var clipboard: PatternData? = null

    // ---------------------------------------------------------------- modules
    val modules: List<Module> = listOf(
        SeqModule(this), PlayModule(this), ArpModule(this), SoundModule(this), SampleModule(this),
        MixModule(this), LfoModule(this), FxModule(this), SongModule(this))
    var current = 0

    // ---------------------------------------------------------------- paint
    var u = 10f
    val fill = Paint(Paint.ANTI_ALIAS_FLAG)
    val stroke = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE }
    val text = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Theme.text; textAlign = Paint.Align.CENTER }
    private val area = RectF()

    val tr get() = proj.tracks[selTrack]
    val def get() = Defs.machines[tr.machine]
    val pat get() = proj.patterns[curPattern]

    override fun onSizeChanged(w: Int, h: Int, ow: Int, oh: Int) { u = h / 100f }

    fun refreshFromEngine() {
        Native.status(status)
        playing = status[0] == 1
        val enginePat = status[1]
        if (playing && enginePat != curPattern && enginePat in 0 until PATTERNS) { curPattern = enginePat; editStep = -1 }
        val now = SystemClock.uptimeMillis()
        for (t in 0 until TRACKS) if (status[10 + t] != lastTrig[t]) { lastTrig[t] = status[10 + t]; flash[t] = now }
        SurgeInfo.poll(proj)
        invalidate()
    }

    // ================================================================ widgets
    private val ctls = ArrayList<Ctl>()
    fun hot(r: RectF, id: String): Ctl = Ctl(RectF(r), id).also { ctls.add(it) }

    fun label(c: Canvas, s: String, x: Float, y: Float, size: Float, col: Int = Theme.text, align: Paint.Align = Paint.Align.CENTER) {
        text.textAlign = align; text.textSize = size * u; text.color = col
        c.drawText(s, x, y, text)
        text.textAlign = Paint.Align.CENTER
    }

    /** set the text size so s fits in maxW (shrinking to 65% at most, then cutting with …); returns what to draw */
    fun fitText(str: String, maxW: Float, size: Float): String {
        text.textSize = size * u
        val w = text.measureText(str)
        if (w <= maxW) return str
        text.textSize = size * u * maxOf(.65f, maxW / w)
        if (text.measureText(str) <= maxW) return str
        var n = str.length
        while (n > 1 && text.measureText(str.substring(0, n) + "…") > maxW) n--
        return str.substring(0, n) + "…"
    }

    fun box(c: Canvas, r: RectF, col: Int, rad: Float = .8f) { fill.color = col; c.drawRoundRect(r, rad * u, rad * u, fill) }

    fun panel(c: Canvas, r: RectF, title: String, col: Int = Theme.sub) {
        box(c, r, Theme.panel, 1f)
        if (title.isNotEmpty()) label(c, title.uppercase(), r.left + 1.2f * u, r.top + 2.6f * u, 1.7f, col, Paint.Align.LEFT)
    }

    fun btn(c: Canvas, r: RectF, label: String, on: Boolean = false, col: Int = Theme.panel2, onCol: Int = Theme.accent, ts: Float = 2.2f,
            id: String = label, long: (() -> Unit)? = null, tap: (() -> Unit)? = null): Ctl {
        fill.color = if (on) onCol else col
        c.drawRoundRect(r, .8f * u, .8f * u, fill)
        text.textSize = ts * u; text.color = if (on) Color.BLACK else Theme.text
        val lines = label.split("\n")
        for ((k, ln) in lines.withIndex())
            c.drawText(ln, r.centerX(), r.centerY() + ts * u * .35f + (k - (lines.size - 1) / 2f) * ts * u * 1.15f, text)
        return hot(r, "B:$id").also { it.tap = tap; it.long = long }
    }

    fun drawKnobArt(c: Canvas, r: RectF, label: String, value: Float, valueText: String, col: Int, active: Boolean = true, locked: Boolean = false,
                    bipolar: Boolean = false) {
        val cx = r.centerX(); val cy = r.top + r.height() * .42f
        val rad = minOf(r.width(), r.height()) * .3f
        stroke.strokeWidth = .9f * u; stroke.strokeCap = Paint.Cap.ROUND
        stroke.color = Theme.panel2
        val oval = RectF(cx - rad, cy - rad, cx + rad, cy + rad)
        c.drawArc(oval, 135f, 270f, false, stroke)
        stroke.color = if (!active) Theme.dim else if (locked) Theme.lock else col
        val v = value.coerceIn(0f, 1f)
        if (bipolar) { val a = 270f * (v - .5f); c.drawArc(oval, 270f, a, false, stroke) }
        else c.drawArc(oval, 135f, 270f * v, false, stroke)
        text.color = if (active) Theme.text else Theme.dim
        fitText(valueText, rad * 2.1f, 2.0f)
        c.drawText(valueText, cx, cy + .75f * u, text)
        text.color = if (locked) Theme.lock else Theme.sub
        val lbl = fitText(label, r.width() - .6f * u, 1.75f)
        c.drawText(lbl, cx, r.bottom - .6f * u, text)
    }

    /** a generic knob: drag up/down, double tap = reset */
    fun knob(c: Canvas, r: RectF, label: String, value: Float, valueText: String, col: Int, id: String,
             bipolar: Boolean = false, locked: Boolean = false, active: Boolean = true,
             reset: (() -> Unit)? = null, long: (() -> Unit)? = null, set: (Float) -> Unit): Ctl {
        drawKnobArt(c, r, label, value, valueText, col, active, locked, bipolar)
        return hot(r, "K:$id").also { k ->
            k.get = { value }; k.set = { v -> set(v.coerceIn(0f, 1f)) }; k.sens = 34f * u; k.reset = reset; k.long = long
            k.min = 0f; k.max = 1f
        }
    }

    // ---------------------------------------------------------------- track params (with p-lock support)
    fun lockedHere(t: Int, i: Int) = editStep >= 0 && t == selTrack && pat.steps[t][editStep].lock[i] >= 0f
    fun paramValue(t: Int, i: Int): Float {
        if (editStep >= 0 && t == selTrack) { val l = pat.steps[t][editStep].lock[i]; if (l >= 0f) return l }
        return proj.tracks[t].params[i]
    }
    fun setParam(t: Int, i: Int, v: Float) {
        val nv = v.coerceIn(0f, 1f)
        if (editStep >= 0 && t == selTrack) {
            pat.steps[t][editStep].lock[i] = nv
            Native.setLock(curPattern, t, editStep, i, nv)
        } else { proj.tracks[t].params[i] = nv; Native.setParam(t, i, nv) }
    }
    fun resetParam(t: Int, i: Int) {
        if (editStep >= 0 && t == selTrack) { pat.steps[t][editStep].lock[i] = -1f; Native.setLock(curPattern, t, editStep, i, -1f) }
        else setParam(t, i, proj.paramDefault(t, i))
    }
    fun isBipolar(t: Int, i: Int): Boolean {
        val m = proj.tracks[t].machine
        return i == 13 || i in 52..59 || (m == SERGE && i in listOf(5, 32, 33, 34)) || (m == SURGEXT && (i < 12 || i in 24..30)) ||
            (m == COMPLEX && i in listOf(5, 29, 30, 31, 35, 36)) || (m == SLOPES && i in listOf(9, 32, 33, 34)) ||
            (m == PLAITS && i in listOf(8, 9, 10, 27))
    }

    /** a knob bound to a track parameter: writes a p-lock while a step is being edited */
    fun paramKnob(c: Canvas, r: RectF, t: Int, i: Int, col: Int, labelOverride: String? = null): Ctl? {
        val name = labelOverride ?: proj.paramName(t, i)
        if (name.isEmpty()) return null
        val v = paramValue(t, i)
        val locked = lockedHere(t, i)
        return knob(c, r, name, v, proj.formatParam(t, i, v), col, "P$t.$i", isBipolar(t, i), locked,
            reset = { resetParam(t, i) },
            long = if (editStep >= 0 && t == selTrack) ({ resetParam(t, i) }) else null) { setParam(t, i, it) }
    }

    // ================================================================ playing + recording (shared by modules)
    fun padNote(t: Int) = when (Defs.machines[proj.tracks[t].machine].kind) { Kind.SYNTH, Kind.GRAIN -> 48; Kind.SLICER -> 0; else -> 60 }

    private val recPass = Array(TRACKS) { LongArray(MAX_STEPS) { Long.MIN_VALUE } }
    private val liveHeld = ArrayList<Held>()

    fun noteDown(track: Int, note: Int, vel: Float, t0: Long): Held {
        Native.noteOn(track, note, vel)
        val h = Held(track, note, t0)
        if (editStep >= 0 && track == selTrack) {
            val s = pat.steps[track][editStep]
            if (liveHeld.any { it.track == track }) s.addNote(note) else { s.note = note; s.clearExtra() }
            s.on = true; proj.pushStepFields(curPattern, track, editStep)
        } else recordHit(h, vel)
        liveHeld.add(h)
        return h
    }

    fun noteUp(h: Held, upTime: Long, cancel: Boolean) {
        liveHeld.remove(h)
        Native.noteOff(h.track, h.note)
        if (h.recStep < 0 || cancel) return
        val mult = 1 shl proj.patterns[curPattern].res[h.track]
        val held = (app.posAt(if (upTime > 0) upTime else SystemClock.uptimeMillis()) - h.recPos) * mult
        if (held <= 0) return
        val s = proj.patterns[curPattern].steps[h.track][h.recStep]
        s.len = ((held * 4).roundToInt() / 4f).coerceIn(.25f, 16f)
        proj.pushStepFields(curPattern, h.track, h.recStep)
    }

    /** live recording: quantise to the nearest step, keep the offset as micro-timing */
    private fun recordHit(h: Held, vel: Float) {
        if (!rec || !playing) return
        val track = h.track; val note = h.note
        val p = curPattern
        val len = proj.patterns[p].len[track]
        val mult = 1 shl proj.patterns[p].res[track]
        val pos16 = app.posAt(h.t0)
        val tpos = pos16 * mult
        val sw = (proj.swing.coerceIn(50f, 75f) / 100.0 * 2.0 - 1.0)
        fun playsAt(k: Long) = k + if (k % 2L == 1L) sw else 0.0
        val k0 = floor(tpos).toLong()
        var k = maxOf(0L, k0)
        for (cnd in longArrayOf(k0 - 1, k0, k0 + 1)) if (cnd >= 0 && abs(tpos - playsAt(cnd)) < abs(tpos - playsAt(k))) k = cnd
        val q = app.recQuant
        val micro = ((tpos - playsAt(k)) * 24.0 * (1.0 - q)).roundToInt().coerceIn(-12, 12)
        var idx = (k % len).toInt()
        val pass = k / len
        var group = false
        for (o in liveHeld) if (o.recStep >= 0 && o.track == track && abs(h.t0 - o.t0) < 120) { idx = o.recStep; group = true }
        val s = proj.patterns[p].steps[track][idx]
        val poly = Defs.machines[proj.tracks[track].machine].kind != Kind.DRUM
        if (poly && s.on && (group || recPass[track][idx] == pass)) s.addNote(note)
        else {
            s.on = true; s.note = note; s.vel = (vel * 127).roundToInt().coerceIn(1, 127); s.micro = micro
            s.len = 1f; s.prob = 100; s.cond = 0; s.ratchet = 1; s.clearExtra()
        }
        recPass[track][idx] = pass
        proj.pushStepFields(p, track, idx)
        if (!group) Native.skipStep(track, k)
        h.recStep = idx; h.recPos = pos16
    }

    // ---------------------------------------------------------------- keyboard (shared drawing)
    fun keyboard(c: Canvas, r: RectF, track: Int, col: Int, whites: Int = 15, oct: Int = octave) {
        val base = (oct + 1) * 12
        val ww = r.width() / whites
        val ws = intArrayOf(0, 2, 4, 5, 7, 9, 11)
        for (k in 0 until whites) {
            val note = base + (k / 7) * 12 + ws[k % 7]
            val kr = RectF(r.left + k * ww + 2, r.top, r.left + (k + 1) * ww - 2, r.bottom)
            box(c, kr, if (note in heldNotes) col else 0xFFDADDE3.toInt(), .6f)
            if (note % 12 == 0) label(c, Defs.noteName(note), kr.centerX(), kr.bottom - 1.2f * u, 1.8f, 0xFF444444.toInt())
        }
        for (k in 0 until whites - 1) {
            val semi = ws[k % 7]
            if (semi == 4 || semi == 11) continue
            val note = base + (k / 7) * 12 + semi + 1
            val cx = r.left + (k + 1) * ww
            box(c, RectF(cx - ww * .32f, r.top, cx + ww * .32f, r.top + r.height() * .6f), if (note in heldNotes) col else 0xFF22252B.toInt(), .5f)
        }
        val k = hot(r, "KEYS$track.$oct")
        k.press = { x, y, t0 ->
            val n = keyAt(r, x, y, whites, oct)
            heldNotes.add(n); lastSynthNote = n
            noteDown(track, n, velFromY(y, r), t0)
        }
        k.release = { tok, up, cancel -> (tok as? Held)?.let { heldNotes.remove(it.note); noteUp(it, up, cancel) } }
    }

    fun keyAt(r: RectF, x: Float, y: Float, whites: Int, oct: Int): Int {
        val base = (oct + 1) * 12
        val ww = r.width() / whites
        val ws = intArrayOf(0, 2, 4, 5, 7, 9, 11)
        if (y < r.top + r.height() * .6f) {
            for (k in 0 until whites - 1) {
                val semi = ws[k % 7]
                if (semi == 4 || semi == 11) continue
                if (abs(x - (r.left + (k + 1) * ww)) < ww * .32f) return base + (k / 7) * 12 + semi + 1
            }
        }
        val k = ((x - r.left) / ww).toInt().coerceIn(0, whites - 1)
        return base + (k / 7) * 12 + ws[k % 7]
    }

    fun velFromY(y: Float, r: RectF) = (0.35f + 0.65f * ((y - r.top) / r.height()).coerceIn(0f, 1f))

    /** a pad that plays a track (drum pad) */
    fun pad(c: Canvas, r: RectF, t: Int, big: Boolean) {
        val age = SystemClock.uptimeMillis() - flash[t]
        fill.color = Theme.trackCol[t]; fill.alpha = if (age < 100) 255 else 70
        c.drawRoundRect(r, 1.2f * u, 1.2f * u, fill); fill.alpha = 255
        if (t == selTrack) { stroke.strokeWidth = .35f * u; stroke.color = Theme.trackCol[t]; c.drawRoundRect(r, 1.2f * u, 1.2f * u, stroke) }
        label(c, "${t + 1}", r.centerX(), r.top + (if (big) 5f else 3.6f) * u, if (big) 3.2f else 2.2f)
        val m = Defs.machines[proj.tracks[t].machine]
        label(c, if (big) m.name else m.short, r.centerX(), r.top + (if (big) 9f else 6.4f) * u, if (big) 2.3f else 1.8f)
        val k = hot(r, "PAD$t")
        k.press = { _, y, t0 -> noteDown(t, padNote(t), velFromY(y, r), t0) }
        k.release = { tok, up, cancel -> (tok as? Held)?.let { noteUp(it, up, cancel) } }
    }

    // ================================================================ drawing
    override fun onDraw(c: Canvas) {
        ctls.clear()
        c.drawColor(Theme.bg)
        drawTop(c)
        area.set(u, 16f * u, width - u, height - u)
        modules[current].draw(c, area)
        if (editStep >= 0) {   // p-lock frame around the module area
            stroke.strokeWidth = .3f * u; stroke.color = Theme.lock
            c.drawRoundRect(RectF(area.left - .5f * u, area.top - .5f * u, area.right + .5f * u, area.bottom + .5f * u), u, u, stroke)
        }
    }

    private fun drawTop(c: Canvas) {
        val w = width.toFloat()
        // row 1: transport, tempo, modules, menu
        val row1 = listOf("APP" to 8f, "PLAY" to 9f, "BPM" to 9f, "SW" to 8f, "|" to 1.2f) +
            modules.indices.map { "M$it" to 7f } + listOf("|" to 1.2f, "MENU" to 7.5f)
        layoutRow(row1, u, 7.2f * u, w) { id, r ->
            when {
                id == "APP" -> {   // which app this is, in its own colour (TinyWorkshop is amber)
                    fill.color = Theme.studio; c.drawRoundRect(r, .8f * u, .8f * u, fill)
                    label(c, "STUDIO", r.centerX(), r.centerY() - .2f * u, 2.1f, Color.WHITE)
                    label(c, "groovebox", r.centerX(), r.centerY() + 2.1f * u, 1.4f, 0xFFD5E0FF.toInt())
                }
                id == "PLAY" -> btn(c, r, if (playing) "■ STOP" else "▶ PLAY", playing, onCol = Theme.green) { togglePlay() }
                id == "BPM" -> {
                    btn(c, r, "${(proj.bpm * 10).roundToInt() / 10f} BPM")
                    val k = hot(r, "BPM"); k.get = { proj.bpm }; k.sens = .8f * u; k.min = 40f; k.max = 250f
                    k.set = { v -> proj.bpm = v.roundToInt().toFloat().coerceIn(40f, 250f); Native.setBpm(proj.bpm) }
                    k.reset = { app.editBpm() }
                }
                id == "SW" -> {
                    btn(c, r, "SW ${proj.swing.roundToInt()}%")
                    val k = hot(r, "SWING"); k.get = { proj.swing }; k.sens = 1.5f * u; k.min = 50f; k.max = 75f
                    k.set = { v -> proj.swing = v.roundToInt().toFloat().coerceIn(50f, 75f); Native.setSwing(proj.swing) }
                    k.reset = { proj.swing = 50f; Native.setSwing(50f) }
                }
                id.startsWith("M") && id != "MENU" -> {
                    val i = id.substring(1).toInt()
                    val m = modules[i]
                    btn(c, r, m.title + if (m.badge()) " ●" else "", i == current, onCol = Theme.studioTab, ts = 2.1f) { switchTo(i) }
                }
                id == "MENU" -> btn(c, r, "☰ MENU") { app.mainMenu() }
            }
        }
        // row 2: tracks, patterns, lock chip, fill, rec
        val row2 = (0 until TRACKS).map { "T$it" to 11f } + listOf("|" to 1.2f) + (0 until PATTERNS).map { "P$it" to 4.4f } +
            listOf("|" to 1.2f, "LOCK" to 10f, "FILL" to 6.5f, "REC" to 7f)
        layoutRow(row2, 8f * u, 14.6f * u, w) { id, r ->
            when {
                id.startsWith("T") -> trackChip(c, r, id.substring(1).toInt())
                id.startsWith("P") -> {
                    val p = id.substring(1).toInt()
                    val queued = app.queuedPattern == p && p != curPattern
                    btn(c, r, "${'A' + p}", p == curPattern, if (queued) 0xFF5A4A1A.toInt() else Theme.panel2) { selectPattern(p) }
                }
                id == "LOCK" -> if (editStep >= 0) btn(c, r, "LOCK S${editStep + 1} ✕", true, onCol = Theme.lock, ts = 1.9f) { editStep = -1 }
                    else { box(c, r, Theme.panel); label(c, "no p-lock", r.centerX(), r.centerY() + .6f * u, 1.7f, Theme.dim) }
                id == "FILL" -> {
                    btn(c, r, "FILL", fillHeld, onCol = Theme.lock)
                    val k = hot(r, "FILL")
                    k.press = { _, _, _ -> fillHeld = true; Native.setFill(true); null }
                    k.release = { _, _, _ -> fillHeld = false; Native.setFill(false) }
                }
                id == "REC" -> btn(c, r, "● REC", rec, onCol = Theme.red) { rec = !rec; Native.setClick(rec && app.clickOn) }
            }
        }
    }

    private fun layoutRow(spec: List<Pair<String, Float>>, top: Float, bottom: Float, w: Float, f: (String, RectF) -> Unit) {
        val total = spec.sumOf { it.second.toDouble() }.toFloat()
        val scale = (w - 2 * u) / total
        var x = u
        for ((id, wt) in spec) {
            val bw = wt * scale
            if (id != "|") f(id, RectF(x + .25f * u, top, x + bw - .25f * u, bottom))
            x += bw
        }
    }

    private fun trackChip(c: Canvas, r: RectF, t: Int) {
        val td = proj.tracks[t]
        val sel = t == selTrack
        box(c, r, if (sel) Theme.panel3 else Theme.panel)
        val age = SystemClock.uptimeMillis() - flash[t]
        fill.color = Theme.trackCol[t]; fill.alpha = if (age < 120) 255 else 140
        c.drawRoundRect(RectF(r.left, r.top, r.left + .9f * u, r.bottom), .4f * u, .4f * u, fill); fill.alpha = 255
        if (sel) { stroke.strokeWidth = .3f * u; stroke.color = Theme.trackCol[t]; c.drawRoundRect(r, .8f * u, .8f * u, stroke) }
        val m = Defs.machines[td.machine]
        label(c, "${t + 1} ${m.short}", r.left + 1.6f * u, r.top + r.height() * .45f, 1.9f, if (td.mute) Theme.dim else Theme.text, Paint.Align.LEFT)
        val extra = when (td.machine) {
            SERGE, COMPLEX, SLOPES -> Defs.patchNames(td.machine)[Defs.sergePatch(td.params[0])]
            SURGEXT -> SurgeInfo.current(t)?.name ?: m.name
            PLAITS -> Defs.plaitsModels[Defs.plaitsModel(td.params[0])][0]
            else -> m.name
        }
        label(c, extra.take(12), r.left + 1.6f * u, r.top + r.height() * .85f, 1.4f, Theme.sub, Paint.Align.LEFT)
        val mr = RectF(r.right - 3.6f * u, r.top + .6f * u, r.right - .6f * u, r.bottom - .6f * u)
        val k = hot(r, "TRK$t"); k.tap = { selectTrack(t) }; k.long = { app.chooseMachine(t) }
        btn(c, mr, "M", td.mute, onCol = Theme.red, ts = 1.6f, id = "MUTE$t") { td.mute = !td.mute; Native.setMute(t, td.mute) }
    }

    // ---------------------------------------------------------------- actions
    fun switchTo(i: Int) { if (i != current) { current = i; modules[i].onEnter() } }
    fun selectTrack(t: Int) { if (t != selTrack) editStep = -1; selTrack = t; modules.forEach { it.onTrackChanged() } }
    fun selectPattern(p: Int) {
        app.queuedPattern = p
        Native.queuePattern(p)
        if (!playing) { curPattern = p; editStep = -1 }
    }
    fun togglePlay() {
        if (playing) { Native.halt(); playing = false }
        else { Native.queuePattern(curPattern); app.queuedPattern = curPattern; Native.play(); playing = true }
    }
    fun clearPattern() {
        for (t in 0 until TRACKS) for (i in 0 until MAX_STEPS) pat.steps[t][i].copyFrom(StepData())
        proj.pushPattern(curPattern); editStep = -1
        app.toast("Pattern ${'A' + curPattern} cleared")
    }
    fun clearTrack() {
        for (i in 0 until MAX_STEPS) { pat.steps[selTrack][i].copyFrom(StepData()); proj.pushStep(curPattern, selTrack, i) }
        editStep = -1; app.toast("Track ${selTrack + 1} cleared")
    }
    fun copyPattern() { clipboard = PatternData().also { it.copyFrom(pat) }; app.toast("Pattern ${'A' + curPattern} copied") }
    fun pastePattern() { clipboard?.let { pat.copyFrom(it); proj.pushPattern(curPattern); app.toast("Pasted into ${'A' + curPattern}") } ?: app.toast("Copy a pattern first") }

    fun onMachineChanged() { editStep = -1; modules.forEach { it.onTrackChanged() }; invalidate() }
    fun onProjectLoaded() { editStep = -1; curPattern = 0; modules.forEach { it.onTrackChanged() }; invalidate() }
    fun releaseAll() { modules.filterIsInstance<FxModule>().forEach { it.releaseFx() } }

    // ================================================================ touch
    private class Touch(val ctl: Ctl, val x0: Float, val y0: Float, val start: Float, val t0: Long) {
        var moved = false; var longFired = false; var token: Any? = null
        var value = start; var lastX = x0; var lastY = y0
    }
    /** true while a finger is turning a knob / dragging a value (pages can pause read-backs meanwhile) */
    val dragging: Boolean get() = touches.values.any { it.moved && it.ctl.set != null }
    private val touches = HashMap<Int, Touch>()
    private var lastTapId = ""; private var lastTapTime = 0L
    private val longPress = Runnable { checkLong() }

    private fun checkLong() {
        val now = SystemClock.uptimeMillis()
        for ((_, t) in touches) {
            if (t.moved || t.longFired || now - t.t0 < 380) continue
            val l = t.ctl.long ?: continue
            t.longFired = true; l(); invalidate()
        }
    }

    private fun hit(x: Float, y: Float): Ctl? {
        for (i in ctls.indices.reversed()) { val k = ctls[i]; if (k.r.contains(x, y)) return k }
        return null
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(e: MotionEvent): Boolean {
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                val pi = e.actionIndex
                val x = e.getX(pi); val y = e.getY(pi)
                val k = hit(x, y) ?: return true
                val t = Touch(k, x, y, k.get?.invoke() ?: 0f, e.eventTime)
                touches[e.getPointerId(pi)] = t
                t.token = k.press?.invoke(x, y, e.eventTime)
                k.xy?.invoke(x, y)
                removeCallbacks(longPress); postDelayed(longPress, 400)
            }
            MotionEvent.ACTION_MOVE -> {
                for (pi in 0 until e.pointerCount) {
                    val t = touches[e.getPointerId(pi)] ?: continue
                    val dx = e.getX(pi) - t.x0; val dy = e.getY(pi) - t.y0
                    val x = e.getX(pi); val y = e.getY(pi)
                    if (!t.moved && (abs(dx) > 1.2f * u || abs(dy) > 1.2f * u)) { t.moved = true; t.lastX = x; t.lastY = y }   // start from here: no jump
                    t.ctl.xy?.invoke(x, y)
                    val set = t.ctl.set
                    if (t.moved && set != null && t.ctl.sens > 0f) {
                        // move along the knob's axis to turn it; the further the finger slides off sideways, the finer it gets
                        val along = if (t.ctl.horizontal) x - t.lastX else t.lastY - y
                        val off = if (t.ctl.horizontal) abs(y - t.y0) else abs(x - t.x0)
                        val fine = (1f + off / (5f * u)).coerceAtMost(10f)
                        t.value = (t.value + along / (t.ctl.sens * fine)).coerceIn(t.ctl.min, t.ctl.max)
                        t.lastX = x; t.lastY = y
                        set(t.value)
                    }
                }
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP, MotionEvent.ACTION_CANCEL -> {
                val id = e.getPointerId(e.actionIndex)
                val cancel = e.actionMasked == MotionEvent.ACTION_CANCEL
                touches.remove(id)?.let { up(it, e.eventTime, cancel) }
                if (e.actionMasked != MotionEvent.ACTION_POINTER_UP) {
                    for ((_, rest) in touches) up(rest, e.eventTime, true)
                    touches.clear()
                }
            }
        }
        invalidate()
        return true
    }

    private fun up(t: Touch, upTime: Long, cancel: Boolean) {
        t.ctl.release?.invoke(t.token, upTime, cancel)
        if (cancel || t.moved || t.longFired) return
        val now = SystemClock.uptimeMillis()
        val reset = t.ctl.reset
        // double-tap reset only counts two short, crisp taps (so small nudges on a knob never reset it)
        val crisp = upTime - t.t0 < 220
        if (reset != null && crisp && lastTapId == t.ctl.id && now - lastTapTime < 320) { reset(); lastTapId = ""; return }
        lastTapId = if (crisp) t.ctl.id else ""; lastTapTime = now
        t.ctl.tap?.invoke()
    }
}

/** A module: one page of the studio with its own layout. It draws into the area below the top bar. */
abstract class Module(val s: StudioView) {
    abstract val title: String
    abstract fun draw(c: Canvas, a: RectF)
    open fun badge() = false
    open fun onEnter() {}
    open fun onTrackChanged() {}
    val u get() = s.u
    val app get() = s.app
    val proj get() = s.proj
}
