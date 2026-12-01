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

    override fun draw(c: Canvas, a: RectF) {
        val lw = a.width() / 4f
        for (k in 0 until 4) {
            val l = proj.lfos[k]
            val r = RectF(a.left + k * lw + .5f * u, a.top, a.left + (k + 1) * lw - .5f * u, a.bottom)
            val cx = r.centerX()
            s.panel(c, r, "")
            s.label(c, "LFO ${k + 1}", r.left + 1.2f * u, r.top + 3.4f * u, 2.6f, Theme.text, Paint.Align.LEFT)
            val v = (s.status[30 + k] / 1000f).coerceIn(-1f, 1f)
            val bar = RectF(r.left + 12f * u, r.top + 1.6f * u, r.right - 1.2f * u, r.top + 4f * u)
            s.box(c, bar, Theme.well, .4f)
            s.fill.color = lcol[k]
            val mid = bar.centerX(); val xx = mid + v * bar.width() / 2f
            c.drawRect(min(mid, xx), bar.top, max(mid, xx), bar.bottom, s.fill)
            s.btn(c, RectF(r.left + .6f * u, r.top + 6f * u, r.right - .6f * u, r.top + 11f * u), "~ ${Defs.lfoWaves[l.wave]}", ts = 2f, id = "LW$k") {
                l.wave = (l.wave + 1) % Defs.lfoWaves.size; proj.pushLfo(k) }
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
                val kr = RectF(r.left, dy + 5.5f * u, r.right, dy + 17.5f * u)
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
