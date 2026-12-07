package com.tinystudio.app

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import kotlin.math.max
import kotlin.math.pow
import kotlin.math.roundToInt

/**
 * Per-track arpeggiator. Sequencer steps feed it their notes (root + chord + recorded extra notes) and it
 * plays them for the step's length; the PLAY keyboard feeds it the keys you hold. HOLD keeps it going
 * (until the next trig, or until you play a fresh set of keys).
 */
class ArpModule(s: StudioView) : Module(s) {
    override val title = "ARP"
    override fun badge() = proj.tracks.any { it.arp.on }

    override fun draw(c: Canvas, a: RectF) {
        val t = s.selTrack
        val ar = proj.tracks[t].arp
        val col = Theme.trackCol[t]
        fun push() = ar.push(t)

        // ---- header
        val hb = a.top + 5f * u
        s.btn(c, RectF(a.left, a.top, a.left + 12f * u, hb), if (ar.on) "ARP ON" else "ARP OFF", ar.on, onCol = col, ts = 2f, id = "ARPON") {
            ar.on = !ar.on; push() }
        s.btn(c, RectF(a.left + 12.5f * u, a.top, a.left + 22f * u, hb), "HOLD", ar.hold, onCol = col, ts = 2f, id = "ARPHOLD") {
            ar.hold = !ar.hold; push() }
        s.label(c, s.fitText("Track ${t + 1} · ${Defs.machines[proj.tracks[t].machine].name} · steps play their notes + chord as an arp for the step's length" +
            " (HOLD: until the next trig) · PLAY keys arp while held (HOLD latches)", a.right - a.left - 24f * u, 1.6f),
            a.left + 23.5f * u, a.top + 3.2f * u, 1.6f, Theme.sub, Paint.Align.LEFT)

        val split = a.left + a.width() * .66f
        // ---- mode
        var y = hb + 1.5f * u
        s.label(c, "MODE", a.left, y + 2.2f * u, 1.7f, Theme.sub, Paint.Align.LEFT)
        y += 3.4f * u
        val modes = Defs.arpModes
        val perRow = 7
        val mw = (split - a.left - u) / perRow
        for ((k, name) in modes.withIndex()) {
            val rx = a.left + (k % perRow) * mw; val ry = y + (k / perRow) * 5.5f * u
            s.btn(c, RectF(rx, ry, rx + mw - .5f * u, ry + 5f * u), name, ar.mode == k, onCol = col, ts = 1.8f, id = "ARPM$k") { ar.mode = k; push() }
        }
        y += 2 * 5.5f * u + 1.5f * u

        // ---- rate, grouped
        s.label(c, "RATE", a.left, y + 2.2f * u, 1.7f, Theme.sub, Paint.Align.LEFT)
        y += 3.4f * u
        val gl = 12f * u
        val rowH = max(4.4f * u, (a.bottom - y - 15f * u) / Defs.arpRateGroups.size)
        val bw = (split - a.left - gl - u) / 7
        var idx = 0
        for ((gname, names) in Defs.arpRateGroups) {
            s.label(c, gname, a.left, y + rowH * .6f, 1.6f, Theme.sub, Paint.Align.LEFT)
            for ((k, n) in names.withIndex()) {
                val rx = a.left + gl + k * bw
                val i = idx
                s.btn(c, RectF(rx, y, rx + bw - .5f * u, y + rowH - .5f * u), n, ar.rate == i, onCol = col, ts = 1.7f, id = "ARPR$i") { ar.rate = i; push() }
                idx++
            }
            y += rowH
        }

        // ---- knobs
        val kx = split + u
        val kw = (a.right - kx) / 2f
        val kh = 13f * u
        fun kr(i: Int) = RectF(kx + (i % 2) * kw, hb + 1.5f * u + (i / 2) * kh, kx + (i % 2 + 1) * kw, hb + 1.5f * u + (i / 2 + 1) * kh)
        s.knob(c, kr(0), "Octaves", (ar.oct - 1) / 3f, "${ar.oct}", col, "ARPO", reset = { ar.oct = 1; push() }) {
            val n = 1 + (it * 3f).roundToInt(); if (n != ar.oct) { ar.oct = n; push() } }
        s.knob(c, kr(1), "Gate", (ar.gate - 5) / 95f, "${ar.gate}%", col, "ARPG", reset = { ar.gate = 50; push() }) {
            val n = 5 + (it * 95f).roundToInt(); if (n != ar.gate) { ar.gate = n; push() } }
        val rampTxt = when { ar.ramp == 50 -> "Steady"; ar.ramp < 50 -> "Accel ${50 - ar.ramp}"; else -> "Slow ${ar.ramp - 50}" }
        s.knob(c, kr(2), "Ramp", ar.ramp / 100f, rampTxt, col, "ARPRMP", bipolar = true, reset = { ar.ramp = 50; push() }) {
            var n = (it * 100f).roundToInt(); if (n in 48..52) n = 50; if (n != ar.ramp) { ar.ramp = n; push() } }
        s.knob(c, kr(3), "Repeats", (ar.reps - 1) / 7f, "×${ar.reps}", col, "ARPRP", reset = { ar.reps = 1; push() }) {
            val n = 1 + (it * 7f).roundToInt(); if (n != ar.reps) { ar.reps = n; push() } }

        // ---- preview: one bar of a C-E-G chord, timing + pitch
        val pr = RectF(kx, hb + 1.5f * u + 2 * kh + u, a.right, a.bottom)
        s.panel(c, pr, "one bar · C E G")
        drawPreview(c, RectF(pr.left + u, pr.top + 4f * u, pr.right - u, pr.bottom - u), ar, col)
    }

    private val ratesPerBeat = floatArrayOf(
        .25f, .5f, 1f, 2f, 4f, 8f, 16f, 1 / 3f, 2 / 3f, 4 / 3f, 8 / 3f, 1.5f, 3f, 6f, 12f,
        2.5f, 5f, 3.5f, 7f, 4.5f, 5.5f, .4f, .8f, 4 / 7f, 1.6f, 8 / 7f, 1.25f, 1.75f, 2.25f, 2.75f, 3.25f,
        1.618034f, 1.4142135f, 3.1415927f / 4f)

    /** a rough picture of what the arp will do over one bar (same rules as arp.h, random modes seeded) */
    private fun drawPreview(c: Canvas, r: RectF, ar: ArpData, col: Int) {
        s.box(c, r, Theme.well, .5f)
        s.stroke.strokeWidth = .15f * u; s.stroke.color = Theme.panel3
        for (b in 1 until 4) { val x = r.left + r.width() * b / 4f; c.drawLine(x, r.top, x, r.bottom, s.stroke) }
        val base = listOf(0, 4, 7)
        val pool = (0 until ar.oct).flatMap { o -> base.map { it + 12 * o } }
        val n = pool.size
        val seq: List<Int> = when (ar.mode) {
            1 -> (n - 1 downTo 0).toList()
            2 -> (0 until n).toList() + (n - 2 downTo 1).toList()
            3 -> (n - 1 downTo 0).toList() + (1..n - 2).toList()
            4 -> (0 until n).toList() + (n - 1 downTo 0).toList()
            5 -> conv(n)
            6 -> conv(n).reversed()
            7 -> if (n == 1) listOf(0) else (1 until n).flatMap { listOf(0, it) }
            8 -> if (n == 1) listOf(0) else (0 until n - 1).flatMap { listOf(it, n - 1) }
            else -> (0 until n).toList()
        }
        val rnd = java.util.Random(7)
        val baseIv = 1f / ratesPerBeat[ar.rate.coerceIn(0, ratesPerBeat.size - 1)]   // in beats
        val f = 2.0.pow(((ar.ramp - 50) / 50.0) * .2).toFloat()
        val cycleLen = max(1, when (ar.mode) { 10, 11 -> n; 12 -> 4; else -> seq.size }) * ar.reps
        var tBeat = 0f; var iv = baseIv; var pos = 0; var rep = 0; var walk = 0; var cyc = 0
        val top = (pool.maxOrNull() ?: 0).coerceAtLeast(1)
        s.fill.color = col
        var guard = 0
        while (tBeat < 4f && guard++ < 400) {
            val x = r.left + r.width() * tBeat / 4f
            val w = max(.3f * u, r.width() * iv / 4f * ar.gate / 100f)
            val notes = when (ar.mode) {
                12 -> pool
                10 -> listOf(pool[rnd.nextInt(n)])
                11 -> listOf(pool[walk])
                else -> listOf(pool[seq[pos % seq.size]])
            }
            for (nn in notes) {
                val yy = r.bottom - .8f * u - (r.height() - 2.4f * u) * nn / top
                c.drawRect(x, yy - .7f * u, minOf(r.right, x + w), yy + .1f * u, s.fill)
            }
            if (++rep >= ar.reps) {
                rep = 0
                when (ar.mode) {
                    11 -> { walk += if (rnd.nextBoolean()) 1 else -1; if (walk < 0) walk = minOf(1, n - 1); if (walk >= n) walk = max(0, n - 2) }
                    10, 12 -> {}
                    else -> if (++pos >= seq.size) pos = 0
                }
            }
            tBeat += iv
            if (++cyc >= cycleLen) { cyc = 0; iv = baseIv } else iv = (iv * f).coerceIn(baseIv / 8f, baseIv * 8f)
        }
    }

    private fun conv(n: Int): List<Int> {
        val out = mutableListOf<Int>(); var a = 0; var b = n - 1
        while (a <= b) { out.add(a); if (b != a) out.add(b); a++; b-- }
        return out
    }
}
