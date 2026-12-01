package com.tinystudio.app

import android.graphics.Canvas
import android.graphics.Color
import android.graphics.RectF

/** Mixer: level, pan, sends, mute / solo per track, master returns + bus compressor. Track knobs are p-lockable. */
class MixModule(s: StudioView) : Module(s) {
    override val title = "MIX"

    override fun draw(c: Canvas, a: RectF) {
        val strips = TRACKS + 2   // 8 tracks, master, compressor
        val sw = a.width() / strips
        for (i in 0 until strips) {
            val r = RectF(a.left + i * sw + .3f * u, a.top, a.left + (i + 1) * sw - .3f * u, a.bottom)
            when {
                i < TRACKS -> trackStrip(c, r, i)
                i == TRACKS -> masterStrip(c, r)
                else -> compStrip(c, r)
            }
        }
    }

    private fun knobR(r: RectF, k: Int) = RectF(r.left, r.top + (5f + k * 10.5f) * u, r.right, r.top + (15.5f + k * 10.5f) * u)

    private fun header(c: Canvas, r: RectF, name: String, col: Int, sel: Boolean) {
        s.box(c, r, if (sel) 0xFF262A31.toInt() else Theme.panel, 1f)
        s.fill.color = col; c.drawRoundRect(RectF(r.left, r.top, r.right, r.top + .8f * u), .4f * u, .4f * u, s.fill)
        s.label(c, name, r.centerX(), r.top + 3.6f * u, 2.1f)
    }

    private fun fader(c: Canvas, r: RectF, v: Float, col: Int, peak: Float, master: Boolean, id: String, locked: Boolean, set: (Float) -> Unit, reset: () -> Unit) {
        val f = RectF(r.left + r.width() * .22f, r.top, r.left + r.width() * .6f, r.bottom)
        s.fill.color = Theme.well
        c.drawRoundRect(RectF(f.centerX() - .35f * u, f.top, f.centerX() + .35f * u, f.bottom), .3f * u, .3f * u, s.fill)
        val cy = f.bottom - f.height() * v
        s.fill.color = if (locked) Theme.lock else col
        c.drawRoundRect(RectF(f.left, cy - 1.6f * u, f.right, cy + 1.6f * u), .5f * u, .5f * u, s.fill)
        val gain = v * v * (if (master) 1.25f else 1.6f)
        val db = if (gain < 1e-4f) "-∞" else String.format("%.1f", 20f * kotlin.math.log10(gain))
        s.label(c, db, f.centerX(), cy + .6f * u, 1.6f, Color.BLACK)
        val m = RectF(r.left + r.width() * .68f, f.top, r.left + r.width() * .8f, f.bottom)
        s.fill.color = Theme.well; c.drawRect(m, s.fill)
        val pk = peak.coerceIn(0f, 1.2f)
        s.fill.color = if (pk > .98f) Theme.red else if (pk > .7f) 0xFFF5E663.toInt() else Theme.green
        c.drawRect(m.left, m.bottom - (pk / 1.2f) * m.height(), m.right, m.bottom, s.fill)
        val h = s.hot(RectF(r.left, f.top - u, r.right, f.bottom + u), id)
        h.get = { v }; h.sens = f.height(); h.min = 0f; h.max = 1f; h.set = { nv -> set(nv.coerceIn(0f, 1f)) }; h.reset = reset
    }

    private fun trackStrip(c: Canvas, r: RectF, t: Int) {
        val col = Theme.trackCol[t]
        header(c, r, "${t + 1} ${Defs.machines[proj.tracks[t].machine].short}", col, t == s.selTrack)
        s.hot(RectF(r.left, r.top, r.right, r.top + 5f * u), "MIXSEL$t").tap = { s.selectTrack(t) }
        s.paramKnob(c, knobR(r, 0), t, 13, col)
        s.paramKnob(c, knobR(r, 1), t, 14, col)
        s.paramKnob(c, knobR(r, 2), t, 15, col)
        val fr = RectF(r.left, r.top + 38f * u, r.right, r.bottom - 8f * u)
        fader(c, fr, s.paramValue(t, 12), col, s.status[19 + t] / 1000f, false, "FAD$t", s.lockedHere(t, 12), { s.setParam(t, 12, it) }, { s.resetParam(t, 12) })
        val td = proj.tracks[t]
        s.btn(c, RectF(r.left + .4f * u, r.bottom - 6.5f * u, r.centerX() - .3f * u, r.bottom - .8f * u), "M", td.mute, onCol = Theme.red, ts = 2f, id = "MM$t") {
            td.mute = !td.mute; Native.setMute(t, td.mute) }
        s.btn(c, RectF(r.centerX() + .3f * u, r.bottom - 6.5f * u, r.right - .4f * u, r.bottom - .8f * u), "S", td.solo, onCol = 0xFFF5E663.toInt(), ts = 2f, id = "MS$t") {
            td.solo = !td.solo; Native.setSolo(t, td.solo) }
    }

    private fun masterKnob(c: Canvas, r: RectF, i: Int, col: Int, label: String? = null) {
        val v = proj.master[i]
        s.knob(c, r, label ?: proj.masterParamName(i), v, proj.formatMasterParam(i, v), col, "MP$i", reset = { setM(i, proj.masterParamDefault(i)) }) { setM(i, it) }
    }
    private fun setM(i: Int, v: Float) { proj.master[i] = v; Native.setMaster(i, v) }

    private fun masterStrip(c: Canvas, r: RectF) {
        header(c, r, "MASTER", Theme.blue, false)
        masterKnob(c, knobR(r, 0), 3, Theme.blue, "Dly Lvl")
        masterKnob(c, knobR(r, 1), 6, Theme.blue, "Rev Lvl")
        masterKnob(c, knobR(r, 2), 7, Theme.blue, "Drive")
        val fr = RectF(r.left, r.top + 38f * u, r.right, r.bottom - 8f * u)
        fader(c, fr, proj.master[8], Theme.blue, s.status[18] / 1000f, true, "FADM", false, { setM(8, it) }, { setM(8, Defs.masterDefaults[8]) })
        s.label(c, "delay + reverb in FX", r.centerX(), r.bottom - 3f * u, 1.5f, Theme.sub)
    }

    private fun compStrip(c: Canvas, r: RectF) {
        header(c, r, "PUMP", Theme.orange, false)
        for ((k, i) in listOf(9, 10, 11, 12).withIndex())
            masterKnob(c, RectF(r.left, r.top + (5f + k * 10.5f) * u, r.right, r.top + (15.5f + k * 10.5f) * u), i, Theme.orange)
        val gr = s.status[29] / 100f
        val bar = RectF(r.left + u, r.top + 49f * u, r.right - u, r.bottom - 4f * u)
        s.box(c, bar, Theme.well, .5f)
        val frac = (gr / 24f).coerceIn(0f, 1f)
        s.fill.color = if (proj.master[12] > .001f) Theme.orange else Theme.dim
        c.drawRect(bar.left, bar.top, bar.right, bar.top + bar.height() * frac, s.fill)
        s.label(c, String.format("GR -%.1f dB", gr), r.centerX(), r.bottom - 1.2f * u, 1.7f)
    }
}
