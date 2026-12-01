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
    fun requestPatch(t: Int, rel: String?) { pending[t] = rel; gen[t] = -1 }

    fun load(t: Int, p: SurgePatch, proj: Project) {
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
            Native.surgeState(t, st)
            if (st[0] < 0 && st[1] == 0) continue          // engine not swapped in yet
            if (patches.isEmpty()) {
                patches = Native.surgePatches(t).mapIndexed { i, s ->
                    val f = s.split('\t'); SurgePatch(i, f.getOrElse(0) { "" }, f.getOrElse(1) { "?" }, f.getOrElse(2) { "" })
                }
            }
            pending[t]?.let { rel ->
                pending[t] = null
                patches.firstOrNull { it.rel == rel }?.let { load(t, it, proj) }
                changed = true
            }
            val ld = st[2] == 1
            if (ld != loading[t]) { loading[t] = ld; changed = true }
            if (st[1] != gen[t] && !ld) {
                gen[t] = st[1]; curPatch[t] = st[0]
                macros[t] = Native.surgeMacroNames(t)
                current(t)?.let { proj.tracks[t].surgePatch = it.rel }
                changed = true
            }
        }
        return changed
    }
}
