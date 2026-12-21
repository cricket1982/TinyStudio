package com.tinystudio.app

/** JNI bridge to the C++ engine (libtinystudio.so). */
object Native {
    init { System.loadLibrary("tinystudio") }

    @JvmStatic external fun start()
    @JvmStatic external fun stop()
    @JvmStatic external fun sampleRate(): Int

    @JvmStatic external fun play()
    @JvmStatic external fun halt()
    @JvmStatic external fun panic()
    @JvmStatic external fun setBpm(v: Float)
    @JvmStatic external fun setSwing(v: Float)
    @JvmStatic external fun setFill(on: Boolean)
    @JvmStatic external fun queuePattern(p: Int)

    @JvmStatic external fun setParam(track: Int, index: Int, value: Float)
    @JvmStatic external fun setMaster(index: Int, value: Float)
    @JvmStatic external fun setMute(track: Int, mute: Boolean)
    @JvmStatic external fun setSolo(track: Int, solo: Boolean)
    @JvmStatic external fun setFx(id: Int, on: Boolean)
    @JvmStatic external fun setLfo(i: Int, wave: Int, rate: Float, sync: Boolean, retrig: Boolean)
    @JvmStatic external fun setLfoDest(i: Int, slot: Int, dest: Int, depth: Float)
    @JvmStatic external fun setFxXY(x: Float, y: Float)
    @JvmStatic external fun setMachine(track: Int, machine: Int)
    @JvmStatic external fun setSong(patterns: IntArray, repeats: IntArray)
    @JvmStatic external fun setSongMode(on: Boolean, loop: Boolean, startRow: Int)

    @JvmStatic external fun setStep(
        pattern: Int, track: Int, step: Int, on: Int, vel: Int, prob: Int, cond: Int,
        ratchet: Int, chord: Int, note: Int, micro: Int, len: Float, n2: Int, n3: Int, n4: Int
    )
    /** chance + condition for a step's p-locks; flags bit0 = roll each lock separately, bit1 = lock-only step */
    @JvmStatic external fun setArp(t: Int, on: Int, mode: Int, rate: Int, oct: Int, gate: Int, ramp: Int, reps: Int, hold: Int)
    @JvmStatic external fun lfoView(out: FloatArray)
    @JvmStatic external fun setStepLockRules(p: Int, t: Int, i: Int, lprob: Int, lcond: Int, lflags: Int)
    @JvmStatic external fun setLock(pattern: Int, track: Int, step: Int, param: Int, value: Float)
    @JvmStatic external fun setLength(pattern: Int, track: Int, len: Int)
    @JvmStatic external fun setRes(pattern: Int, track: Int, res: Int)
    @JvmStatic external fun setInsert(track: Int, slot: Int, type: Int)
    @JvmStatic external fun setMasterFx(slot: Int, type: Int)
    /** send effect A (track Dly sends) or B (track Rev sends) */
    @JvmStatic external fun setSendFx(slot: Int, type: Int)
    /** Airwindows effects 1..n: "name\tcategory\tdescription\theavy(0/1)\tparams" */
    @JvmStatic external fun fxList(): Array<String>
    @JvmStatic external fun fxParamName(type: Int, p: Int): String
    /** insert = Dry/Wet style controls start part-wet (sends stay fully wet) */
    @JvmStatic external fun fxParamDefault(type: Int, p: Int, insert: Boolean): Float
    @JvmStatic external fun fxParamText(type: Int, p: Int, v: Float): String
    @JvmStatic external fun warmup()
    @JvmStatic external fun clearPatterns()

    @JvmStatic external fun noteOn(track: Int, note: Int, vel: Float)
    @JvmStatic external fun noteOff(track: Int, note: Int)

    @JvmStatic external fun loadSample(track: Int, l: FloatArray, r: FloatArray, sampleRate: Float)
    @JvmStatic external fun setSlices(track: Int, starts: IntArray)
    /** mod matrix slot: source (0 off, 1 env, 2 track LFO, 3 vel, 4 note, 5 random, 6..9 LFO 1-4) -> track param */
    @JvmStatic external fun setModSlot(track: Int, slot: Int, src: Int, dst: Int)

    // ---- Surge XT (only present when the app was built with the Surge source)
    @JvmStatic external fun surgeAvailable(): Boolean
    @JvmStatic external fun surgeInit(dataPath: String, home: String)
    @JvmStatic external fun surgeLoadPatch(track: Int, id: Int)
    /** [0] current patch id (-1 = track isn't Surge), [1] load counter, [2] 1 while loading */
    @JvmStatic external fun surgeState(track: Int, out: IntArray)
    /** "category\tname\tpath" per patch id */
    @JvmStatic external fun surgePatches(track: Int): Array<String>
    @JvmStatic external fun surgeMacroNames(track: Int): Array<String>
    /** "id\tname\tvalue01\tdisplay\tbipolar" for one control group (0 global 2 osc 3 mix 4 filter 5 env 6 lfo 7 fx), scene 1 = A, 2 = B */
    @JvmStatic external fun surgeParams(track: Int, group: Int, scene: Int): Array<String>
    @JvmStatic external fun surgeSetParam(track: Int, id: Int, v: Float)
    @JvmStatic external fun surgeGetParam(track: Int, id: Int): Float
    /** assign a Surge parameter to deep slot k (track param surgeSlotParam(k)); -1 frees it */
    @JvmStatic external fun surgeSetSlot(track: Int, k: Int, id: Int)
    /** -1 as the patch has it, 0 all FX, 1 no send FX, 2 scene FX only, 3 no FX */
    @JvmStatic external fun surgeSetFxMode(track: Int, mode: Int)
    /** Surge's modulation routings: "ptag\tsource\tsourceScene\tindex\tknob\tsourceName\ttargetName\ttargetScene" (knob 0.5 = none) */
    @JvmStatic external fun surgeMods(track: Int): Array<String>
    @JvmStatic external fun surgeModSources(track: Int): Array<String>
    @JvmStatic external fun surgeModTargets(track: Int, source: Int, scene: Int): Array<String>
    @JvmStatic external fun surgeSetMod(track: Int, ptag: Int, source: Int, sourceScene: Int, index: Int, knob: Float)
    @JvmStatic external fun surgeClearMod(track: Int, ptag: Int, source: Int, sourceScene: Int, index: Int)

    /** [0]=playing [1]=pattern [2..9]=step per track [10..17]=trigger counters [18]=peak*1000
     *  [19..26]=track peaks*1000 [27]=song row [28]=song repeat [29]=compressor GR dB*100 [30..33]=LFO values*1000
     *  [34..41]=mod envelope per track*1000 */
    @JvmStatic external fun status(out: IntArray)
    @JvmStatic external fun relPos(): Double
    /** sequencer position (1/16 steps since pattern start) audible at an uptimeMillis moment, NaN if stopped */
    @JvmStatic external fun posAtTime(uptimeMs: Long): Double
    @JvmStatic external fun skipStep(track: Int, k: Long)
    @JvmStatic external fun setClick(on: Boolean)
}
