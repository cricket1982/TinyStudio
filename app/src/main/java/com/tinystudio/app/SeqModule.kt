package com.tinystudio.app

import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.os.SystemClock
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt

/** The sequencer hub: step grid with p-locks, micro-timing, trig conditions, an all-tracks overview and a play strip. */
class SeqModule(s: StudioView) : Module(s) {
    override val title = "SEQ"
    private var page = 0
    private var sliceBank = 0
    private var activeSlice = -1; private var activeSliceTime = 0L

    override fun onTrackChanged() { if (page * 16 >= s.pat.len[s.selTrack]) page = 0 }

    private val stepNames = listOf("VEL", "PROB", "COND", "MICRO", "RATCH", "NOTE", "LEN", "CHORD", "LOCK %", "LOCK COND")
    private fun range(k: Int): IntRange = when (k) {
        0 -> 1..127; 1 -> 0..100; 2 -> 0 until Defs.conditions.size; 3 -> -12..12; 4 -> 1..8
        5 -> if (s.def.kind == Kind.SLICER) 0..63 else 0..127; 6 -> 1..64; 7 -> 0 until Defs.chords.size
        8 -> 0..100; else -> 0 until Defs.conditions.size
    }
    private fun getK(st: StepData, k: Int): Int = when (k) {
        0 -> st.vel; 1 -> st.prob; 2 -> st.cond; 3 -> st.micro; 4 -> st.ratchet; 5 -> st.note; 6 -> (st.len * 4).roundToInt(); 7 -> st.chord
        8 -> st.lprob; else -> st.lcond
    }
    private fun setK(st: StepData, k: Int, v: Int) {
        when (k) { 0 -> st.vel = v; 1 -> st.prob = v; 2 -> st.cond = v; 3 -> st.micro = v; 4 -> st.ratchet = v; 5 -> st.note = v; 6 -> st.len = v / 4f; 7 -> st.chord = v
            8 -> st.lprob = v; else -> st.lcond = v }
    }
    private fun textK(st: StepData, k: Int): String = when (k) {
        1 -> "${st.prob}%"; 2 -> Defs.conditions[st.cond]
        3 -> if (st.micro == 0) "0" else (if (st.micro > 0) "+" else "") + "${st.micro}/24"
        4 -> "×${st.ratchet}"
        5 -> (when (s.def.kind) { Kind.SLICER -> "S${st.note + 1}"; Kind.SYNTH, Kind.GRAIN -> Defs.noteName(st.note); else -> if (s.tr.machine == 8 || s.tr.machine == 20) Defs.noteName(st.note) else "—" }) +
            (if (st.noteCount() > 1) " +${st.noteCount() - 1}" else "")
        6 -> { val l = st.len; if (l == l.toInt().toFloat()) "${l.toInt()}" else "$l" }
        7 -> if (s.def.kind == Kind.SYNTH || s.def.kind == Kind.GRAIN) Defs.chords[st.chord] else "—"
        8 -> "${st.lprob}%"; 9 -> Defs.conditions[st.lcond]
        else -> "${getK(st, k)}"
    }

    override fun draw(c: Canvas, a: RectF) {
        val t = s.selTrack
        val pat = s.pat
        val len = pat.len[t]
        val col = Theme.trackCol[t]
        val x0 = a.left; val x1 = a.right; var y = a.top
        // ---- header
        val hb = y + 5f * u
        val pw = 4.4f * u
        for (i in 0 until 8) {
            val r = RectF(x0 + i * (pw + .5f * u), y, x0 + i * (pw + .5f * u) + pw, hb)
            val has = i * 16 < len
            s.btn(c, r, "${i + 1}", i == page, if (has) Theme.panel2 else Theme.panel, onCol = col, ts = 1.9f, id = "PG$i") { if (has) page = i }
        }
        var x = x0 + 8 * (pw + .5f * u) + u
        s.btn(c, RectF(x, y, x + 4.5f * u, hb), "−", id = "LEN-") { setLen(len - 1) }; x += 5f * u
        s.box(c, RectF(x, y, x + 8f * u, hb), Theme.panel); s.label(c, "LEN $len", x + 4f * u, y + 3.3f * u, 1.9f); x += 8.5f * u
        s.btn(c, RectF(x, y, x + 4.5f * u, hb), "+", id = "LEN+") { setLen(len + 1) }; x += 5.5f * u
        s.btn(c, RectF(x, y, x + 11f * u, hb), "RES ${Defs.resNames[pat.res[t]]}", pat.res[t] > 0, onCol = Theme.blue, ts = 1.9f, id = "RES") { changeRes(t, (pat.res[t] + 1) % 3) }; x += 11.5f * u
        s.btn(c, RectF(x, y, x + 11f * u, hb), "CLR TRACK", ts = 1.8f, long = { s.clearPattern() }) { s.clearTrack() }; x += 11.5f * u
        s.btn(c, RectF(x, y, x + 8f * u, hb), "COPY", ts = 1.8f) { s.copyPattern() }; x += 8.5f * u
        s.btn(c, RectF(x, y, x + 8f * u, hb), "PASTE", ts = 1.8f) { s.pastePattern() }; x += 9f * u
        s.label(c, "Track ${t + 1} · ${s.def.name} · pattern ${'A' + s.curPattern}  (hold CLR = whole pattern)", x, y + 3.3f * u, 1.8f, Theme.sub, Paint.Align.LEFT)
        y = hb + u

        // ---- step grid
        val cw = (x1 - x0) / 16f
        val cur = if (s.playing) s.status[2 + t] else -1
        val gridB = y + 14f * u
        for (cell in 0 until 16) {
            val i = page * 16 + cell
            val gap = if (cell % 4 == 3) .9f * u else .35f * u
            val r = RectF(x0 + cell * cw, y, x0 + (cell + 1) * cw - gap, gridB)
            drawStep(c, r, i, cell, len, cur, col)
        }
        y = gridB + u

        // ---- step editor (when a step is being p-locked) or a hint
        val edB = y + 13f * u
        val ed = RectF(x0, y, x1, edB)
        s.box(c, ed, Theme.panel, 1f)
        if (s.editStep < 0) {
            s.label(c, "Tap a step to switch it on • hold a step to edit it: its knobs appear here, and every knob in SOUND, MIX and PLAY then writes a p-lock",
                ed.centerX(), ed.centerY() + .7f * u, 1.9f, Theme.sub)
        } else {
            val st = pat.steps[t][s.editStep]
            val sw = (x1 - x0) / 12f
            val hasLocks = st.hasLocks()
            for (k in 0 until 10) {
                val rg = range(k); val v = getK(st, k)
                val frac = (v - rg.first).toFloat() / max(1, rg.last - rg.first)
                val poly = s.def.kind == Kind.SYNTH || s.def.kind == Kind.GRAIN
                val active = when (k) { 8, 9 -> hasLocks; 7 -> poly && !st.lockOnly; 6 -> (poly || s.def.kind == Kind.SLICER || s.tr.machine == 20) && !st.lockOnly
                    5 -> (s.def.kind != Kind.DRUM || s.tr.machine == 8 || s.tr.machine == 20) && !st.lockOnly; else -> !st.lockOnly }
                val kr = RectF(x0 + k * sw, y, x0 + (k + 1) * sw, edB)
                s.drawKnobArt(c, kr, stepNames[k], frac, textK(st, k), if (k >= 8) Theme.orange else Theme.lock, active, false, k == 3)
                val h = s.hot(kr, "SK$k")
                val span = (rg.last - rg.first).coerceAtLeast(1)
                h.get = { v.toFloat() }; h.sens = (30f * u / span).coerceIn(.6f * u, 3f * u); h.min = rg.first.toFloat(); h.max = rg.last.toFloat()
                h.set = { nv ->
                    val iv = nv.roundToInt().coerceIn(rg.first, rg.last)
                    val stp = s.pat.steps[s.selTrack][s.editStep.coerceAtLeast(0)]
                    if (s.editStep >= 0 && getK(stp, k) != iv) { setK(stp, k, iv); stp.on = true; proj.pushStepFields(s.curPattern, s.selTrack, s.editStep) }
                }
            }
            // lock options: each lock rolls separately / lock-only step (moves the sound without a new note)
            val half = (edB - y - 1.4f * u) / 2f
            val c10 = RectF(x0 + 10 * sw + .4f * u, y + .5f * u, x0 + 11 * sw - .4f * u, y + .5f * u + half)
            s.btn(c, c10, "EACH LOCK\nROLLS", st.lsep, onCol = Theme.orange, ts = 1.5f, id = "LSEP") {
                st.lsep = !st.lsep; proj.pushStepFields(s.curPattern, t, s.editStep) }
            s.btn(c, RectF(c10.left, c10.bottom + .4f * u, c10.right, edB - .5f * u), "LOCK\nONLY", st.lockOnly, onCol = Theme.orange, ts = 1.5f, id = "LONLY") {
                st.lockOnly = !st.lockOnly; st.on = true; proj.pushStepFields(s.curPattern, t, s.editStep)
                if (st.lockOnly) app.toast("Lock-only: this step changes the sound without playing a note") }
            val c11 = RectF(x0 + 11 * sw + .4f * u, y + .5f * u, x1 - .4f * u, y + .5f * u + half)
            s.btn(c, c11, "CLR\nLOCKS", ts = 1.5f) {
                for (k in 0 until TRACK_PARAMS) st.lock[k] = -1f
                proj.pushStep(s.curPattern, t, s.editStep)
            }
            s.btn(c, RectF(c11.left, c11.bottom + .4f * u, c11.right, edB - .5f * u), "DONE", true, onCol = Theme.lock, ts = 1.7f) { s.editStep = -1 }
        }
        y = edB + u

        // ---- all-tracks overview (same page of each track)
        val ovB = y + 25f * u
        val rh = (ovB - y) / TRACKS
        val lw = 9f * u
        val ocw = (x1 - x0 - lw) / 16f
        for (tt in 0 until TRACKS) {
            val ry = y + tt * rh
            val lr = RectF(x0, ry + .15f * u, x0 + lw - .5f * u, ry + rh - .15f * u)
            s.box(c, lr, if (tt == t) Theme.panel3 else Theme.panel, .5f)
            s.label(c, "${tt + 1} ${Defs.machines[proj.tracks[tt].machine].short}", lr.left + .8f * u, lr.centerY() + .6f * u, 1.6f,
                if (proj.tracks[tt].mute) Theme.dim else Theme.trackCol[tt], Paint.Align.LEFT)
            s.hot(lr, "OVT$tt").tap = { s.selectTrack(tt) }
            val tl = pat.len[tt]
            val tcur = if (s.playing) s.status[2 + tt] else -1
            for (cell in 0 until 16) {
                val i = page * 16 + cell
                val r = RectF(x0 + lw + cell * ocw + .12f * u, ry + .25f * u, x0 + lw + (cell + 1) * ocw - .12f * u - (if (cell % 4 == 3) .4f * u else 0f), ry + rh - .25f * u)
                val st = pat.steps[tt][i]
                s.fill.color = when { i >= tl -> 0xFF17181B.toInt(); st.on -> Theme.trackCol[tt]; cell % 4 == 0 -> 0xFF2E3138.toInt(); else -> Theme.panel2 }
                if (st.on && i < tl) s.fill.alpha = 90 + st.vel * 165 / 127
                c.drawRoundRect(r, .4f * u, .4f * u, s.fill); s.fill.alpha = 255
                if (i == tcur) { s.stroke.strokeWidth = .25f * u; s.stroke.color = Color.WHITE; c.drawRoundRect(r, .4f * u, .4f * u, s.stroke) }
                if (st.on && st.hasLocks()) { s.fill.color = Theme.lock; c.drawCircle(r.right - .6f * u, r.top + .6f * u, .35f * u, s.fill) }
                if (i < tl) s.hot(r, "OV$tt.$i").tap = { st.on = !st.on; proj.pushStepFields(s.curPattern, tt, i) }
            }
        }
        y = ovB + u

        // ---- play strip
        drawStrip(c, RectF(x0, y, x1, a.bottom))
    }

    private fun drawStep(c: Canvas, r: RectF, i: Int, cell: Int, len: Int, cur: Int, col: Int) {
        val t = s.selTrack
        val st = s.pat.steps[t][i]
        val inLen = i < len
        val lockOnly = st.on && st.lockOnly
        s.fill.color = when { !inLen -> 0xFF17181B.toInt(); lockOnly -> Theme.panel2; st.on -> col; cell % 4 == 0 -> 0xFF2E3138.toInt(); else -> Theme.panel2 }
        if (st.on && inLen && !lockOnly) s.fill.alpha = 90 + (st.vel * 165 / 127)
        val shift = if (st.on && !lockOnly) st.micro / 24f * r.width() * .5f else 0f
        val rr = RectF(r.left + shift, r.top, r.right + shift, r.bottom)
        c.drawRoundRect(rr, u, u, s.fill); s.fill.alpha = 255
        if (lockOnly && inLen) { s.stroke.strokeWidth = .35f * u; s.stroke.color = col; c.drawRoundRect(RectF(rr.left + .3f * u, rr.top + .3f * u, rr.right - .3f * u, rr.bottom - .3f * u), u, u, s.stroke) }
        if (i == cur) { s.stroke.strokeWidth = .45f * u; s.stroke.color = Color.WHITE; c.drawRoundRect(r, u, u, s.stroke) }
        if (i == s.editStep) { s.stroke.strokeWidth = .6f * u; s.stroke.color = Theme.lock; c.drawRoundRect(r, u, u, s.stroke) }
        if (inLen) {
            val h = s.hot(r, "ST$i")
            h.tap = { tapStep(i) }
            h.long = { s.editStep = i }
        }
        if (!st.on || !inLen) { s.label(c, "${i + 1}", r.centerX(), r.bottom - u, 1.7f, Theme.dim); return }
        val kind = s.def.kind
        var ly = r.top + 2.6f * u
        val more = if (st.noteCount() > 1) " +${st.noteCount() - 1}" else ""
        fun line(txt: String, colr: Int = Color.BLACK) { s.label(c, s.fitText(txt, rr.width() - .6f * u, 1.8f), rr.centerX(), ly, 1.8f, colr); ly += 2.2f * u }
        if (lockOnly) {
            line("LOCK", col)
            if (st.lprob < 100) line("${st.lprob}%", Theme.orange)
            if (st.lcond > 0) line(Defs.conditions[st.lcond], Theme.orange)
            if (st.hasLocks()) { s.fill.color = Theme.lock; c.drawCircle(rr.right - 1.3f * u, r.top + 1.3f * u, .7f * u, s.fill) }
            return
        }
        if (kind == Kind.SYNTH || kind == Kind.GRAIN) line(Defs.noteName(st.note) + more + if (st.chord > 0) " " + Defs.chords[st.chord] else "")
        if (kind == Kind.SLICER) line("S${st.note % 64 + 1}$more")
        if (st.prob < 100) line("${st.prob}%")
        if (st.cond > 0) line(Defs.conditions[st.cond])
        if (st.ratchet > 1) { s.fill.color = Color.BLACK; for (k in 0 until st.ratchet) c.drawCircle(rr.left + 1.4f * u + k * 1.3f * u, r.bottom - 1.3f * u, .45f * u, s.fill) }
        if (st.hasLocks()) {
            // lock dot: hollow ring when the locks only sometimes apply
            val chancey = st.lprob < 100 || st.lcond > 0
            s.fill.color = Theme.lock; c.drawCircle(rr.right - 1.3f * u, r.top + 1.3f * u, .7f * u, s.fill)
            if (chancey) { s.fill.color = Theme.orange; c.drawCircle(rr.right - 1.3f * u, r.top + 1.3f * u, .35f * u, s.fill) }
        }
    }

    private fun tapStep(i: Int) {
        if (s.editStep >= 0) { s.editStep = i; return }
        val st = s.pat.steps[s.selTrack][i]
        st.on = !st.on
        if (!st.on) st.lockOnly = false
        if (st.on) {
            when (s.def.kind) {
                Kind.SLICER -> st.note = i % max(1, s.tr.slices.size)
                Kind.SYNTH -> if (st.note == 60 && s.heldNotes.isEmpty()) st.note = s.lastSynthNote
                else -> {}
            }
            if (s.heldNotes.isNotEmpty()) {
                val ks = s.heldNotes.sorted()
                st.note = ks[0]; st.clearExtra()
                for (k in 1 until min(4, ks.size)) st.extra[k - 1] = ks[k]
            }
        }
        proj.pushStepFields(s.curPattern, s.selTrack, i)
    }

    private fun setLen(l0: Int) {
        val l = l0.coerceIn(1, MAX_STEPS)
        s.pat.len[s.selTrack] = l; Native.setLength(s.curPattern, s.selTrack, l)
        if (page * 16 >= l) page = (l - 1) / 16
    }

    /** change a track's step resolution and re-space its steps so the pattern sounds the same */
    private fun changeRes(track: Int, newRes: Int) {
        val pd = s.pat
        val oldRes = pd.res[track]
        if (newRes == oldRes) return
        val old = Array(MAX_STEPS) { StepData().also { st -> st.copyFrom(pd.steps[track][it]) } }
        val oldLen = pd.len[track]
        for (i in 0 until MAX_STEPS) pd.steps[track][i].copyFrom(StepData())
        var dropped = 0
        if (newRes > oldRes) {
            val f = 1 shl (newRes - oldRes)
            pd.len[track] = (oldLen * f).coerceAtMost(MAX_STEPS)
            for (i in 0 until oldLen) {
                val o = old[i]; val j = i * f
                if (j >= MAX_STEPS) { if (o.on) dropped++; continue }
                val n = pd.steps[track][j]; n.copyFrom(o)
                n.len = (o.len * f).coerceAtMost(64f); n.micro = (o.micro * f).coerceIn(-12, 12)
            }
        } else {
            val f = 1 shl (oldRes - newRes)
            pd.len[track] = ((oldLen + f - 1) / f).coerceAtLeast(1)
            for (i in 0 until oldLen) {
                val o = old[i]
                if (o.isDefault()) continue
                val exact = i.toFloat() / f + o.micro / 24f / f
                var j = Math.round(exact)
                val micro = ((exact - j) * 24f).roundToInt().coerceIn(-12, 12)
                j = ((j % pd.len[track]) + pd.len[track]) % pd.len[track]
                val n = pd.steps[track][j]
                if (n.on) { if (o.on) dropped++; continue }
                n.copyFrom(o); n.micro = micro; n.len = (o.len / f).coerceAtLeast(.25f)
            }
        }
        pd.res[track] = newRes
        proj.pushPatternTrack(s.curPattern, track)
        if (page * 16 >= pd.len[track]) page = 0
        s.editStep = -1
        app.toast("Track ${track + 1}: ${Defs.resNames[newRes]} steps" + if (dropped > 0) " ($dropped overlapping steps merged)" else "")
    }

    // ---------------------------------------------------------------- play strip (pads / keys / slices)
    private fun drawStrip(c: Canvas, r: RectF) {
        val t = s.selTrack
        when (s.def.kind) {
            Kind.SYNTH, Kind.GRAIN -> {
                val half = (r.height() - .8f * u) / 2
                s.btn(c, RectF(r.left, r.top, r.left + 8f * u, r.top + half), "OCT −", ts = 1.9f) { s.octave = (s.octave - 1).coerceAtLeast(0) }
                s.btn(c, RectF(r.left, r.bottom - half, r.left + 8f * u, r.bottom), "OCT +", ts = 1.9f) { s.octave = (s.octave + 1).coerceAtMost(7) }
                s.keyboard(c, RectF(r.left + 9f * u, r.top, r.right, r.bottom), t, Theme.trackCol[t])
            }
            Kind.SLICER -> slicePads(c, r)
            else -> {
                val pw = r.width() / TRACKS
                for (k in 0 until TRACKS) s.pad(c, RectF(r.left + k * pw + .4f * u, r.top, r.left + (k + 1) * pw - .4f * u, r.bottom), k, false)
            }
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
            s.btn(c, RectF(r.left, r.top + i * bh + .2f * u, r.left + 8f * u, r.top + (i + 1) * bh - .2f * u), "${i * 16 + 1}-${i * 16 + 16}",
                i == sliceBank, if (has) Theme.panel2 else Theme.panel, onCol = Theme.trackCol[t], ts = 1.6f, id = "BANK$i") { if (has) sliceBank = i }
        }
        val pw = (r.width() - 9f * u) / 16f
        val now = SystemClock.uptimeMillis()
        for (i in 0 until 16) {
            val idx = sliceBank * 16 + i
            val pr = RectF(r.left + 9f * u + i * pw + .25f * u, r.top, r.left + 9f * u + (i + 1) * pw - .25f * u, r.bottom)
            val exists = idx < n && app.decoded[t] != null
            s.fill.color = if (exists) Theme.trackCol[t] else 0xFF17181B.toInt()
            s.fill.alpha = if (!exists) 255 else if (idx == activeSlice && now - activeSliceTime < 150) 255 else 80
            c.drawRoundRect(pr, u, u, s.fill); s.fill.alpha = 255
            s.label(c, "${idx + 1}", pr.centerX(), pr.centerY() + .7f * u, 2f, if (exists) Theme.text else Theme.dim)
            if (exists) {
                val h = s.hot(pr, "SL$idx")
                h.press = { _, _, t0 -> activeSlice = idx; activeSliceTime = SystemClock.uptimeMillis(); s.noteDown(t, idx, .9f, t0) }
                h.release = { tok, up, cancel -> (tok as? Held)?.let { s.noteUp(it, up, cancel) } }
            }
        }
    }
}
