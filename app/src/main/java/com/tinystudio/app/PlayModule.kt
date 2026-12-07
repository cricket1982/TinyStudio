package com.tinystudio.app

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import android.os.SystemClock
import kotlin.math.max

/** Performance surface: big pads / keyboard / slice pads, plus an XY pad that plays any two parameters of the track. */
class PlayModule(s: StudioView) : Module(s) {
    override val title = "PLAY"
    private var mode = -1          // -1 auto, 0 pads, 1 keys, 2 slices
    private val xParam = IntArray(TRACKS) { -1 }
    private val yParam = IntArray(TRACKS) { -1 }
    private var spring = true
    private var sliceBank = 0
    private var touchX = -1f; private var touchY = -1f
    private var activeSlice = -1; private var activeTime = 0L

    private fun autoMode() = when (s.def.kind) { Kind.SYNTH, Kind.GRAIN -> 1; Kind.SLICER -> 2; else -> 0 }

    private val xyMachine = IntArray(TRACKS) { -1 }
    private fun defaultXY(t: Int) {
        if (xParam[t] >= 0 && xyMachine[t] == proj.tracks[t].machine) return
        xyMachine[t] = proj.tracks[t].machine
        val secs = Defs.sections(proj.tracks[t].machine)
        val filt = secs.firstOrNull { it.first.startsWith("Filter") || it.first.startsWith("VCFQ") }?.second ?: listOf()
        val all = secs.flatMap { it.second }
        xParam[t] = filt.getOrNull(0) ?: all.getOrElse(0) { 0 }
        yParam[t] = filt.getOrNull(1) ?: all.getOrElse(1) { 1 }
    }

    override fun draw(c: Canvas, a: RectF) {
        val t = s.selTrack
        val col = Theme.trackCol[t]
        defaultXY(t)
        val m = if (mode < 0) autoMode() else mode
        val split = a.left + a.width() * .6f
        // ---- mode bar
        val hb = a.top + 5f * u
        val names = listOf("AUTO", "PADS", "KEYS", "SLICES")
        for (k in 0 until 4) {
            val r = RectF(a.left + k * 10.5f * u, a.top, a.left + k * 10.5f * u + 10f * u, hb)
            s.btn(c, r, names[k], mode == k - 1, onCol = Theme.tab, ts = 1.9f, id = "PM$k") { mode = k - 1 }
        }
        if (m == 1) {
            s.btn(c, RectF(a.left + 44f * u, a.top, a.left + 52f * u, hb), "OCT −", ts = 1.8f) { s.octave = (s.octave - 1).coerceAtLeast(0) }
            s.btn(c, RectF(a.left + 52.5f * u, a.top, a.left + 60.5f * u, hb), "OCT +", ts = 1.8f) { s.octave = (s.octave + 1).coerceAtMost(7) }
        }
        // quick arp switches (full settings on the ARP page)
        val ar = proj.tracks[t].arp
        s.btn(c, RectF(split - 21f * u, a.top, split - 11.5f * u, hb), if (ar.on) "ARP ${Defs.arpRates[ar.rate]}" else "ARP", ar.on, onCol = col, ts = 1.7f, id = "PARP",
            long = { s.switchTo(s.modules.indexOfFirst { it is ArpModule }) }) { ar.on = !ar.on; ar.push(t) }
        s.btn(c, RectF(split - 11f * u, a.top, split - u, hb), "HOLD", ar.hold, onCol = col, ts = 1.7f, id = "PARPH") { ar.hold = !ar.hold; ar.push(t) }
        val surf = RectF(a.left, hb + u, split - u, a.bottom)
        when (m) {
            1 -> {
                val half = (surf.height() - u) / 2
                // two keyboards: the upper one two octaves higher
                s.keyboard(c, RectF(surf.left, surf.top, surf.right, surf.top + half), t, col, 15, (s.octave + 2).coerceAtMost(8))
                s.keyboard(c, RectF(surf.left, surf.bottom - half, surf.right, surf.bottom), t, col, 15, s.octave)
            }
            2 -> slicePads(c, surf)
            else -> {
                val pw = surf.width() / 4f; val ph = surf.height() / 2f
                for (k in 0 until TRACKS) {
                    val cx = k % 4; val cy = k / 4
                    s.pad(c, RectF(surf.left + cx * pw + .5f * u, surf.top + cy * ph + .5f * u, surf.left + (cx + 1) * pw - .5f * u, surf.top + (cy + 1) * ph - .5f * u), k, true)
                }
            }
        }

        // ---- XY expression pad
        val xr = RectF(split, a.top, a.right, a.top + 5f * u)
        val bw = (xr.width() - u) / 3f
        s.btn(c, RectF(xr.left, xr.top, xr.left + bw, xr.bottom), "X: " + proj.paramName(t, xParam[t]), ts = 1.8f, id = "XP") { pick(t, true) }
        s.btn(c, RectF(xr.left + bw + .5f * u, xr.top, xr.left + 2 * bw + .5f * u, xr.bottom), "Y: " + proj.paramName(t, yParam[t]), ts = 1.8f, id = "YP") { pick(t, false) }
        s.btn(c, RectF(xr.left + 2 * bw + u, xr.top, xr.right, xr.bottom), if (spring) "SPRING BACK" else "STAYS", spring, onCol = Theme.lock, ts = 1.7f) { spring = !spring }
        val pad = RectF(split, a.top + 6f * u, a.right, a.bottom)
        s.box(c, pad, Theme.panel, 1f)
        val vx = s.paramValue(t, xParam[t]); val vy = s.paramValue(t, yParam[t])
        val px = pad.left + pad.width() * vx; val py = pad.bottom - pad.height() * vy
        s.stroke.strokeWidth = 2f; s.stroke.color = Theme.dim
        c.drawLine(pad.centerX(), pad.top, pad.centerX(), pad.bottom, s.stroke); c.drawLine(pad.left, pad.centerY(), pad.right, pad.centerY(), s.stroke)
        s.stroke.color = col; s.stroke.strokeWidth = 3f
        c.drawLine(px, pad.top, px, pad.bottom, s.stroke); c.drawLine(pad.left, py, pad.right, py, s.stroke)
        s.fill.color = col; c.drawCircle(px, py, 2.2f * u, s.fill)
        s.label(c, "${proj.paramName(t, xParam[t])} ${proj.formatParam(t, xParam[t], vx)}  ·  ${proj.paramName(t, yParam[t])} ${proj.formatParam(t, yParam[t], vy)}",
            pad.centerX(), pad.bottom - 1.5f * u, 1.9f, Theme.sub)
        if (s.editStep >= 0) s.label(c, "writing p-locks to step ${s.editStep + 1}", pad.centerX(), pad.top + 3f * u, 1.9f, Theme.lock)
        val h = s.hot(pad, "XY")
        h.press = { _, _, _ -> floatArrayOf(s.paramValue(t, xParam[t]), s.paramValue(t, yParam[t])) }
        h.xy = { x, y ->
            s.setParam(t, xParam[t], ((x - pad.left) / pad.width()).coerceIn(0f, 1f))
            s.setParam(t, yParam[t], ((pad.bottom - y) / pad.height()).coerceIn(0f, 1f))
        }
        h.release = { tok, _, _ -> if (spring && tok is FloatArray) { s.setParam(t, xParam[t], tok[0]); s.setParam(t, yParam[t], tok[1]) } }
    }

    private fun pick(t: Int, isX: Boolean) {
        app.chooseTrackParam(t, if (isX) "XY pad: X axis" else "XY pad: Y axis", includeMod = true) { p ->
            if (isX) xParam[t] = p else yParam[t] = p
        }
    }

    private fun slicePads(c: Canvas, r: RectF) {
        val t = s.selTrack
        val n = s.tr.slices.size
        val banks = max(1, (n + 15) / 16)
        if (sliceBank >= banks) sliceBank = 0
        val bh = r.height() / 4f
        for (i in 0 until 4) {
            val has = i < banks
            s.btn(c, RectF(r.left, r.top + i * bh + .3f * u, r.left + 9f * u, r.top + (i + 1) * bh - .3f * u), "${i * 16 + 1}-${i * 16 + 16}",
                i == sliceBank, if (has) Theme.panel2 else Theme.panel, onCol = Theme.trackCol[t], ts = 1.7f, id = "PBANK$i") { if (has) sliceBank = i }
        }
        val pw = (r.width() - 10f * u) / 4f; val ph = r.height() / 4f
        val now = SystemClock.uptimeMillis()
        for (i in 0 until 16) {
            val idx = sliceBank * 16 + i
            val pr = RectF(r.left + 10f * u + (i % 4) * pw + .4f * u, r.top + (i / 4) * ph + .4f * u, r.left + 10f * u + (i % 4 + 1) * pw - .4f * u, r.top + (i / 4 + 1) * ph - .4f * u)
            val exists = idx < n && app.decoded[t] != null
            s.fill.color = if (exists) Theme.trackCol[t] else 0xFF17181B.toInt()
            s.fill.alpha = if (!exists) 255 else if (idx == activeSlice && now - activeTime < 150) 255 else 80
            c.drawRoundRect(pr, u, u, s.fill); s.fill.alpha = 255
            s.label(c, "${idx + 1}", pr.centerX(), pr.centerY() + u, 3f, if (exists) Theme.text else Theme.dim)
            if (exists) {
                val h = s.hot(pr, "PSL$idx")
                h.press = { _, _, t0 -> activeSlice = idx; activeTime = SystemClock.uptimeMillis(); s.noteDown(t, idx, .9f, t0) }
                h.release = { tok, up, cancel -> (tok as? Held)?.let { s.noteUp(it, up, cancel) } }
            }
        }
        if (app.decoded[t] == null) s.label(c, "Load a sample in the SAMPLE module", r.centerX() + 5f * u, r.centerY(), 2.2f, Theme.sub)
    }
}
