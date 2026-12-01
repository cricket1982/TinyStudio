package com.tinystudio.app

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt

/** Song mode: a chain of patterns with repeat counts. */
class SongModule(s: StudioView) : Module(s) {
    override val title = "SONG"
    override fun badge() = proj.songMode
    private var sel = 0

    override fun draw(c: Canvas, a: RectF) {
        val hb = a.top + 4.5f * u
        var x = a.left
        fun b(w: Float, label: String, on: Boolean = false, onCol: Int = Theme.accent, long: (() -> Unit)? = null, tap: () -> Unit) {
            s.btn(c, RectF(x, a.top, x + w * u, hb), label, on, onCol = onCol, ts = 1.9f, long = long, tap = tap); x += w * u + .8f * u
        }
        b(16f, if (proj.songMode) "SONG MODE ON" else "SONG MODE OFF", proj.songMode, Theme.green) {
            proj.songMode = !proj.songMode; proj.pushSong(sel)
            if (proj.songMode && proj.songPat.isEmpty()) app.toast("Add rows with ADD first")
        }
        b(10f, "LOOP", proj.songLoop, Theme.blue) { proj.songLoop = !proj.songLoop; proj.pushSong(sel) }
        b(10f, "ADD") { if (proj.songPat.size < 64) { proj.songPat.add(s.curPattern); proj.songRep.add(1); sel = proj.songPat.size - 1; proj.pushSong(sel) } }
        b(10f, "INSERT") {
            if (proj.songPat.size < 64) { val at = sel.coerceIn(0, proj.songPat.size); proj.songPat.add(at, s.curPattern); proj.songRep.add(at, 1); sel = at; proj.pushSong(sel) } }
        b(10f, "DELETE") {
            if (sel in proj.songPat.indices) { proj.songPat.removeAt(sel); proj.songRep.removeAt(sel); sel = sel.coerceAtMost(max(0, proj.songPat.size - 1)); proj.pushSong(sel) } }
        b(10f, "CLEAR", long = { proj.songPat.clear(); proj.songRep.clear(); sel = 0; proj.pushSong(0); app.toast("Song cleared") }) { app.toast("Hold CLEAR to empty the song") }
        s.label(c, "ADD/INSERT use the current pattern • drag a row's pattern or ×repeats up/down • tap = play from here",
            x + u, a.top + 3f * u, 1.8f, Theme.sub, Paint.Align.LEFT)
        val top = hb + 1.5f * u
        val colW = a.width() / 4f; val rowH = (a.bottom - top) / 16f
        val playRow = if (s.playing && proj.songMode) s.status[27] else -1
        for (k in 0 until 64) {
            val r = RectF(a.left + (k / 16) * colW + .3f * u, top + (k % 16) * rowH + .2f * u, a.left + (k / 16 + 1) * colW - .3f * u, top + (k % 16 + 1) * rowH - .2f * u)
            if (k >= proj.songPat.size) {
                if (k == proj.songPat.size) { s.stroke.strokeWidth = 2f; s.stroke.color = Theme.dim; c.drawRoundRect(r, .6f * u, .6f * u, s.stroke) }
                continue
            }
            s.box(c, r, when { k == playRow -> 0xFF2F5A35.toInt(); k == sel -> 0xFF3A3F4A.toInt(); else -> Theme.panel }, .6f)
            if (k == sel) { s.stroke.strokeWidth = .3f * u; s.stroke.color = Theme.lock; c.drawRoundRect(r, .6f * u, .6f * u, s.stroke) }
            s.label(c, "${k + 1}", r.left + u, r.centerY() + .6f * u, 1.8f, Theme.sub, Paint.Align.LEFT)
            s.label(c, "${'A' + proj.songPat[k]}", r.left + r.width() * .35f, r.centerY() + .9f * u, 2.6f)
            val rep = if (k == playRow) "${s.status[28] + 1}/${proj.songRep[k]}" else "×${proj.songRep[k]}"
            s.label(c, rep, r.left + r.width() * .75f, r.centerY() + .8f * u, 2.2f)
            val left = RectF(r.left, r.top, r.centerX(), r.bottom); val right = RectF(r.centerX(), r.top, r.right, r.bottom)
            val hl = s.hot(left, "SP$k"); hl.get = { proj.songPat[k].toFloat() }; hl.sens = 3f * u; hl.min = 0f; hl.max = (PATTERNS - 1).toFloat()
            hl.set = { v -> if (k < proj.songPat.size) { proj.songPat[k] = v.roundToInt().coerceIn(0, PATTERNS - 1); sel = k; proj.pushSong(sel) } }
            hl.tap = { sel = min(k, max(0, proj.songPat.size - 1)); if (!s.playing) proj.pushSong(sel) }
            val hr = s.hot(right, "SR$k"); hr.get = { proj.songRep[k].toFloat() }; hr.sens = 1.5f * u; hr.min = 1f; hr.max = 64f
            hr.set = { v -> if (k < proj.songRep.size) { proj.songRep[k] = v.roundToInt().coerceIn(1, 64); sel = k; proj.pushSong(sel) } }
            hr.tap = hl.tap
        }
    }
}
