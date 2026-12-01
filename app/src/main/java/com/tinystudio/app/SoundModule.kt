package com.tinystudio.app

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import kotlin.math.max

/**
 * The selected track's sound engine. Knobs are grouped into sections (sources, filter, envelopes, ...)
 * with the track's own mod matrix built in underneath. Every knob here can be p-locked.
 */
class SoundModule(s: StudioView) : Module(s) {
    override val title = "SOUND"
    override fun badge() = s.tr.modSrc.indices.any { s.tr.modSrc[it] > 0 && s.tr.modDst[it] >= 0 }

    private class Sec(val title: String, val cells: List<Int>, val col: Int, val insert: Int = -1)

    override fun draw(c: Canvas, a: RectF) {
        val t = s.selTrack
        val tr = s.tr
        val col = Theme.trackCol[t]
        var y = a.top
        // ---- header: engine picker (+ Serge patches)
        val hb = y + 5f * u
        s.btn(c, RectF(a.left, y, a.left + 26f * u, hb), "T${t + 1}: ${s.def.name}  ▾", ts = 2.1f, id = "ENGINE") { app.chooseMachine(t) }
        var x = a.left + 27f * u
        if (tr.machine == SURGEXT) {
            surgeHeader(c, RectF(x, y, a.right, hb), t)
            if (deep && SurgeInfo.ready && SurgeInfo.current(t) != null) { drawDeep(c, RectF(a.left, hb + u, a.right, a.bottom), t); return }
        } else if (Defs.isPatchEngine(tr.machine)) {
            s.label(c, "PATCH", x, y + 3.2f * u, 1.7f, Theme.sub, Paint.Align.LEFT); x += 7f * u
            val cur = Defs.sergePatch(s.paramValue(t, 0))
            val names = Defs.patchNames(tr.machine)
            val bw = (a.right - x) / 8f
            for (k in 0 until 8) {
                s.btn(c, RectF(x + k * bw + .2f * u, y, x + (k + 1) * bw - .2f * u, hb), names[k], k == cur,
                    onCol = if (s.lockedHere(t, 0)) Theme.lock else col, ts = 1.75f, id = "PATCH$k") { choosePatch(k) }
            }
        } else {
            s.label(c, "${Defs.group(tr.machine)} engine · double-tap a knob to reset · hold a step in SEQ to p-lock these knobs",
                x, y + 3.2f * u, 1.8f, Theme.sub, Paint.Align.LEFT)
        }
        y = hb + u

        // ---- sections (flow layout, shrinks to fit)
        val secs = ArrayList<Sec>()
        for ((title, idx) in Defs.sections(tr.machine)) secs.add(Sec(title, idx, col))
        if (tr.machine == SURGEXT) {
            val slots = (0 until SURGE_SLOTS).filter { tr.surgeSlots[it] >= 0 }.map { surgeSlotParam(it) }
            if (slots.isNotEmpty()) secs.add(Sec("Surge deep (lockable)", slots, Theme.orange))
        }
        secs.add(Sec("Mod sources", listOf(P_MENV_A, P_MENV_D, P_MLFO_RATE, P_MLFO_SHAPE), Theme.lock))
        secs.add(Sec("Mix", listOf(12, 13, 14, 15), 0xFF8A93A6.toInt()))
        for (slot in 0 until 2) {
            val ty = tr.insType[slot]
            val cells = arrayListOf(-1) + (0..6).map { Defs.insIndex(slot, it) }.filter { proj.paramName(t, it).isNotEmpty() }
            secs.add(Sec("Insert ${if (slot == 0) "A" else "B"}", if (ty > 0) cells else listOf(-1), Theme.teal, slot))
        }
        val matrixH = 21f * u
        val avail = a.bottom - y - matrixH - u
        var scale = 1f
        var rows: List<List<Sec>>
        while (true) {
            rows = flow(secs, a.width(), scale)
            val h = rows.size * (15f * u * scale + .8f * u)
            if (h <= avail || scale < .62f) break
            scale *= .92f
        }
        val kw = 8.4f * u * scale; val kh = 11.6f * u * scale; val ph = 15f * u * scale
        for (row in rows) {
            var px = a.left
            for (sec in row) {
                val w = secWidth(sec, scale)
                val pr = RectF(px, y, px + w, y + ph)
                s.panel(c, pr, sec.title, sec.col)
                var kx = pr.left + .8f * u
                val ky = pr.top + 2.9f * u
                for (i in sec.cells) {
                    if (i == -1) {   // insert type button
                        val ty = tr.insType[sec.insert]
                        val br = RectF(kx + .3f * u, ky + 2f * u * scale, kx + kw * 1.3f - .3f * u, ky + kh - 2f * u * scale)
                        val slot = sec.insert
                        s.btn(c, br, Defs.inserts[ty].name, ty > 0, onCol = Theme.teal, ts = 1.8f * max(scale, .8f), id = "INS$slot") { app.chooseInsert(t, slot) { s.invalidate() } }
                        kx += kw * 1.3f
                        continue
                    }
                    s.paramKnob(c, RectF(kx, ky, kx + kw, ky + kh), t, i, sec.col)
                    kx += kw
                }
                px += w + .8f * u
            }
            y += ph + .8f * u
        }

        // ---- mod matrix
        val mr = RectF(a.left, a.bottom - matrixH, a.right, a.bottom)
        s.panel(c, mr, "Mod matrix · track ${t + 1}  (sources: mod env, track LFO, velocity, note, random per hit, LFO 1-4)", Theme.lock)
        val env = s.status[34 + t] / 1000f
        val er = RectF(mr.right - 20f * u, mr.top + 1f * u, mr.right - 1f * u, mr.top + 2.6f * u)
        s.box(c, er, Theme.well, .3f)
        s.fill.color = Theme.lock; c.drawRect(er.left, er.top, er.left + er.width() * env.coerceIn(0f, 1f), er.bottom, s.fill)
        s.label(c, "ENV", er.left - .8f * u, er.bottom, 1.5f, Theme.sub, Paint.Align.RIGHT)
        val cw = mr.width() / 4f; val chh = (matrixH - 3.4f * u) / 2f
        for (k in 0 until MOD_SLOTS) {
            val cx = mr.left + (k % 4) * cw; val cy = mr.top + 3.2f * u + (k / 4) * chh
            val card = RectF(cx + .5f * u, cy, cx + cw - .5f * u, cy + chh - .4f * u)
            s.box(c, card, Theme.panel2, .7f)
            val src = tr.modSrc[k]; val dst = tr.modDst[k]
            val bw = card.width() * .52f
            val on = src > 0 && dst >= 0
            s.btn(c, RectF(card.left + .4f * u, card.top + .4f * u, card.left + bw, card.centerY() - .2f * u),
                "${k + 1}  ${Defs.modSources[src]}", src > 0, onCol = Theme.lock, ts = 1.7f, id = "MSRC$k") { app.chooseModSource(t, k) { s.invalidate() } }
            val dn = if (dst < 0) "→ choose target" else "→ " + proj.paramName(t, dst).ifEmpty { "param $dst" }
            s.btn(c, RectF(card.left + .4f * u, card.centerY() + .2f * u, card.left + bw, card.bottom - .4f * u), dn, false,
                if (dst >= 0) Theme.panel3 else Theme.panel, ts = 1.7f, id = "MDST$k") { app.chooseModDest(t, k) { s.invalidate() } }
            val kr = RectF(card.left + bw + .3f * u, card.top, card.right, card.bottom)
            if (on) s.paramKnob(c, kr, t, P_MOD_AMT0 + k, Theme.lock, "Amount")
            else s.label(c, "off", kr.centerX(), kr.centerY() + .6f * u, 1.8f, Theme.dim)
        }
    }

    // ================================================================ Surge XT
    private var deep = false
    private var dGroup = 2
    private var dScene = 1
    private var dPage = 0
    private class SP(val id: Int, val full: String, var v: Float, val disp: String, val bip: Boolean, val short: String) {
        val prefix: String get() = full.removeSuffix(short).trim().removePrefix("A ").removePrefix("B ").trim()
    }
    private var cache: List<SP> = listOf()
    private var cacheKey = ""
    private var cacheTime = 0L

    private fun surgeHeader(c: Canvas, r: RectF, t: Int) {
        if (!SurgeInfo.built) {
            s.label(c, "This build doesn't include Surge XT — see the README (scripts/fetch-surge.sh)", r.left, r.top + 3.2f * u, 1.9f, Theme.lock, Paint.Align.LEFT); return }
        if (!SurgeInfo.ready) { s.label(c, "Preparing Surge XT sounds…", r.left, r.top + 3.2f * u, 1.9f, Theme.sub, Paint.Align.LEFT); return }
        val tr = s.tr
        val cur = SurgeInfo.current(t)
        var x = r.left
        s.btn(c, RectF(x, r.top, x + 5f * u, r.bottom), "◀", ts = 2.2f, id = "SXPREV") { step(t, -1) }; x += 5.5f * u
        s.btn(c, RectF(x, r.top, x + 20f * u, r.bottom), (cur?.category ?: "Category") + "  ▾", ts = 1.8f, id = "SXCAT") { pickCategory(t) }; x += 20.5f * u
        val nameW = r.right - x - 5.5f * u - 2 * 9.5f * u - 12.5f * u
        val name = if (SurgeInfo.isLoading(t)) "loading…" else (cur?.name ?: "—")
        s.btn(c, RectF(x, r.top, x + nameW, r.bottom), "$name  ▾", ts = 2f, id = "SXPATCH") { pickPatch(t, cur?.category) }; x += nameW + .5f * u
        s.btn(c, RectF(x, r.top, x + 5f * u, r.bottom), "▶", ts = 2.2f, id = "SXNEXT") { step(t, 1) }; x += 5.5f * u
        // FX bypass: tap toggles all Surge FX off / back to the patch; hold for the other modes
        val fxOff = tr.surgeFx == 3
        val fxLabel = when (tr.surgeFx) { 3 -> "FX OFF"; 0 -> "FX ALL"; 1 -> "NO SEND"; 2 -> "SCENE FX"; else -> "FX ON" }
        s.btn(c, RectF(x, r.top, x + 12f * u, r.bottom), fxLabel, fxOff || tr.surgeFx in 1..2, onCol = Theme.red, ts = 1.8f, id = "SXFX",
            long = { app.pickFromList("Surge XT effects", SurgeInfo.fxModes) { m -> SurgeInfo.setFx(t, m - 1, proj) } }) {
            SurgeInfo.setFx(t, if (fxOff) -1 else 3, proj) }
        x += 12.5f * u
        s.btn(c, RectF(x, r.top, x + 9f * u, r.bottom), "QUICK", !deep, onCol = Theme.tab, ts = 1.8f) { deep = false }; x += 9.5f * u
        s.btn(c, RectF(x, r.top, x + 9f * u, r.bottom), "DEEP", deep, onCol = Theme.tab, ts = 1.8f) { deep = true; cacheKey = "" }
    }

    private fun step(t: Int, d: Int) {
        val ps = SurgeInfo.patches; if (ps.isEmpty()) return
        val cur = SurgeInfo.current(t)
        val inCat = if (cur != null) ps.filter { it.category == cur.category } else ps
        val i = inCat.indexOfFirst { it.id == cur?.id }
        val next = inCat[((if (i < 0) 0 else i + d) % inCat.size + inCat.size) % inCat.size]
        SurgeInfo.load(t, next, proj); cacheKey = ""
    }
    private fun pickCategory(t: Int) {
        val cats = SurgeInfo.categories
        app.pickFromList("Surge XT category", cats) { k -> pickPatch(t, cats[k]) }
    }
    private fun pickPatch(t: Int, cat: String?) {
        val list = SurgeInfo.patches.filter { cat == null || it.category == cat }
        app.pickFromList(cat ?: "Surge XT patches", list.map { it.name }) { k -> SurgeInfo.load(t, list[k], proj); cacheKey = "" }
    }

    private val groups = listOf(2 to "OSC", 3 to "MIX", 4 to "FILTER", 5 to "ENV", 6 to "LFO", 7 to "FX", 0 to "GLOBAL")

    /** a deep knob was turned: p-lock it (giving it a slot if needed), drive its slot, or edit Surge directly */
    private fun deepSet(t: Int, p: SP, v: Float) {
        val tr = s.tr
        var k = SurgeInfo.slotFor(tr, p.id)
        if (k < 0 && s.editStep >= 0) {
            k = SurgeInfo.assign(t, p.id, p.short.ifEmpty { p.full }.take(14), p.v, proj)
            if (k < 0) { app.toast("All $SURGE_SLOTS lockable slots are in use — hold a knob with a dot to free one"); return }
        }
        if (k >= 0) s.setParam(t, surgeSlotParam(k), v)
        else Native.surgeSetParam(t, p.id, v)
        p.v = v; cacheTime = android.os.SystemClock.uptimeMillis()
    }

    private fun drawDeep(c: Canvas, a: RectF, t: Int) {
        val tr = s.tr
        var x = a.left
        val tabH = a.top + 4.6f * u
        for ((g, n) in groups) {
            s.btn(c, RectF(x, a.top, x + 9.5f * u, tabH), n, dGroup == g, onCol = Theme.tab, ts = 1.8f, id = "SXG$g") { dGroup = g; dPage = 0 }
            x += 10f * u
        }
        x += u
        for (sc in 1..2) {
            s.btn(c, RectF(x, a.top, x + 9f * u, tabH), "SCENE ${if (sc == 1) "A" else "B"}", dScene == sc, onCol = Theme.lock, ts = 1.7f, id = "SXS$sc") { dScene = sc; dPage = 0 }
            x += 9.5f * u
        }
        val now = android.os.SystemClock.uptimeMillis()
        val key = "$t/$dGroup/$dScene/${SurgeInfo.current(t)?.id}"
        if (key != cacheKey || (now - cacheTime > 400 && !s.dragging)) {
            cache = Native.surgeParams(t, dGroup, dScene).mapNotNull { line ->
                val f = line.split('\t')
                val id = f.getOrNull(0)?.toIntOrNull()
                if (f.size < 6 || id == null) null
                else SP(id, f[1], f[2].toFloatOrNull() ?: 0f, f[3], f[4] == "1", f[5])
            }
            cacheKey = key; cacheTime = now
        }
        // group the knobs into panels by what they belong to (Osc 1, LFO 2, ...)
        val panels = LinkedHashMap<String, ArrayList<SP>>()
        for (p in cache) panels.getOrPut(p.prefix.ifEmpty { groups.first { it.first == dGroup }.second }) { ArrayList() }.add(p)
        val body = RectF(a.left, tabH + u, a.right, a.bottom - 2.6f * u)
        val kw = 12.5f * u; val kh = 14f * u; val ph = kh + 3.4f * u
        // lay panels out in rows, splitting into pages
        class Placed(val title: String, val items: List<SP>, val r: RectF)
        val pages = ArrayList<ArrayList<Placed>>(); var page = ArrayList<Placed>()
        var px = body.left; var py = body.top
        for ((title, items) in panels) {
            var rest: List<SP> = items
            while (rest.isNotEmpty()) {
                val perRow = ((body.width() - 1.6f * u) / kw).toInt().coerceAtLeast(1)
                val fitHere = ((body.right - px - 1.6f * u) / kw).toInt()
                if (fitHere < minOf(rest.size, 3) && px > body.left) { px = body.left; py += ph + .8f * u }
                if (py + ph > body.bottom && page.isNotEmpty()) { pages.add(page); page = ArrayList(); px = body.left; py = body.top }
                val n = minOf(rest.size, ((body.right - px - 1.6f * u) / kw).toInt().coerceAtMost(perRow).coerceAtLeast(1))
                val w = n * kw + 1.6f * u
                page.add(Placed(title, rest.take(n), RectF(px, py, px + w, py + ph)))
                rest = rest.drop(n)
                px += w + .8f * u
            }
        }
        if (page.isNotEmpty()) pages.add(page)
        if (dPage >= pages.size) dPage = 0
        if (pages.size > 1) {
            for (pg in pages.indices) s.btn(c, RectF(a.right - (pages.size - pg) * 6f * u, a.top, a.right - (pages.size - pg) * 6f * u + 5.5f * u, tabH),
                "${pg + 1}", pg == dPage, onCol = Theme.tab, ts = 1.8f, id = "SXP$pg") { dPage = pg }
        }
        if (cache.isEmpty()) s.label(c, "Nothing to edit here for this patch", body.centerX(), body.top + 10f * u, 2f, Theme.sub)
        for (pl in pages.getOrElse(dPage) { arrayListOf() }) {
            s.panel(c, pl.r, pl.title)
            for ((k, p) in pl.items.withIndex()) {
                val r = RectF(pl.r.left + .8f * u + k * kw, pl.r.top + 3f * u, pl.r.left + .8f * u + (k + 1) * kw, pl.r.top + 3f * u + kh)
                val slot = SurgeInfo.slotFor(tr, p.id)
                val pi = if (slot >= 0) surgeSlotParam(slot) else -1
                val v = if (pi >= 0) s.paramValue(t, pi) else p.v
                val locked = pi >= 0 && s.lockedHere(t, pi)
                val label = p.short.ifEmpty { p.full }
                s.knob(c, r, label, v, if (locked) "${(v * 100).toInt()}%" else p.disp, Theme.trackCol[t], "SXK${p.id}", bipolar = p.bip, locked = locked,
                    reset = if (pi >= 0) ({ s.resetParam(t, pi) }) else null,
                    long = {
                        if (slot >= 0) { SurgeInfo.free(t, slot, proj); app.toast("$label: no longer lockable") }
                        else if (SurgeInfo.assign(t, p.id, label, p.v, proj) >= 0) app.toast("$label: now lockable and in QUICK")
                        else app.toast("All $SURGE_SLOTS lockable slots are in use")
                    }) { nv -> deepSet(t, p, nv) }
                if (slot >= 0) { s.fill.color = Theme.orange; c.drawCircle(r.right - 1.2f * u, r.top + 1.2f * u, .55f * u, s.fill) }
            }
        }
        s.label(c, "Hold a step in SEQ, then turn a knob here to p-lock it (it gets an orange dot). Hold a knob to make it lockable or free it. Tap FX to bypass Surge's effects; hold FX for more options.",
            a.left, a.bottom - .6f * u, 1.6f, Theme.sub, Paint.Align.LEFT)
    }

    private fun secWidth(sec: Sec, scale: Float): Float {
        var n = 0f
        for (i in sec.cells) n += if (i == -1) 1.3f else 1f
        return n * 8.4f * u * scale + 1.6f * u
    }

    private fun flow(secs: List<Sec>, width: Float, scale: Float): List<List<Sec>> {
        val rows = ArrayList<ArrayList<Sec>>()
        var cur = ArrayList<Sec>(); var w = 0f
        for (sec in secs) {
            val sw = secWidth(sec, scale) + .8f * u
            if (cur.isNotEmpty() && w + sw > width + .8f * u) { rows.add(cur); cur = ArrayList(); w = 0f }
            cur.add(sec); w += sw
        }
        if (cur.isNotEmpty()) rows.add(cur)
        return rows
    }

    private fun choosePatch(k: Int) {
        val t = s.selTrack
        if (s.editStep >= 0) { s.setParam(t, 0, (k + .5f) / 8f); return }   // p-lock just the wiring on this step
        val tr = s.tr
        tr.applyPatch(k)
        for (i in 0 until TRACK_PARAMS) Native.setParam(t, i, tr.params[i])
    }
}
