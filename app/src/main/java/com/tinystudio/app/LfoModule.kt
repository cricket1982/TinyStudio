package com.tinystudio.app

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt

/** Four global LFOs (synced or free), each with three destinations anywhere in the studio. Also usable as mod-matrix sources. */
class LfoModule(s: StudioView) : Module(s) {
    override val title = "LFO"
    override fun badge() = proj.lfos.any { l -> l.dest.indices.any { l.dest[it] >= 0 && l.depth[it] != 0f } }
    private val lcol = intArrayOf(0xFFFF7AC8.toInt(), 0xFF4FD6C8.toInt(), 0xFFF5E663.toInt(), 0xFFA884FF.toInt())

    private val view = FloatArray(20)
    private val hist = Array(4) { FloatArray(96) }
    private val histPos = IntArray(4)

    /** one cycle of the wave (or recent history for the random shapes), with the current position */
    private fun drawWave(c: Canvas, r: RectF, k: Int, wave: Int, phase: Float, value: Float) {
        s.box(c, r, Theme.well, .4f)
        val midY = r.centerY(); val hh = r.height() / 2f - .4f * u
        s.stroke.strokeWidth = .12f * u; s.stroke.color = Theme.panel3
        c.drawLine(r.left, midY, r.right, midY, s.stroke)
        s.stroke.strokeWidth = .28f * u; s.stroke.color = lcol[k]
        if (wave >= 5) {
            // S&H / smooth random: show what it has been doing
            val h = hist[k]; val n = h.size
            var px = r.left; var py = midY - h[histPos[k] % n] * hh
            for (j in 1 until n) {
                val x = r.left + r.width() * j / (n - 1); val y = midY - h[(histPos[k] + j) % n] * hh
                c.drawLine(px, py, x, y, s.stroke); px = x; py = y
            }
            s.fill.color = lcol[k]; c.drawCircle(r.right - .3f * u, midY - value * hh, .55f * u, s.fill)
            return
        }
        fun w(f: Float): Float = when (wave) {
            0 -> kotlin.math.sin(2f * Math.PI.toFloat() * f)
            1 -> 1f - 4f * abs(f - .5f)
            2 -> 2f * f - 1f
            3 -> 1f - 2f * f
            else -> if (f < .5f) 1f else -1f
        }
        val steps = 48
        var px = r.left; var py = midY - w(0f) * hh
        for (j in 1..steps) {
            val f = j / steps.toFloat(); val x = r.left + r.width() * f
            var y = midY - w(minOf(f, .9999f)) * hh
            if (wave == 4 && j == steps / 2) { c.drawLine(px, py, x, py, s.stroke); px = x }   // square edge
            if ((wave == 2 || wave == 3) && j == steps) y = midY - w(.9999f) * hh
            c.drawLine(px, py, x, y, s.stroke); px = x; py = y
        }
        val dx = r.left + r.width() * phase
        s.stroke.strokeWidth = .15f * u; s.stroke.color = Theme.text
        c.drawLine(dx, r.top, dx, r.bottom, s.stroke)
        s.fill.color = Theme.text; c.drawCircle(dx, midY - value * hh, .55f * u, s.fill)
    }

    /** where the destination's knob is set (tick) and what it is receiving right now (bar); hitting an end shows red */
    private fun drawResult(c: Canvas, r: RectF, k: Int, base: Float, now: Float) {
        s.box(c, r, Theme.well, .3f)
        if (now < 0f) return
        val pinned = now >= .995f || now <= .005f
        s.fill.color = if (pinned) 0xFFFF5A5A.toInt() else lcol[k]
        val x0 = r.left + r.width() * base.coerceIn(0f, 1f); val x1 = r.left + r.width() * now.coerceIn(0f, 1f)
        c.drawRect(min(x0, x1), r.top + .15f * u, max(max(x0, x1), min(x0, x1) + .3f * u), r.bottom - .15f * u, s.fill)
        s.fill.color = Theme.text
        c.drawRect(x0 - .12f * u, r.top - .2f * u, x0 + .12f * u, r.bottom + .2f * u, s.fill)
    }

    private fun baseOf(dest: Int): Float = when {
        dest < 0 -> 0f
        dest < 1000 -> proj.tracks[dest / DEST_STRIDE].params[dest % DEST_STRIDE]
        else -> proj.master.getOrElse(dest - 1000) { 0f }
    }

    override fun draw(c: Canvas, a: RectF) {
        Native.lfoView(view)
        val lw = a.width() / 4f
        for (k in 0 until 4) {
            val l = proj.lfos[k]
            val r = RectF(a.left + k * lw + .5f * u, a.top, a.left + (k + 1) * lw - .5f * u, a.bottom)
            val cx = r.centerX()
            s.panel(c, r, "")
            s.label(c, "LFO ${k + 1}", r.left + 1.2f * u, r.top + 3.4f * u, 2.6f, Theme.text, Paint.Align.LEFT)
            val v = view[k * 5 + 1].coerceIn(-1f, 1f)
            val ph = view[k * 5].coerceIn(0f, 1f)
            hist[k][histPos[k]] = v; histPos[k] = (histPos[k] + 1) % hist[k].size
            s.btn(c, RectF(r.left + .6f * u, r.top + 6f * u, cx - .3f * u, r.top + 11f * u), "~ ${Defs.lfoWaves[l.wave]}", ts = 1.9f, id = "LW$k") {
                l.wave = (l.wave + 1) % Defs.lfoWaves.size; proj.pushLfo(k) }
            drawWave(c, RectF(cx + .3f * u, r.top + 5.2f * u, r.right - .6f * u, r.top + 11.4f * u), k, l.wave, ph, v)
            s.knob(c, RectF(r.left, r.top + 12f * u, cx, r.top + 25f * u), "Rate", l.rate, Defs.lfoRate(l.sync, l.rate), lcol[k], "LR$k",
                reset = { l.rate = .4f; proj.pushLfo(k) }) { l.rate = it; proj.pushLfo(k) }
            s.btn(c, RectF(cx + .5f * u, r.top + 13f * u, r.right - .6f * u, r.top + 18f * u), if (l.sync) "SYNC" else "FREE", l.sync, onCol = lcol[k], ts = 1.8f, id = "LS$k") {
                l.sync = !l.sync; proj.pushLfo(k) }
            s.btn(c, RectF(cx + .5f * u, r.top + 19.5f * u, r.right - .6f * u, r.top + 24.5f * u), "RETRIG", l.retrig, onCol = lcol[k], ts = 1.8f, id = "LT$k") {
                l.retrig = !l.retrig; proj.pushLfo(k) }
            for (d in 0 until 3) {
                val dy = r.top + (27f + d * 18.5f) * u
                val dest = l.dest[d]
                s.btn(c, RectF(r.left + .6f * u, dy, r.right - .6f * u, dy + 5f * u), "→ " + proj.destName(dest), ts = 1.7f, id = "LD$k.$d") {
                    app.chooseLfoDest(k, d) { s.invalidate() } }
                val kr = RectF(r.left, dy + 6.8f * u, r.right, dy + 17.5f * u)
                if (dest >= 0) drawResult(c, RectF(r.left + 1.2f * u, dy + 5.5f * u, r.right - 1.2f * u, dy + 6.4f * u), k, baseOf(dest), view[k * 5 + 2 + d])
                if (dest >= 0) {
                    val dp = l.depth[d]
                    val vt = if (dp == 0f) "0" else (if (dp > 0) "+" else "") + (dp * 100).roundToInt()
                    s.knob(c, kr, "Depth ${d + 1}", (dp + 1f) / 2f, vt, lcol[k], "LDP$k.$d", bipolar = true,
                        reset = { l.depth[d] = 0f; proj.pushLfo(k) }) { nv -> var dd = nv * 2f - 1f; if (abs(dd) < .02f) dd = 0f; l.depth[d] = dd; proj.pushLfo(k) }
                } else s.label(c, "tap above to assign", kr.centerX(), kr.centerY(), 1.8f, Theme.dim)
            }
        }
    }
}
