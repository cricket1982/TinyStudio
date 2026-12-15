package com.tinystudio.app

import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF

/** Effects: the master chain (delay, reverb, 4 insert slots) and the performance FX pads with an XY filter. */
class FxModule(s: StudioView) : Module(s) {
    override val title = "FX"
    override fun badge() = proj.mfxType.any { it > 0 } || fxState.any { it }
    private var view = 0            // 0 chain, 1 perform
    private var latch = false
    private var edit = false
    private val fxState = BooleanArray(32)
    private var fx = .5f; private var fy = .2f

    fun releaseFx() { for (i in 0 until 32) if (fxState[i]) setOn(i, false) }
    private fun setOn(i: Int, on: Boolean) { fxState[i] = on; Native.setFx(i, on) }

    override fun draw(c: Canvas, a: RectF) {
        val hb = a.top + 5f * u
        s.btn(c, RectF(a.left, a.top, a.left + 14f * u, hb), "MASTER CHAIN", view == 0, onCol = Theme.tab, ts = 1.9f) { view = 0 }
        s.btn(c, RectF(a.left + 14.5f * u, a.top, a.left + 28.5f * u, hb), "PERFORM", view == 1, onCol = Theme.tab, ts = 1.9f) { view = 1 }
        val body = RectF(a.left, hb + u, a.right, a.bottom)
        if (view == 0) chain(c, body, RectF(a.left + 30f * u, a.top, a.right, hb)) else perform(c, body, RectF(a.left + 30f * u, a.top, a.right, hb))
    }

    private fun mKnob(c: Canvas, r: RectF, i: Int, col: Int, label: String) {
        val v = proj.master[i]
        s.knob(c, r, label, v, proj.formatMasterParam(i, v), col, "FXM$i", reset = { proj.master[i] = proj.masterParamDefault(i); Native.setMaster(i, proj.master[i]) }) {
            proj.master[i] = it; Native.setMaster(i, it) }
    }

    private fun chain(c: Canvas, a: RectF, hdr: RectF) {
        s.label(c, "Sends from MIX feed delay + reverb • the four slots process the whole mix in order", hdr.left, hdr.top + 3.3f * u, 1.8f, Theme.sub, Paint.Align.LEFT)
        // widths: echo 1.6, reverb .75, four slots .9 each
        val unit = a.width() / 5.95f
        val slot0 = a.left + 2.35f * unit
        run {
            val r = RectF(a.left + .4f * u, a.top, a.left + 1.6f * unit - .4f * u, a.bottom)
            s.panel(c, r, "Send echo", Theme.blue)
            val model = Defs.echoModels[(proj.master[13] * (Defs.echoModels.size - .01f)).toInt().coerceIn(0, Defs.echoModels.size - 1)]
            val half = r.width() / 2f
            s.btn(c, RectF(r.left + .6f * u, r.top + 4f * u, r.left + half - .3f * u, r.top + 10f * u), "$model ▾", true, onCol = Theme.blue, ts = 2f, id = "ECHOM") {
                app.pickFromList("Echo model", Defs.echoModels) { k -> proj.master[13] = (k + .5f) / Defs.echoModels.size; Native.setMaster(13, proj.master[13]); s.invalidate() }
            }
            val dub = fxState[8]
            s.btn(c, RectF(r.left + half + .3f * u, r.top + 4f * u, r.right - .6f * u, r.top + 10f * u), "DUB THROW", dub, onCol = Theme.lock, ts = 1.9f, id = "ECHOT") {
                setOn(8, !dub) }
            val ks = listOf(0 to "Time", 1 to "Feedbk", 2 to "Tone", 3 to "Level", 14 to "Wow", 15 to "Age", 32 to "Spread", 33 to "Drive")
            val kh = (r.bottom - r.top - 11f * u) / 3f
            val kw = r.width() / 3f
            for ((n, k) in ks.withIndex()) {
                val kr = RectF(r.left + (n % 3) * kw, r.top + 11f * u + (n / 3) * kh, r.left + (n % 3 + 1) * kw, r.top + 11f * u + (n / 3 + 1) * kh)
                mKnob(c, kr, k.first, Theme.blue, k.second)
            }
            s.label(c, s.fitText("Tape bends pitch when Time moves · Feedbk past 90% runs away", kw * 1.05f, 1.45f),
                r.left + 2f * kw + kw / 2, r.top + 11f * u + 2.55f * kh, 1.45f, Theme.sub)
        }
        run {
            val r = RectF(a.left + 1.6f * unit + .4f * u, a.top, slot0 - .4f * u, a.bottom)
            s.panel(c, r, "Reverb", Theme.teal)
            val kh = (r.height() - 4f * u) / 3f
            for ((n, k) in listOf(4 to "Size", 5 to "Damp", 6 to "Level").withIndex())
                mKnob(c, RectF(r.left, r.top + 3.5f * u + n * kh, r.right, r.top + 3.5f * u + (n + 1) * kh), k.first, Theme.teal, k.second)
        }
        for (k in 0 until 4) {
            val r = RectF(slot0 + k * .9f * unit + .4f * u, a.top, slot0 + (k + 1) * .9f * unit - .4f * u, a.bottom)
            s.panel(c, r, "Slot ${k + 1}", Theme.teal)
            val ty = proj.mfxType[k]
            s.btn(c, RectF(r.left + .6f * u, r.top + 4f * u, r.right - .6f * u, r.top + 10f * u), Defs.inserts[ty].name, ty > 0, onCol = Theme.teal, ts = 2.1f, id = "MFX$k") {
                app.chooseMasterFx(k) { s.invalidate() } }
            if (ty == 0) { s.label(c, "tap above to add an effect", r.centerX(), r.top + 20f * u, 1.8f, Theme.dim); continue }
            val kh = (r.bottom - r.top - 11f * u) / 4f
            var n = 0
            for (j in 0..6) {
                val i = Defs.insIndex(k, j)
                val name = proj.masterParamName(i)
                if (name.isEmpty()) continue
                val kr = RectF(r.left + (n % 2) * r.width() / 2, r.top + 11f * u + (n / 2) * kh, r.left + (n % 2 + 1) * r.width() / 2, r.top + 11f * u + (n / 2 + 1) * kh)
                mKnob(c, kr, i, Theme.teal, name.substringAfter(' '))
                n++
            }
        }
    }

    private fun perform(c: Canvas, a: RectF, hdr: RectF) {
        s.btn(c, RectF(hdr.left, hdr.top, hdr.left + 10f * u, hdr.bottom), "LATCH", latch, onCol = Theme.lock, ts = 1.9f) { latch = !latch; if (!latch) releaseFx() }
        s.btn(c, RectF(hdr.left + 10.5f * u, hdr.top, hdr.left + 20.5f * u, hdr.bottom), "ALL OFF", ts = 1.9f) { releaseFx() }
        s.btn(c, RectF(hdr.left + 21f * u, hdr.top, hdr.left + 31f * u, hdr.bottom), "EDIT", edit, onCol = Theme.lock, ts = 1.9f) { edit = !edit; if (edit) releaseFx() }
        s.label(c, if (edit) "EDIT: tap a pad to choose its effect" else if (latch) "Latch: tap to toggle" else "Hold a pad to apply it",
            hdr.left + 32f * u, hdr.top + 3.3f * u, 1.8f, Theme.sub, Paint.Align.LEFT)
        // XY filter
        val xy = RectF(a.left, a.top, a.left + a.width() * .38f, a.bottom)
        val on = fxState[11]
        s.box(c, xy, if (on) 0xFF2A2F38.toInt() else Theme.panel, 1f)
        s.stroke.strokeWidth = 2f; s.stroke.color = Theme.dim
        c.drawLine(xy.centerX(), xy.top, xy.centerX(), xy.bottom, s.stroke)
        s.label(c, "◀ LOW-PASS", xy.left + xy.width() * .25f, xy.bottom - 1.5f * u, 2f, Theme.sub)
        s.label(c, "HIGH-PASS ▶", xy.left + xy.width() * .75f, xy.bottom - 1.5f * u, 2f, Theme.sub)
        s.label(c, "FILTER  •  up = resonance", xy.centerX(), xy.top + 3f * u, 2f, Theme.sub)
        if (on) {
            val px = xy.left + xy.width() * fx; val py = xy.bottom - xy.height() * fy
            s.stroke.color = Theme.blue; s.stroke.strokeWidth = 3f
            c.drawLine(px, xy.top, px, xy.bottom, s.stroke); c.drawLine(xy.left, py, xy.right, py, s.stroke)
            s.fill.color = Theme.blue; c.drawCircle(px, py, 2f * u, s.fill)
        }
        val h = s.hot(xy, "FXXY")
        h.press = { _, _, _ -> if (latch && fxState[11]) setOn(11, false) else setOn(11, true); null }
        h.xy = { x, y -> fx = ((x - xy.left) / xy.width()).coerceIn(0f, 1f); fy = ((xy.bottom - y) / xy.height()).coerceIn(0f, 1f); Native.setFxXY(fx, fy) }
        h.release = { _, _, _ -> if (!latch) setOn(11, false) }
        // pads
        val gx = xy.right + 1.5f * u
        val pw = (a.right - gx) / 4f; val ph = a.height() / 3f
        for (i in 0 until 12) {
            val r = RectF(gx + (i % 4) * pw + .4f * u, a.top + (i / 4) * ph + .4f * u, gx + (i % 4 + 1) * pw - .4f * u, a.top + (i / 4 + 1) * ph - .4f * u)
            val id = proj.fxSlots[i]
            val hp = s.hot(r, "FXP$i")
            if (edit) { hp.tap = { app.chooseFxSlot(i) { nid -> if (id >= 0 && fxState[id]) setOn(id, false); proj.fxSlots[i] = nid; s.invalidate() } } }
            if (id < 0) {
                s.stroke.strokeWidth = 2f; s.stroke.color = Theme.dim; c.drawRoundRect(r, 1.2f * u, 1.2f * u, s.stroke)
                s.label(c, if (edit) "+ add" else "empty", r.centerX(), r.centerY() + .7f * u, 2f, Theme.dim)
                continue
            }
            val onp = fxState[id]
            s.fill.color = Defs.fxColor(id); s.fill.alpha = if (onp) 255 else 55
            c.drawRoundRect(r, 1.2f * u, 1.2f * u, s.fill); s.fill.alpha = 255
            if (edit) { s.stroke.strokeWidth = .4f * u; s.stroke.color = Theme.lock; c.drawRoundRect(r, 1.2f * u, 1.2f * u, s.stroke) }
            val lines = Defs.fxName(id).split("\n")
            for ((k, ln) in lines.withIndex()) s.label(c, ln, r.centerX(), r.centerY() + (k - (lines.size - 1) / 2f) * 2.8f * u + .8f * u, 2.3f, if (onp) Color.BLACK else Theme.text)
            if (!edit) {
                hp.press = { _, _, _ -> if (latch) setOn(id, !fxState[id]) else setOn(id, true); null }
                hp.release = { _, _, _ -> if (!latch) setOn(id, false) }
            }
        }
    }
}
