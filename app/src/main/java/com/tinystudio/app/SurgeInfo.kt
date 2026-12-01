package com.tinystudio.app

import android.content.Context
import java.io.File
import java.util.zip.ZipInputStream

/** One Surge XT factory patch. */
class SurgePatch(val id: Int, val category: String, val name: String, val path: String) {
    /** path below the Surge data folder (stable across installs), e.g. "patches_factory/Leads/Thing.fxp" */
    val rel: String get() { val i = path.indexOf("patches_"); return if (i >= 0) path.substring(i) else path }
}

/**
 * Surge XT state on the UI side: the factory data on disk, the patch list, and per-track patch /
 * macro names (polled from the engine, since patches load on Surge's own background thread).
 */
object SurgeInfo {
    val built: Boolean by lazy { try { Native.surgeAvailable() } catch (_: Throwable) { false } }
    @Volatile var ready = false
        private set
    var patches: List<SurgePatch> = listOf()
        private set
    val categories: List<String> get() = patches.map { it.category }.distinct()
    private val curPatch = IntArray(TRACKS) { -1 }
    private val gen = IntArray(TRACKS) { -1 }
    private val loading = BooleanArray(TRACKS)
    private val macros = Array(TRACKS) { arrayOf<String>() }
    private val pending = arrayOfNulls<String>(TRACKS)
    private val keepSlots = BooleanArray(TRACKS)
    private val st = IntArray(3)

    /** Unpack assets/surge-data.zip (factory patches + wavetables) once per app version. Call off the UI thread. */
    fun prepare(ctx: Context, versionCode: Long) {
        if (!built) return
        val dir = File(ctx.filesDir, "surge-data")
        val home = File(ctx.filesDir, "surge-home").apply { mkdirs() }
        val marker = File(dir, ".version")
        val have = try { ctx.assets.list("")?.contains("surge-data.zip") == true } catch (_: Exception) { false }
        if (!have) return
        if (!marker.exists() || marker.readText() != versionCode.toString()) {
            dir.deleteRecursively(); dir.mkdirs()
            ZipInputStream(ctx.assets.open("surge-data.zip").buffered()).use { zin ->
                while (true) {
                    val e = zin.nextEntry ?: break
                    val out = File(dir, e.name)
                    if (!out.canonicalPath.startsWith(dir.canonicalPath)) continue
                    if (e.isDirectory) out.mkdirs()
                    else { out.parentFile?.mkdirs(); out.outputStream().use { zin.copyTo(it) } }
                }
            }
            marker.writeText(versionCode.toString())
        }
        Native.surgeInit(dir.absolutePath + "/", home.absolutePath)
        ready = true
    }

    fun isSurge(p: Project, t: Int) = p.tracks[t].machine == SURGEXT
    fun current(t: Int): SurgePatch? = patches.getOrNull(curPatch[t])
    fun isLoading(t: Int) = loading[t]
    fun macroLabel(t: Int, i: Int): String? {
        val l = macros[t].getOrNull(i)?.trim() ?: return null
        return if (l.isEmpty() || l == "-") null else "M${i + 1} $l"
    }

    /** ask for a patch (by its stored path) once the track's Surge engine exists */
    fun requestPatch(t: Int, rel: String?) { pending[t] = rel; gen[t] = -1; keepSlots[t] = true }

    val fxModes = listOf("As the patch has it", "All FX on", "No send FX", "Scene FX only", "All FX off")
    fun setFx(t: Int, mode: Int, proj: Project) { proj.tracks[t].surgeFx = mode; Native.surgeSetFxMode(t, mode) }

    fun slotFor(tr: TrackData, id: Int) = tr.surgeSlots.indexOf(id)
    fun modId(ptag: Int, src: Int, sc: Int, idx: Int) = 1000000 + ((ptag * 64 + src) * 4 + sc) * 8 + idx

    // ---- Surge modulation routings: remembered in the project once edited
    private val modsDirty = BooleanArray(TRACKS)
    fun modsChanged(t: Int) { modsDirty[t] = true }
    private fun snapshotMods(t: Int, proj: Project) {
        proj.tracks[t].surgeMods = Native.surgeMods(t).mapNotNull { l ->
            val f = l.split('\t'); if (f.size < 5) null else "${f[0]},${f[1]},${f[2]},${f[3]},${f[4]}"
        }
    }
    private fun restoreMods(t: Int, saved: List<String>) {
        for (l in Native.surgeMods(t)) { val f = l.split('\t'); if (f.size >= 4) Native.surgeClearMod(t, f[0].toInt(), f[1].toInt(), f[2].toInt(), f[3].toInt()) }
        for (l in saved) {
            val f = l.split(','); if (f.size < 5) continue
            Native.surgeSetMod(t, f[0].toIntOrNull() ?: continue, f[1].toIntOrNull() ?: continue, f[2].toIntOrNull() ?: 0, f[3].toIntOrNull() ?: 0, f[4].toFloatOrNull() ?: .5f)
        }
    }

    /** make a Surge parameter p-lockable by giving it a deep slot; returns the slot or -1 if all are used */
    fun assign(t: Int, id: Int, name: String, value: Float, proj: Project): Int {
        val tr = proj.tracks[t]
        slotFor(tr, id).let { if (it >= 0) return it }
        val k = tr.surgeSlots.indexOf(-1)
        if (k < 0) return -1
        tr.surgeSlots[k] = id; tr.surgeSlotNames[k] = name
        val pi = surgeSlotParam(k)
        tr.params[pi] = value; Native.setParam(t, pi, value)
        Native.surgeSetSlot(t, k, id)
        return k
    }

    fun free(t: Int, k: Int, proj: Project) {
        val tr = proj.tracks[t]
        tr.surgeSlots[k] = -1; tr.surgeSlotNames[k] = ""
        Native.surgeSetSlot(t, k, -1)
        val pi = surgeSlotParam(k)
        for ((p, pd) in proj.patterns.withIndex()) for (i in 0 until MAX_STEPS) {
            if (pd.steps[t][i].lock[pi] >= 0f) { pd.steps[t][i].lock[pi] = -1f; Native.setLock(p, t, i, pi, -1f) }
        }
        for (d in proj.lfos) for (j in 0 until 3) if (d.dest[j] == t * DEST_STRIDE + pi) d.dest[j] = -1
        for (j in 0 until MOD_SLOTS) if (tr.modDst[j] == pi) { tr.modDst[j] = -1; proj.pushMod(t, j) }
        for (j in 0 until 4) proj.pushLfo(j)
    }

    /** after a patch loads: re-attach the deep slots. From a saved project keep their saved values,
     *  after browsing take the new patch's own values. */
    private fun reattach(t: Int, proj: Project) {
        val tr = proj.tracks[t]
        Native.surgeSetFxMode(t, tr.surgeFx)
        if (keepSlots[t]) tr.surgeMods?.let { restoreMods(t, it) }
        else {
            // a different patch: its routings are its own, so slots pointing at the old patch's routings go
            tr.surgeMods = null
            for (k in 0 until SURGE_SLOTS) if (tr.surgeSlots[k] >= 1000000) free(t, k, proj)
        }
        for (k in 0 until SURGE_SLOTS) {
            val id = tr.surgeSlots[k]; if (id < 0) continue
            if (!keepSlots[t]) { val v = Native.surgeGetParam(t, id); val pi = surgeSlotParam(k); tr.params[pi] = v; Native.setParam(t, pi, v) }
            Native.surgeSetSlot(t, k, id)
        }
        keepSlots[t] = false
    }

    fun load(t: Int, p: SurgePatch, proj: Project) {
        keepSlots[t] = false
        Native.surgeLoadPatch(t, p.id)
        proj.tracks[t].surgePatch = p.rel
        curPatch[t] = p.id; loading[t] = true
    }

    /** poll the engine (called from the UI ticker); returns true if something changed */
    fun poll(proj: Project): Boolean {
        if (!ready) return false
        var changed = false
        for (t in 0 until TRACKS) {
            if (!isSurge(proj, t)) continue
            if (modsDirty[t] && !loading[t]) { modsDirty[t] = false; snapshotMods(t, proj) }
            Native.surgeState(t, st)
            if (st[0] < 0 && st[1] == 0) continue          // engine not swapped in yet
            if (patches.isEmpty()) {
                patches = Native.surgePatches(t).mapIndexed { i, s ->
                    val f = s.split('\t'); SurgePatch(i, f.getOrElse(0) { "" }, f.getOrElse(1) { "?" }, f.getOrElse(2) { "" })
                }
            }
            val rel = pending[t]
            if (rel != null) {
                pending[t] = null
                val p = patches.firstOrNull { it.rel == rel }
                if (p != null) { Native.surgeLoadPatch(t, p.id); curPatch[t] = p.id; loading[t] = true; changed = true; continue }
            }
            val ld = st[2] == 1
            if (ld != loading[t]) { loading[t] = ld; changed = true }
            if (st[1] != gen[t] && !ld) {
                gen[t] = st[1]; curPatch[t] = st[0]
                macros[t] = Native.surgeMacroNames(t)
                current(t)?.let { proj.tracks[t].surgePatch = it.rel }
                reattach(t, proj)
                changed = true
            }
        }
        return changed
    }
}
