package com.tinystudio.app

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import android.os.SystemClock
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt

/** Sample tools for the selected track: slicer (transient + hand-placed slices), one-shot sampler and granular. */
class SampleModule(s: StudioView) : Module(s) {
    override val title = "SAMPLE"
    private var zoom = 1
    private var viewStart = 0
    private var sliceEdit = false
    private var sliceBank = 0
    private var activeSlice = -1; private var activeTime = 0L

    override fun onTrackChanged() { zoom = 1; viewStart = 0; sliceEdit = false }

    override fun draw(c: Canvas, a: RectF) {
        val m = s.tr.machine
        when {
            m == 9 -> drawSlicer(c, a)
            m == 20 -> drawOneShot(c, a)
            m == 11 -> drawGrain(c, a)
            else -> drawNone(c, a)
        }
    }

    private fun drawNone(c: Canvas, a: RectF) {
        val t = s.selTrack
        s.label(c, "Track ${t + 1} uses ${s.def.name}, which doesn't play samples.", a.centerX(), a.top + 14f * u, 2.6f)
        s.label(c, "Switch it to a sample engine:", a.centerX(), a.top + 19f * u, 2.1f, Theme.sub)
        val opts = listOf(9 to "SLICER\nchop a loop", 20 to "SAMPLER\none-shot drum", 11 to "GRANULAR\ngrain clouds")
        val bw = 26f * u
        val x0 = a.centerX() - (bw * 3 + 2 * u) / 2
        for ((k, o) in opts.withIndex()) {
            s.btn(c, RectF(x0 + k * (bw + u), a.top + 23f * u, x0 + k * (bw + u) + bw, a.top + 33f * u), o.second, ts = 2.1f, id = "SW${o.first}") { app.setMachine(t, o.first) }
        }
    }

    private fun toolbar(c: Canvas, a: RectF, extra: List<String>): Float {
        val t = s.selTrack
        val ids = listOf("BROWSE", "◀", "▶") + extra
        var x = a.left
        for (id in ids) {
            val w = if (id.length <= 1) 5f * u else 9f * u
            val r = RectF(x, a.top, x + w, a.top + 5f * u)
            when (id) {
                "BROWSE" -> s.btn(c, r, "BROWSE", ts = 1.9f) { app.browse(t) }
                "◀" -> s.btn(c, r, "◀", ts = 2.2f, id = "PREV") { app.nextSample(t, -1) }
                "▶" -> s.btn(c, r, "▶", ts = 2.2f, id = "NEXT") { app.nextSample(t, 1) }
                "DETECT" -> s.btn(c, r, "DETECT", ts = 1.9f) { app.setAutoSlices(t) }
                "SENS-" -> s.btn(c, r, "SENS −", ts = 1.9f) { s.tr.sliceSens = (s.tr.sliceSens - .1f).coerceIn(0f, 1f); app.setAutoSlices(t) }
                "SENS+" -> s.btn(c, r, "SENS +", ts = 1.9f) { s.tr.sliceSens = (s.tr.sliceSens + .1f).coerceIn(0f, 1f); app.setAutoSlices(t) }
                "EDIT" -> s.btn(c, r, "EDIT", sliceEdit, onCol = Theme.lock, ts = 1.9f) { sliceEdit = !sliceEdit }
                "ZOOM-" -> s.btn(c, r, "ZOOM −", ts = 1.9f) { app.decoded[t]?.let { d -> val cn = viewStart + vis(d) / 2; zoom = (zoom / 2).coerceAtLeast(1); viewStart = cn - vis(d) / 2; clamp(d) } }
                "ZOOM+" -> s.btn(c, r, "ZOOM +", ts = 1.9f) { app.decoded[t]?.let { d -> val cn = viewStart + vis(d) / 2; zoom = (zoom * 2).coerceAtMost(64); viewStart = cn - vis(d) / 2; clamp(d) } }
            }
            x += w + .6f * u
        }
        return x + u
    }

    private fun vis(d: Decoded) = max(64, d.frames / zoom)
    private fun clamp(d: Decoded) { viewStart = viewStart.coerceIn(0, max(0, d.frames - vis(d))) }
    private fun fx(f: Int, r: RectF, d: Decoded) = r.left + r.width() * (f - viewStart).toFloat() / vis(d)
    private fun xf(x: Float, r: RectF, d: Decoded) = (viewStart + (x - r.left) / r.width() * vis(d)).toInt().coerceIn(0, d.frames - 1)

    private fun setSlices(list: List<Int>) {
        val t = s.selTrack
        val d = app.decoded[t]
        val lim = (d?.frames ?: Int.MAX_VALUE) - 32
        val v = list.map { it.coerceIn(0, max(0, lim)) }.distinct().sorted().take(64)
        s.tr.slices = if (v.isEmpty()) intArrayOf(0) else v.toIntArray()
        Native.setSlices(t, s.tr.slices)
    }

    /** sound knobs of the track in one row */
    private fun knobRow(c: Canvas, r: RectF, cells: List<Int>) {
        val t = s.selTrack
        s.box(c, r, Theme.panel, 1f)
        val kw = min(r.width() / max(1, cells.size), 11f * u)
        for ((k, i) in cells.withIndex()) s.paramKnob(c, RectF(r.left + k * kw, r.top, r.left + (k + 1) * kw, r.bottom), t, i, Theme.trackCol[t])
    }

    private fun wave(c: Canvas, r: RectF, d: Decoded, colFn: (Float) -> Int) {
        val buckets = (r.width() / 3f).toInt().coerceAtLeast(1)
        val pk = d.peaksRange(viewStart, viewStart + vis(d), buckets)
        val mid = r.centerY(); val hh = r.height() * .45f; val bw = r.width() / buckets
        s.stroke.strokeWidth = 2f
        for (b in 0 until buckets) {
            val x = r.left + b * bw
            s.stroke.color = colFn(x)
            c.drawLine(x, mid - pk[b * 2 + 1] * hh, x, mid - pk[b * 2] * hh, s.stroke)
        }
    }

    // ---------------------------------------------------------------- slicer
    private fun drawSlicer(c: Canvas, a: RectF) {
        val t = s.selTrack
        val tr = s.tr
        val tx = toolbar(c, a, listOf("DETECT", "SENS-", "SENS+", "EDIT", "ZOOM-", "ZOOM+"))
        val info = if (sliceEdit) "EDIT: tap = add slice • drag marker = move • hold marker = delete • drag empty = scroll"
            else "${tr.sampleName ?: "No sample — tap BROWSE"}  •  ${tr.slices.size} slices  •  sens ${(tr.sliceSens * 100).roundToInt()}%  •  zoom ${zoom}x"
        s.label(c, info.take(100), tx, a.top + 3.3f * u, 1.8f, Theme.sub, Paint.Align.LEFT)
        val wr = RectF(a.left, a.top + 6f * u, a.right, a.top + 34f * u)
        s.box(c, wr, Theme.panel, 1f)
        knobRow(c, RectF(a.left, wr.bottom + u, a.right, wr.bottom + 13f * u), (0 until 12).toList())
        val pads = RectF(a.left, wr.bottom + 14f * u, a.right, a.bottom)
        slicePads(c, pads)
        val d = app.decoded[t] ?: return
        clamp(d)
        val sl = tr.slices
        c.save(); c.clipRect(wr)
        for (k in sl.indices) {
            val x0 = fx(sl[k], wr, d); val x1 = fx(if (k + 1 < sl.size) sl[k + 1] else d.frames, wr, d)
            if (x1 < wr.left || x0 > wr.right) continue
            s.fill.color = if (k % 2 == 0) 0xFF23262D.toInt() else 0xFF1A1C21.toInt()
            if (k == activeSlice && SystemClock.uptimeMillis() - activeTime < 200) s.fill.color = 0xFF3A3F4A.toInt()
            c.drawRect(max(x0, wr.left), wr.top, min(x1, wr.right), wr.bottom, s.fill)
            if (x1 - x0 > 2.5f * u) s.label(c, "${k + 1}", (max(x0, wr.left) + min(x1, wr.right)) / 2, wr.top + 2.2f * u, 1.7f, Theme.sub)
        }
        wave(c, wr, d) { Theme.trackCol[t] }
        s.stroke.color = Theme.lock; s.stroke.strokeWidth = if (sliceEdit) 4f else 3f
        s.fill.color = Theme.lock
        for (k in sl.indices) {
            val x = fx(sl[k], wr, d)
            if (x < wr.left - 2 || x > wr.right + 2) continue
            c.drawLine(x, wr.top, x, wr.bottom, s.stroke)
            if (sliceEdit) c.drawCircle(x, wr.bottom - 1.2f * u, .9f * u, s.fill)
        }
        c.restore()
        if (zoom > 1) {
            val tw = wr.width() * vis(d) / d.frames; val tx2 = wr.left + wr.width() * viewStart / d.frames
            s.fill.color = Theme.dim; c.drawRect(tx2, wr.bottom - .5f * u, tx2 + tw, wr.bottom, s.fill)
        }
        // touch
        if (sliceEdit) {
            var pressX = 0f
            val bg = s.hot(wr, "WAVEBG")
            bg.press = { x, _, _ -> pressX = x; null }
            bg.get = { viewStart.toFloat() }; bg.horizontal = true; bg.sens = -wr.width() / vis(d)
            bg.set = { v -> viewStart = v.toInt(); clamp(d) }
            bg.tap = { setSlices(tr.slices.toList() + xf(pressX, wr, d)) }
            for (k in sl.indices) {
                val x = fx(sl[k], wr, d)
                if (x < wr.left - 2 || x > wr.right + 2) continue
                val mk = s.hot(RectF(x - 1.8f * u, wr.top, x + 1.8f * u, wr.bottom), "MARK$k")
                mk.xy = { nx, _ ->
                    val cur = tr.slices
                    if (k < cur.size) {
                        val lo = if (k > 0) cur[k - 1] + 64 else 0
                        val hi = if (k + 1 < cur.size) cur[k + 1] - 64 else d.frames - 64
                        cur[k] = xf(nx, wr, d).coerceIn(lo, max(lo, hi)); Native.setSlices(t, cur)
                    }
                }
                mk.long = { if (tr.slices.size > 1) setSlices(tr.slices.filterIndexed { i, _ -> i != k }) }
            }
        } else {
            val h = s.hot(wr, "WAVEPLAY")
            h.press = { x, _, t0 ->
                val pos = xf(x, wr, d)
                var sIdx = 0
                for (k in tr.slices.indices) if (tr.slices[k] <= pos) sIdx = k
                activeSlice = sIdx; activeTime = SystemClock.uptimeMillis()
                s.noteDown(t, sIdx, .9f, t0)
            }
            h.release = { tok, up, cancel -> (tok as? Held)?.let { s.noteUp(it, up, cancel) } }
        }
    }

    private fun slicePads(c: Canvas, r: RectF) {
        val t = s.selTrack
        val n = s.tr.slices.size
        val banks = max(1, (n + 15) / 16)
        if (sliceBank >= banks) sliceBank = 0
        val bh = r.height() / 2f
        for (i in 0 until 4) {
            val has = i < banks
            val br = RectF(r.left + (i % 2) * 5f * u, r.top + (i / 2) * bh + .2f * u, r.left + (i % 2) * 5f * u + 4.6f * u, r.top + (i / 2 + 1) * bh - .2f * u)
            s.btn(c, br, "${i + 1}", i == sliceBank, if (has) Theme.panel2 else Theme.panel, onCol = Theme.trackCol[t], ts = 1.8f, id = "SBANK$i") { if (has) sliceBank = i }
        }
        val pw = (r.width() - 10.5f * u) / 8f; val ph = r.height() / 2f
        val now = SystemClock.uptimeMillis()
        for (i in 0 until 16) {
            val idx = sliceBank * 16 + i
            val pr = RectF(r.left + 10.5f * u + (i % 8) * pw + .3f * u, r.top + (i / 8) * ph + .3f * u, r.left + 10.5f * u + (i % 8 + 1) * pw - .3f * u, r.top + (i / 8 + 1) * ph - .3f * u)
            val exists = idx < n && app.decoded[t] != null
            s.fill.color = if (exists) Theme.trackCol[t] else 0xFF17181B.toInt()
            s.fill.alpha = if (!exists) 255 else if (idx == activeSlice && now - activeTime < 150) 255 else 80
            c.drawRoundRect(pr, u, u, s.fill); s.fill.alpha = 255
            s.label(c, "${idx + 1}", pr.centerX(), pr.centerY() + .8f * u, 2.4f, if (exists) Theme.text else Theme.dim)
            if (exists) {
                val h = s.hot(pr, "SSL$idx")
                h.press = { _, _, t0 -> activeSlice = idx; activeTime = SystemClock.uptimeMillis(); s.noteDown(t, idx, .9f, t0) }
                h.release = { tok, up, cancel -> (tok as? Held)?.let { s.noteUp(it, up, cancel) } }
            }
        }
    }

    // ---------------------------------------------------------------- one-shot sampler
    private fun drawOneShot(c: Canvas, a: RectF) {
        val t = s.selTrack
        val tx = toolbar(c, a, listOf())
        val tr = s.tr
        s.label(c, "${tr.sampleName ?: "No sample — tap BROWSE"}  •  ${tr.sampleDirName?.let { "📁 $it  (◀ ▶ step through this folder)" } ?: "not linked to a folder"}",
            tx, a.top + 3.3f * u, 1.8f, Theme.sub, Paint.Align.LEFT)
        val wr = RectF(a.left, a.top + 6f * u, a.right, a.top + 40f * u)
        s.box(c, wr, Theme.panel, 1f)
        knobRow(c, RectF(a.left, wr.bottom + u, a.right, wr.bottom + 13f * u), (0 until 12).toList())
        s.pad(c, RectF(a.left, wr.bottom + 14f * u, a.left + a.width() * .3f, a.bottom), t, true)
        s.label(c, "Drag inside the waveform: left half moves the start, right half the end (p-lockable)", a.left + a.width() * .32f, wr.bottom + 20f * u, 1.9f, Theme.sub, Paint.Align.LEFT)
        val d = app.decoded[t] ?: return
        zoom = 1; viewStart = 0
        val st = s.paramValue(t, 1) * .95f; val en = st + (1f - st) * (.05f + .95f * s.paramValue(t, 2))
        val xs = wr.left + wr.width() * st; val xe = wr.left + wr.width() * en
        wave(c, wr, d) { x -> if (x in xs..xe) Theme.trackCol[t] else Theme.dim }
        s.stroke.color = Theme.lock; s.stroke.strokeWidth = 3f
        c.drawLine(xs, wr.top, xs, wr.bottom, s.stroke); c.drawLine(xe, wr.top, xe, wr.bottom, s.stroke)
        val h = s.hot(wr, "ONESHOT")
        var which = 0
        h.press = { x, _, _ -> which = if (x < wr.centerX()) 1 else 2; null }
        h.xy = { x, _ ->
            val f = ((x - wr.left) / wr.width()).coerceIn(0f, 1f)
            if (which == 1) s.setParam(t, 1, (f / .95f).coerceIn(0f, 1f))
            else { val st2 = s.paramValue(t, 1) * .95f; val l = ((f - st2) / (1f - st2).coerceAtLeast(.01f) - .05f) / .95f; s.setParam(t, 2, l.coerceIn(0f, 1f)) }
        }
    }

    // ---------------------------------------------------------------- granular
    private fun drawGrain(c: Canvas, a: RectF) {
        val t = s.selTrack
        val tx = toolbar(c, a, listOf())
        s.label(c, "${s.tr.sampleName ?: "No sample — tap BROWSE"}  •  drag the waveform to move the grain position", tx, a.top + 3.3f * u, 1.8f, Theme.sub, Paint.Align.LEFT)
        val wr = RectF(a.left, a.top + 6f * u, a.right, a.top + 34f * u)
        s.box(c, wr, Theme.panel, 1f)
        knobRow(c, RectF(a.left, wr.bottom + u, a.right, wr.bottom + 13f * u), (0 until 12).toList())
        val kr = RectF(a.left + 9f * u, wr.bottom + 14f * u, a.right, a.bottom)
        val half = (kr.height() - .8f * u) / 2
        s.btn(c, RectF(a.left, kr.top, a.left + 8f * u, kr.top + half), "OCT −", ts = 1.9f) { s.octave = (s.octave - 1).coerceAtLeast(0) }
        s.btn(c, RectF(a.left, kr.bottom - half, a.left + 8f * u, kr.bottom), "OCT +", ts = 1.9f) { s.octave = (s.octave + 1).coerceAtMost(7) }
        s.keyboard(c, kr, t, Theme.trackCol[t])
        val d = app.decoded[t] ?: return
        zoom = 1; viewStart = 0
        wave(c, wr, d) { Theme.trackCol[t] }
        val pos = s.paramValue(t, 0); val spray = s.paramValue(t, 3)
        val px = wr.left + wr.width() * pos; val sw = wr.width() * spray * .25f
        s.fill.color = Theme.lock; s.fill.alpha = 50
        c.drawRect(px - sw, wr.top, px + sw, wr.bottom, s.fill); s.fill.alpha = 255
        s.stroke.color = Theme.lock; s.stroke.strokeWidth = 3f
        c.drawLine(px, wr.top, px, wr.bottom, s.stroke)
        s.hot(wr, "GRAINPOS").xy = { x, _ -> s.setParam(t, 0, ((x - wr.left) / wr.width()).coerceIn(0f, 1f)) }
    }
}
