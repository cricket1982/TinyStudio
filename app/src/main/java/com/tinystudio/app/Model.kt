package com.tinystudio.app

import org.json.JSONArray
import org.json.JSONObject
import kotlin.math.roundToInt

const val TRACKS = 8
const val MAX_STEPS = 128
const val PATTERNS = 8
const val TRACK_PARAMS = 64   // 0-11 sound, 12-15 mix, 16-23 inserts, 24-39 sound page 2, 40-47 insert extras, 48-51 mod sources, 52-59 matrix amounts
const val MOD_SLOTS = 8
const val P_MENV_A = 48; const val P_MENV_D = 49; const val P_MLFO_RATE = 50; const val P_MLFO_SHAPE = 51; const val P_MOD_AMT0 = 52
const val SERGE = 25
const val SURGEXT = 26
const val COMPLEX = 27
const val SLOPES = 28
const val PLAITS = 29
const val SURGE_SLOTS = 13
fun surgeSlotParam(k: Int) = if (k < 9) 31 + k else 60 + (k - 9)
fun surgeSlotOf(i: Int) = when (i) { in 31..39 -> i - 31; in 60..63 -> 9 + (i - 60); else -> -1 }
const val DEST_STRIDE = 64
const val MASTER_PARAMS = 56   // 0..12 master + compressor, 16..31 master FX (4 slots x 3 controls + mix), 40..55 FX controls 4-6

enum class Kind { DRUM, SLICER, SYNTH, GRAIN }

class MachineDef(val name: String, val short: String, val kind: Kind, val params: List<String>, val defaults: List<Float>,
                 val params2: List<String> = listOf(), val defaults2: List<Float> = listOf())

object Defs {
    val machines = listOf(
        MachineDef("BD Classic", "BD", Kind.DRUM,
            listOf("Pitch", "Decay", "Sweep", "SwpTime", "Click", "Drive", "Tone", "Noise"),
            listOf(.35f, .45f, .5f, .35f, .3f, 0f, .7f, 0f)),
        MachineDef("SD Classic", "SD", Kind.DRUM,
            listOf("Pitch", "Decay", "Snappy", "NzDecay", "NzTone", "Detune", "Sweep", "Drive"),
            listOf(.4f, .35f, .55f, .4f, .5f, .4f, .2f, 0f)),
        MachineDef("HH Metal", "HH", Kind.DRUM,
            listOf("Tune", "Decay", "Color", "Metal", "Reso", "Drive"),
            listOf(.5f, .15f, .6f, .6f, .3f, 0f)),
        MachineDef("Clap", "CP", Kind.DRUM,
            listOf("Tone", "Decay", "Spread", "Reps", "Q", "Drive", "Room"),
            listOf(.5f, .4f, .4f, .5f, .3f, 0f, .4f)),
        MachineDef("FM Perc", "FM", Kind.DRUM,
            listOf("Pitch", "Decay", "Ratio", "FM Amt", "FM Dec", "Sweep", "Noise", "Drive"),
            listOf(.45f, .35f, .3f, .4f, .3f, .2f, .05f, 0f)),
        MachineDef("Metal Bell", "CB", Kind.DRUM,
            listOf("Pitch", "Decay", "Detune", "Tone", "Reso", "Drive"),
            listOf(.5f, .3f, .45f, .4f, .3f, 0f)),
        MachineDef("PM Drum", "PMD", Kind.DRUM,
            listOf("Pitch", "Decay", "Damp", "Tension", "Strike", "Hardness", "Wires", "Shape", "Drive"),
            listOf(.3f, .45f, .4f, .3f, .3f, .5f, 0f, 0f, 0f)),
        MachineDef("PM Cymbal", "PMC", Kind.DRUM,
            listOf("Pitch", "Decay", "Damp", "Spread", "Strike", "Hardness", "Sizzle", "Bell", "Drive"),
            listOf(.4f, .55f, .3f, .6f, .5f, .7f, .4f, .2f, 0f)),
        MachineDef("PM Bar", "PMB", Kind.DRUM,
            listOf("Pitch", "Decay", "Damp", "Material", "Strike", "Hardness", "Tube", "Noise", "Drive"),
            listOf(.5f, .45f, .3f, .5f, .3f, .5f, .3f, .05f, 0f)),
        MachineDef("Slicer", "SLC", Kind.SLICER,
            listOf("Pitch", "Start", "Length", "Decay", "Reverse", "Filter", "Reso", "Drive", "Choke", "Gain", "Gate", "Release"),
            listOf(.5f, 0f, 1f, 1f, 0f, .5f, .2f, 0f, 1f, .77f, 1f, .15f)),
        MachineDef("Poly Synth", "SYN", Kind.SYNTH,
            listOf("Wave", "Detune", "Sub", "Cutoff", "Reso", "FEnv", "Attack", "Decay", "Sustain", "Release", "Vibrato", "Drive"),
            listOf(0f, .3f, .2f, .45f, .3f, .35f, .05f, .4f, .6f, .35f, 0f, 0f)),
        MachineDef("Granular", "GRN", Kind.GRAIN,
            listOf("Position", "Size", "Density", "Spray", "Pitch", "Jitter", "Spread", "Reverse", "Scan", "Attack", "Release", "Tone"),
            listOf(.3f, .5f, .5f, .2f, .5f, .1f, .5f, 0f, .5f, .25f, .4f, .85f)),
        MachineDef("FM Poly", "FMS", Kind.SYNTH,
            listOf("Ratio", "Fine", "Index", "IdxEnv", "IdxDec", "Feedbk", "Attack", "Decay", "Sustain", "Release", "Vibrato", "Drive"),
            listOf(.1f, .5f, .2f, .35f, .35f, .1f, .02f, .45f, .5f, .35f, 0f, 0f)),
        MachineDef("PM String", "STR", Kind.SYNTH,
            listOf("Decay", "Damp", "Pick", "Bright", "Body", "Detune", "Release", "Drive"),
            listOf(.55f, .35f, .3f, .6f, .3f, .2f, .35f, 0f)),
        MachineDef("Chip Perc", "CHP", Kind.DRUM,
            listOf("Pitch", "Decay", "Sweep", "SwpTime", "Noise", "Metal", "Bits", "Rate", "Duty"),
            listOf(.45f, .3f, .3f, .3f, .2f, 0f, .3f, .1f, .5f)),
        MachineDef("KS Drum", "KSD", Kind.DRUM,
            listOf("Pitch", "Decay", "Blend", "Bright", "Damp", "Bend", "Drive"),
            listOf(.35f, .4f, .5f, .7f, .3f, .3f, 0f)),
        MachineDef("Vox Perc", "VOX", Kind.DRUM,
            listOf("Vowel", "Decay", "Pitch", "Breath", "Shift", "Sweep", "Q", "Drive"),
            listOf(.3f, .3f, .4f, .5f, .5f, .5f, .4f, 0f)),
        MachineDef("West Coast", "WST", Kind.SYNTH,
            listOf("Ratio", "FM", "Fold", "Symm", "FoldEnv", "Vibrato", "Attack", "Decay", "Sustain", "Release", "LPG Res", "Drive"),
            listOf(.1f, .3f, .3f, .5f, .4f, 0f, .05f, .45f, .3f, .4f, .2f, 0f)),
        MachineDef("Phase Dist", "PD", Kind.SYNTH,
            listOf("Wave", "DCW", "DCW Env", "DCW Dec", "Reso", "Detune", "Attack", "Decay", "Sustain", "Release", "Vibrato", "Drive"),
            listOf(0f, .3f, .5f, .4f, .3f, .3f, .03f, .5f, .6f, .4f, 0f, 0f)),
        MachineDef("Formant", "FMT", Kind.SYNTH,
            listOf("Vowel", "VowelEnv", "Shift", "Q", "Breath", "Detune", "Attack", "Decay", "Sustain", "Release", "Vibrato", "Drive"),
            listOf(.2f, .65f, .5f, .5f, .1f, .3f, .1f, .5f, .7f, .45f, .2f, 0f)),
        MachineDef("Sampler", "SMP", Kind.DRUM,
            listOf("Pitch", "Start", "Length", "Decay", "Reverse", "Filter", "Reso", "Drive", "Choke", "Gain", "Gate", "Release"),
            listOf(.5f, 0f, 1f, 1f, 0f, .5f, .2f, 0f, 1f, .77f, 0f, .15f)),
        MachineDef("PM Voice", "VOC", Kind.SYNTH,
            listOf("Vowel", "Lips", "Throat", "Tension", "Breath", "Vibrato", "Attack", "Decay", "Sustain", "Release", "Jitter", "Drive"),
            listOf(0f, 0f, .4f, .5f, .15f, .25f, .08f, .5f, .8f, .35f, .3f, 0f)),
        MachineDef("FM4", "FM4", Kind.SYNTH,
            listOf("Algo", "Feedbk", "Op1 Rat", "Op1 Lvl", "Op2 Rat", "Op2 Lvl", "Op3 Rat", "Op3 Lvl", "Op4 Rat", "Op4 Lvl", "Vibrato", "Drive"),
            listOf(.05f, .1f, .1f, .85f, .1f, .5f, .17f, .3f, .1f, .2f, 0f, 0f),
            listOf("Op1 Dec", "Op1 Sus", "Op2 Dec", "Op2 Sus", "Op3 Dec", "Op3 Sus", "Op4 Dec", "Op4 Sus",
                   "Attack", "Release", "Detune", "VelSens", "Cutoff", "Reso", "FEnv", "FEnvDec"),
            listOf(.5f, .7f, .4f, .4f, .35f, .2f, .3f, .1f, .02f, .35f, .1f, .5f, 1f, .2f, 0f, .4f)),
        MachineDef("Analog", "ANA", Kind.SYNTH,
            listOf("Osc1", "Osc2", "Tune2", "Fine2", "Mix", "Sub", "Noise", "Cutoff", "Reso", "FEnv", "Drive", "Glide"),
            listOf(0f, 0f, .5f, .55f, .5f, 0f, 0f, .45f, .2f, .75f, 0f, 0f),
            listOf("F Atk", "F Dec", "F Sus", "F Rel", "A Atk", "A Dec", "A Sus", "A Rel",
                   "FiltType", "KeyTrk", "PWM", "Sync", "Unison", "Vel>Filt", "Vel>Amp", "Vibrato"),
            listOf(.02f, .45f, .3f, .4f, .02f, .5f, .8f, .4f, .3f, .5f, 0f, 0f, 0f, .3f, .5f, 0f)),
        MachineDef("Wavetable", "WT", Kind.SYNTH,
            listOf("Table", "Position", "PosEnv", "LFO Dep", "LFO Rate", "Detune", "Unison", "Sub", "Cutoff", "Reso", "FEnv", "Drive"),
            listOf(.01f, .3f, .5f, 0f, .3f, .3f, 0f, 0f, .55f, .2f, .7f, 0f),
            listOf("P Atk", "P Dec", "P Sus", "P Rel", "F Atk", "F Dec", "F Sus", "F Rel",
                   "A Atk", "A Dec", "A Sus", "A Rel", "FiltType", "KeyTrk", "Vel>Amp", "Vibrato"),
            listOf(.02f, .5f, .4f, .4f, .02f, .45f, .3f, .4f, .02f, .5f, .8f, .4f, 0f, .5f, .5f, 0f)),
        MachineDef("Serge", "SRG", Kind.SYNTH,
            listOf("Patch", "Tune", "Fine", "Shape", "Fold", "Symm", "Cutoff", "Q", "Mode", "Ratio", "ModAmt", "Drive"),
            listOf(.06f, .5f, .5f, .7f, .35f, .5f, .55f, .3f, 0f, .15f, .4f, .1f),
            listOf("S1 Rise", "S1 Fall", "S1 Curve", "S1 Cycle", "S2 Rise", "S2 Fall", "S2 Curve", "S2 Cycle",
                   "S1>Cut", "S1>Fold", "S1>Pitch", "S2 Hold", "Glide", "Noise", "Spread", "VelSens"),
            listOf(.05f, .45f, .5f, 0f, .05f, .5f, .5f, 0f, .75f, .65f, .5f, 1f, 0f, 0f, .5f, .5f)),
        MachineDef("Surge XT", "SXT", Kind.SYNTH,
            listOf("Macro 1", "Macro 2", "Macro 3", "Macro 4", "Macro 5", "Macro 6", "Macro 7", "Macro 8", "Cutoff", "Reso", "Attack", "Release"),
            List(12) { .5f },
            listOf("Decay", "Sustain", "Env>Filt", "F Decay", "Pitch", "Volume", "Width"),
            List(7) { .5f }),
        MachineDef("Complex", "CPX", Kind.SYNTH,
            listOf("Patch", "Tune", "Fine", "Shape", "Timbre", "Symm", "Ratio", "FM", "AM", "Tone", "Res", "Drive"),
            List(12) { .5f },
            listOf("E1 Rise", "E1 Fall", "E1 Curve", "E1 Loop", "E1 Ratio", "E1>FM", "E1>Timbre", "E1>Pitch",
                   "E2 Rise", "E2 Fall", "E2 Mode", "E2>Timbre", "ModFine", "Noise", "Spread", "VelSens"),
            List(16) { .5f }),
        MachineDef("Slopes", "SLP", Kind.SYNTH,
            listOf("Patch", "Tune", "Fine", "Skew", "Curve", "Shape", "Edge", "B Ratio", "B>Speed", "B>Skew", "Ring", "Drive"),
            List(12) { .5f },
            listOf("B Skew", "B Curve", "Comb", "Tone", "C Rise", "C Fall", "C Curve", "C Mode",
                   "C>Shape", "C>B", "C>Tone", "Glide", "Noise", "Sub", "Spread", "VelSens"),
            List(16) { .5f }),
        MachineDef("Plaits", "PLT", Kind.SYNTH,
            listOf("Model", "Tune", "Fine", "Harmonics", "Timbre", "Morph", "Decay", "Colour", "Env>Timb", "Env>Morph", "Env>FM", "Aux Mix"),
            listOf(8.5f / 24f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, 0f),
            listOf("Mode", "Glide", "Width", "Vel>Timb", "Vel>Lvl", "Voices", "Spread", "Level"),
            listOf(0f, 0f, .3f, .5f, .5f, 1f, .5f, .5f)),
    )
    /** order + group names for the machine picker */
    val pickerOrder = listOf(26, 29, 25, 27, 28, 0, 1, 2, 3, 4, 5, 14, 15, 16, 20, 6, 7, 8, 13, 21, 9, 11, 10, 23, 24, 12, 22, 17, 18, 19)
    fun group(m: Int) = when (m) {
        in 0..5 -> "Classic drum"; 14, 15, 16 -> "Unusual drum"; 6, 7, 8, 13, 21 -> "Physical model"
        9, 11, 20 -> "Sample"; SERGE -> "Serge modular"; SURGEXT -> "Surge XT (GPL-3)"; COMPLEX -> "West Coast complex osc"; SLOPES -> "Serge slopes"; PLAITS -> "Mutable Plaits (MIT)"; else -> "Synth"
    }
    val trackParams = listOf("Level", "Pan", "Delay", "Reverb")
    class InsertDef(val name: String, val params: List<String>, val defaults: List<Float>)
    val inserts = listOf(
        InsertDef("Off", listOf(), listOf()),
        InsertDef("Filter", listOf("Cutoff", "Reso", "Mode"), listOf(.6f, .3f, 0f)),
        InsertDef("Drive", listOf("Drive", "Tone", "Output"), listOf(.4f, .6f, .6f)),
        InsertDef("Crush", listOf("Bits", "Rate"), listOf(.5f, .3f)),
        InsertDef("Chorus", listOf("Rate", "Depth", "Delay"), listOf(.3f, .5f, .4f)),
        InsertDef("Phaser", listOf("Rate", "Depth", "Feedbk"), listOf(.3f, .7f, .5f)),
        InsertDef("Comp", listOf("Thresh", "Ratio", "Makeup"), listOf(.6f, .5f, .2f)),
        InsertDef("EQ", listOf("Low", "Mid", "High"), listOf(.5f, .5f, .5f)),
        InsertDef("Trem/Pan", listOf("Rate", "Depth", "Mode"), listOf(.5f, .6f, 0f)),
        InsertDef("Echo", listOf("Time", "Feedbk", "Tone"), listOf(.4f, .4f, .6f)),
        InsertDef("Ring Mod", listOf("Freq"), listOf(.4f)),
        InsertDef("Fold", listOf("Fold", "Symm"), listOf(.3f, .5f)),
        InsertDef("Tape", listOf("Drive", "Wobble", "Tone"), listOf(.3f, .3f, .6f)),
        InsertDef("Width", listOf("Width", "BassMono"), listOf(.6f, .5f)),
        InsertDef("Tape Deck", listOf("Saturate", "Warmth", "Wow", "Flutter", "WowRate", "Age"), listOf(.3f, .4f, .3f, .25f, .4f, .15f)),
        InsertDef("Reverb", listOf("Size", "Damp", "Level"), listOf(.5f, .4f, .3f)),
        InsertDef("Sync Delay", listOf("Time", "Feedbk", "PingPong", "Tone", "Mod"), listOf(.4f, .4f, .6f, .6f, .1f)),
        InsertDef("Auto Filter", listOf("Cutoff", "Reso", "EnvAmt", "LFORate", "LFODep", "Mode"), listOf(.35f, .45f, .75f, .3f, 0f, 0f)),
        InsertDef("Transient", listOf("Attack", "Sustain", "Output"), listOf(.65f, .5f, .5f)),
        InsertDef("Vinyl", listOf("Crackle", "Hiss", "Wear", "Warp"), listOf(.3f, .2f, .3f, .1f)),
        InsertDef("Exciter", listOf("Freq", "Amount", "Air"), listOf(.5f, .3f, .2f)),
        InsertDef("Gate", listOf("Thresh", "Release", "Range"), listOf(.3f, .3f, 1f)),
        InsertDef("Distortion", listOf("Type", "Drive", "Tone", "Bias", "Tight", "Output"), listOf(1.5f / 10f, .4f, .6f, .5f, .15f, 1f / 3f)),
        InsertDef("Dub Echo", listOf("Time", "Feedbk", "Tone", "Model", "Wear", "Spread"), listOf(5.5f / 14f, .5f, .45f, .5f / 6f, .35f, .6f)),
        InsertDef("Spring", listOf("Decay", "Tone", "Drip", "Tension", "LowCut", "Drive"), listOf(.5f, .5f, .6f, .5f, .3f, .25f)),
        InsertDef("Multi Filter", listOf("Type", "Cutoff", "Reso", "Drive", "Env", "EnvTime"), listOf(.05f, .55f, .3f, .1f, .5f, .3f)),
    )
    /** insert picker: groups (old weaker versions stay loadable but are hidden unless in use) */
    val insertGroups: List<Pair<String, List<Int>>> = listOf(
        "Drive" to listOf(22, 11, 3, 10),
        "Filter · EQ" to listOf(25, 17, 7, 20),
        "Delay · Space" to listOf(23, 16, 24, 15),
        "Modulation" to listOf(4, 5, 8, 13),
        "Dynamics" to listOf(6, 18, 21),
        "Colour" to listOf(14, 19),
    )
    val legacyInserts = listOf(1, 2, 9, 12)
    val distTypes = listOf("Soft", "Tube", "Overdrive", "Distortion", "Fuzz", "Rectify", "Fold", "Harmonic", "Transformer", "Destroy")
    val echoModels = listOf("Tape", "Space 2-head", "Space 3-head", "BBD", "Digital", "Cassette")
    val echoDivs = listOf("1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2", "1/2.", "1/1")
    val filterTypes = listOf("Ladder 24", "LP 12", "Band", "HP 12", "HP 24", "Notch", "Peak", "Comb +", "Comb −", "Vowel")
    private fun pick(list: List<String>, v: Float) = list[(v * (list.size - .01f)).toInt().coerceIn(0, list.size - 1)]
    private fun hz(v: Float, lo: Float, hi: Float): String { val f = lo * Math.pow((hi / lo).toDouble(), v.toDouble()); return if (f >= 1000) String.format("%.1fk", f / 1000) else "${f.roundToInt()}Hz" }
    private fun dbs(db: Float): String { val d = db.roundToInt(); return if (d > 0) "+${d}dB" else "${d}dB" }
    /** param index of insert control c (0..5) or mix (c = 6) in slot s - same layout for tracks and master */
    fun insIndex(s: Int, c: Int): Int = when { c == 6 -> 16 + s * 4 + 3; c < 3 -> 16 + s * 4 + c; else -> 40 + s * 4 + (c - 3) }
    /** inverse of insIndex: (slot, control) or null */
    fun insSlot(i: Int, slots: Int): Pair<Int, Int>? = when {
        i in 16 until 16 + slots * 4 -> { val s = (i - 16) / 4; val j = (i - 16) % 4; s to (if (j == 3) 6 else j) }
        i in 40 until 40 + slots * 4 -> { val s = (i - 40) / 4; val j = (i - 40) % 4; if (j == 3) null else s to (3 + j) }
        else -> null
    }
    fun insName(ty: Int, c: Int): String = if (ty <= 0) "" else if (c == 6) "Mix" else inserts[ty].params.getOrElse(c) { "" }
    fun insDefault(ty: Int, c: Int): Float = if (c == 6) 1f else inserts[ty].defaults.getOrElse(c) { .5f }
    private val syncDivs = listOf("1/32", "1/16", "3/32", "1/8", "3/16", "1/4", "3/8", "1/2")
    fun formatInsert(ty: Int, c: Int, v: Float): String = when {
        c == 6 -> "${(v * 100).roundToInt()}%"
        ty == 22 -> when (c) { 0 -> pick(distTypes, v); 1 -> "+${(v * 48).roundToInt()}dB"; 2 -> hz(v, 900f, 18000f)
            3 -> bip(v); 4 -> hz(v, 20f, 900f); else -> dbs(v * 36f - 12f) }
        ty == 23 -> when (c) { 0 -> pick(echoDivs, v); 1 -> "${(v * 110).roundToInt()}%"; 3 -> pick(echoModels, v)
            5 -> when { v < .03f -> "Mono"; v > .97f -> "Ping-pong"; else -> "${(v * 100).roundToInt()}%" }; else -> (v * 100).roundToInt().toString() }
        ty == 24 -> when (c) { 3 -> "${((.022f + v * .05f) * 1000).roundToInt()}ms"; 4 -> hz(v, 60f, 600f); else -> (v * 100).roundToInt().toString() }
        ty == 25 -> when (c) { 0 -> pick(filterTypes, v); 1 -> hz(v, 25f, 18000f); 4 -> bip(v)
            5 -> "${(20.0 * Math.pow(45.0, v.toDouble())).roundToInt()}ms"; else -> (v * 100).roundToInt().toString() }
        ty == 1 && c == 2 -> if (v < .33f) "LP" else if (v < .66f) "BP" else "HP"
        ty == 17 && c == 5 -> if (v < .33f) "LP" else if (v < .66f) "BP" else "HP"
        ty == 8 && c == 2 -> if (v < .5f) "Trem" else "Pan"
        ty == 7 -> { val db = ((v - .5f) * 24f).roundToInt(); if (db > 0) "+${db}dB" else "${db}dB" }
        ty == 18 && c < 2 -> { val db = ((v - .5f) * 24f).roundToInt(); if (db > 0) "+${db}dB" else "${db}dB" }
        ty == 9 && c == 0 -> "${(10.0 * Math.pow(60.0, v.toDouble())).roundToInt()}ms"
        ty == 13 && c == 0 -> "${(v * 250).roundToInt()}%"
        ty == 16 && c == 0 -> syncDivs[(v * 7.99f).toInt().coerceIn(0, 7)]
        ty == 14 && c == 4 -> String.format("%.2fHz", 0.15 * Math.pow(2.5 / 0.15, v.toDouble()))
        ty == 21 && c == 0 -> "${(-70f + v * 70f).roundToInt()}dB"
        else -> (v * 100).roundToInt().toString()
    }
    val wtNames = listOf("Basic", "PWM", "Sync Saw", "Sync Sine", "Formant", "Vowels", "Harmonic", "Odd Build",
        "Saw Build", "Organ", "Bell", "FM 1:1", "FM 1:2", "FM 1:3", "Wavefold", "Drive",
        "Bit Saw", "Noise Spec", "Chebyshev", "Comb", "Reso Sweep", "Tilt", "PPG Steps", "Octaves",
        "Asym Pulse", "Phase Dist", "Choir", "Glass", "Metallic", "Gaps", "Drift", "Ring")
    val resNames = listOf("1/16", "1/32", "1/64")
    val trackDefaults = listOf(.75f, .5f, 0f, 0f)
    val masterParams = listOf("DlyTime", "DlyFdbk", "DlyTone", "DlyLvl", "RevSize", "RevDamp", "RevLvl", "Drive", "Volume",
        "Comp", "Speed", "Key", "CmpMix", "DlyModel", "DlyWow", "DlyAge")
    val masterDefaults = listOf(5.5f / 14f, .45f, .5f, .6f, .6f, .4f, .6f, 0f, .8f, .5f, .4f, 0f, 0f, .5f / 6f, .3f, .3f)
    /** send-delay controls that live past the master FX block */
    val masterExtra = mapOf(32 to ("DlySpread" to .6f), 33 to ("DlyDrive" to .2f))
    fun masterDefault(i: Int): Float = masterDefaults.getOrNull(i) ?: masterExtra[i]?.second ?: if (i in 16 until 32 && (i - 16) % 4 == 3) 1f else .5f
    val lfoWaves = listOf("Sine", "Triangle", "Saw up", "Saw down", "Square", "S&H", "Random")
    val lfoDivs = listOf("1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars")
    fun lfoRate(sync: Boolean, v: Float): String =
        if (sync) lfoDivs[(v * 8.99f).toInt().coerceIn(0, 8)]
        else { val hz = 0.02 * Math.pow(1000.0, v.toDouble()); if (hz < 1) String.format("%.2fHz", hz) else String.format("%.1fHz", hz) }

    /** performance FX library: engine id -> pad label (\n = line break). 11 is the XY filter. */
    val fxLib: List<Pair<Int, String>> = listOf(
        0 to "REPEAT\n1/4", 1 to "REPEAT\n1/8", 2 to "REPEAT\n1/16", 3 to "REPEAT\n1/32", 12 to "REPEAT\n1/8T", 13 to "REPEAT\n1/16T",
        14 to "GLITCH", 4 to "REVERSE", 5 to "TAPE\nSTOP", 15 to "HALF\nSPEED", 6 to "GATE\n1/16", 16 to "PUMP\n1/4",
        7 to "CRUSH", 22 to "DISTORT", 20 to "RING\nMOD", 21 to "FLANGER", 17 to "KILL\nLOW", 18 to "KILL\nMID", 19 to "KILL\nHIGH",
        8 to "DUB\nTHROW", 9 to "FREEZE", 10 to "LO-FI", 23 to "MONO", 24 to "WIDE")
    fun fxName(id: Int) = fxLib.firstOrNull { it.first == id }?.second ?: ""
    fun fxColor(id: Int): Int = when (id) {
        0, 1, 2, 3, 12, 13, 14 -> 0xFFFF6B5A.toInt(); 4, 5, 15 -> 0xFFFFA94D.toInt(); 6, 16 -> 0xFFF5E663.toInt()
        7, 22, 20 -> 0xFF6FE07A.toInt(); 21, 17, 18, 19 -> 0xFF4FD6C8.toInt(); 8, 9 -> 0xFF5AA9FF.toInt(); else -> 0xFFA884FF.toInt()
    }
    val defaultFxSlots = intArrayOf(0, 1, 2, 4, 5, 14, 6, 16, 7, 8, 9, 17)
    val vowels = listOf("A", "E", "I", "O", "U")
    fun vowelName(v: Float) = vowels[(v * 4f + .5f).toInt().coerceIn(0, 4)]

    val conditions: List<String> = buildList {
        addAll(listOf("—", "FILL", "!FILL", "PRE", "!PRE", "NEI", "!NEI", "1ST", "!1ST"))
        for (b in 2..8) for (a in 1..b) add("$a:$b")
    }
    val chords = listOf("—", "maj", "min", "maj7", "min7", "sus4", "5th", "oct", "7")
    val fmRatios = listOf("0.5", "1", "1.5", "2", "2.5", "3", "3.5", "4", "5", "6", "7", "9")
    fun usesSample(m: Int) = m == 9 || m == 11 || m == 20
    val delaySteps = listOf("1/16", "1/8", "3/16", "1/4", "3/8", "1/2", "3/4", "1/1")
    private val noteNames = listOf("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")
    fun noteName(n: Int) = noteNames[((n % 12) + 12) % 12] + (n / 12 - 1)

    val modParamNames = listOf("Env Atk", "Env Dec", "LFO Rate", "LFO Shape")
    val modSources = listOf("— off —", "Mod Env", "Track LFO", "Velocity", "Note", "Random", "LFO 1", "LFO 2", "LFO 3", "LFO 4")
    val modSourcesShort = listOf("—", "ENV", "TLFO", "VEL", "NOTE", "RND", "LFO1", "LFO2", "LFO3", "LFO4")
    val trackLfoShapes = listOf("Sine", "Tri", "Saw", "Square", "S&H")

    fun paramName(machine: Int, i: Int): String = when {
        i in 48..51 -> modParamNames[i - 48]
        i in 52..59 -> "Amt ${i - 51}"
        i >= 60 -> ""
        i in 24..39 -> machines[machine].params2.getOrElse(i - 24) { "" }
        i >= 16 -> ""
        i >= 12 -> trackParams[i - 12]
        else -> machines[machine].params.getOrElse(i) { "" }
    }
    fun paramDefault(machine: Int, i: Int): Float = when {
        i == 48 -> 0f; i == 49 -> .4f; i == 50 -> .4f; i == 51 -> 0f
        i >= 52 -> .5f
        i in 24..39 -> machines[machine].defaults2.getOrElse(i - 24) { .5f }
        i >= 16 -> .5f
        i >= 12 -> trackDefaults[i - 12]
        else -> machines[machine].defaults.getOrElse(i) { 0.5f }
    }
    val fm4Algos = listOf("1 Stack", "2 Y-branch", "3 Dual mod", "4 Two stacks", "5 One→three", "6 Pair+2", "7 Stack+1", "8 Additive")
    val fm4Ratios = listOf("0.5", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "14", "16")
    private fun waveName(v: Float): String { val seg = v * 3f; val n = listOf("Saw", "Sq", "Tri", "Sin"); val i = seg.toInt().coerceIn(0, 3); val f = seg - i
        return if (f < .08f || i == 3) n[i] else if (f > .92f) n[i + 1] else "${n[i]}>${n[i + 1]}" }

    private fun bip(v: Float): String { val p = ((v - .5f) * 200).roundToInt(); return if (p > 0) "+$p" else "$p" }
    fun formatParam(machine: Int, i: Int, v: Float): String {
        val name = paramName(machine, i)
        return when {
            i in 52..59 -> bip(v)
            i == 48 -> "${(0.5 * Math.pow(8000.0, v.toDouble())).roundToInt()}ms"
            i == 49 -> "${(10.0 * Math.pow(800.0, v.toDouble())).roundToInt()}ms"
            i == 50 -> String.format("%.2fHz", 0.05 * Math.pow(600.0, v.toDouble()))
            i == 51 -> trackLfoShapes[(v * 4.99f).toInt().coerceIn(0, 4)]
            machine == SERGE -> formatSerge(i, v)
            machine == COMPLEX -> formatComplex(i, v)
            machine == SLOPES -> formatSlopes(i, v)
            machine == PLAITS -> formatPlaits(i, v)
            machine == SURGEXT && (i < 12 || i in 24..30) -> { val p = ((v - .5f) * 200).roundToInt(); if (p == 0) "patch" else if (p > 0) "+$p" else "$p" }
            i == 13 -> { val p = ((v - .5f) * 200).roundToInt(); if (p == 0) "C" else if (p < 0) "L${-p}" else "R$p" }
            (machine == 9 || machine == 20) && i == 0 -> { val s = ((v - .5f) * 48).roundToInt(); if (s > 0) "+$s" else "$s" }
            (machine == 9 || machine == 20) && (i == 4 || i == 8 || i == 10) -> if (v > .5f) "On" else "Off"
            (machine == 9 || machine == 20) && i == 11 -> "${(5.0 * Math.pow(200.0, v.toDouble())).roundToInt()}ms"
            (machine == 9 || machine == 20) && i == 5 -> { val p = ((v - .5f) * 200).roundToInt(); if (p == 0) "Off" else if (p < 0) "LP${-p}" else "HP$p" }
            (machine == 9 || machine == 20) && i == 3 -> if (v >= .99f) "Hold" else (v * 100).roundToInt().toString()
            name == "Ratio" && machine == 4 -> String.format("%.2f", .5f + v * 7.5f)
            machine == 22 && i == 0 -> fm4Algos[(v * 7.99f).toInt().coerceIn(0, 7)]
            machine == 22 && i in 2..9 && i % 2 == 0 -> fm4Ratios[(v * 14.99f).toInt().coerceIn(0, 14)]
            machine == 22 && i == 36 -> if (v >= .99f) "Off" else (v * 100).roundToInt().toString()
            machine == 23 && (i == 0 || i == 1) -> waveName(v)
            machine == 23 && i == 2 -> { val st = ((v - .5f) * 48f).roundToInt(); if (st > 0) "+$st" else "$st" }
            machine == 23 && i == 3 -> { val c = ((v - .5f) * 100f).roundToInt(); if (c > 0) "+${c}c" else "${c}c" }
            machine == 23 && i == 9 -> { val p = ((v - .5f) * 200f).roundToInt(); if (p > 0) "+$p" else "$p" }
            machine == 23 && i == 32 -> listOf("LP12", "LP24", "BP", "HP")[(v * 3.99f).toInt().coerceIn(0, 3)]
            machine == 23 && i == 35 -> if (v > .5f) "On" else "Off"
            machine == 23 && i == 36 -> "${1 + (v * 2.99f).toInt().coerceIn(0, 2)}x"
            machine == 24 && i == 0 -> wtNames[(v * 31.99f).toInt().coerceIn(0, 31)]
            machine == 24 && i == 1 -> String.format("%.1f", 1f + v * 15f)
            machine == 24 && (i == 2 || i == 10) -> { val p = ((v - .5f) * 200f).roundToInt(); if (p > 0) "+$p" else "$p" }
            machine == 24 && i == 6 -> "${1 + (v * 3.99f).toInt().coerceIn(0, 3)}x"
            machine == 24 && i == 36 -> listOf("LP12", "LP24", "BP", "HP")[(v * 3.99f).toInt().coerceIn(0, 3)]
            machine == 11 && i == 4 -> { val st = ((v - .5f) * 48).roundToInt(); if (st > 0) "+$st" else "$st" }
            machine == 11 && i == 8 -> { val p = ((v - .5f) * 200).roundToInt(); if (p == 0) "Stop" else if (p < 0) "<$p" else ">$p" }
            machine == 12 && i == 0 -> fmRatios[(v * 11.99f).toInt().coerceIn(0, 11)]
            machine == 17 && i == 0 -> fmRatios[(v * 11.99f).toInt().coerceIn(0, 11)]
            machine == 18 && i == 0 -> listOf("Saw", "Square", "Reso")[(v * 2.99f).toInt().coerceIn(0, 2)]
            machine == 14 && i == 5 -> if (v > .5f) "On" else "Off"
            machine == 14 && i == 2 -> { val o = ((v - .5f) * 8f); String.format("%+.1f", o) }
            (machine == 16 || machine == 19 || machine == 21) && i == 0 -> vowelName(v)
            (machine == 19 && i == 1) || (machine == 16 && i == 5) -> { val p = ((v - .5f) * 200).roundToInt(); if (p > 0) "+$p" else "$p" }
            else -> (v * 100).roundToInt().toString()
        }
    }
    // ---------------------------------------------------------------- Serge
    val sergePatchNames = listOf("Classic", "Bongo LPG", "Drone", "FM Bell", "Fold Pluck", "Ring Metal", "Sub Bass", "Noise Perc")
    val sergeModes = listOf("LP", "BP", "HP", "Notch")
    val sergeRatios = listOf("0.5", "1", "1.5", "2", "3", "3.5", "4", "5", "7")
    fun sergePatch(v: Float) = (v * 7.99f).toInt().coerceIn(0, 7)
    private fun sergeSlopeMs(v: Float, lo: Double, hi: Double): String {
        val s = lo * Math.pow(hi / lo, v.toDouble()); return if (s < 1) "${(s * 1000).roundToInt()}ms" else String.format("%.1fs", s)
    }
    private fun formatSerge(i: Int, v: Float): String = when (i) {
        0 -> sergePatchNames[sergePatch(v)]
        1 -> { val st = ((v - .5f) * 48).roundToInt(); if (st > 0) "+$st" else "$st" }
        2 -> { val c = ((v - .5f) * 100).roundToInt(); if (c > 0) "+${c}c" else "${c}c" }
        3 -> if (v < .15f) "Sine" else if (v < .4f) "Sin>Tri" else if (v < .6f) "Tri" else if (v < .85f) "Tri>Saw" else "Saw"
        5, 32, 33, 34 -> bip(v)
        8 -> sergeModes[(v * 3.99f).toInt().coerceIn(0, 3)]
        9 -> sergeRatios[(v * 8.99f).toInt().coerceIn(0, 8)]
        24, 28 -> sergeSlopeMs(v, 0.0008, 4.0)
        25, 29 -> sergeSlopeMs(v, 0.003, 8.0)
        26, 30 -> if (v < .4f) "Log" else if (v > .6f) "Exp" else "Lin"
        27, 31, 35 -> if (v > .5f) "On" else "Off"
        36 -> if (v < .01f) "Off" else (v * 100).roundToInt().toString()
        else -> (v * 100).roundToInt().toString()
    }
    /** Serge preset patches: values for the sound params (0-11, 24-39) */
    val sergePresets: List<Map<Int, Float>> = listOf(
        mapOf(1 to .5f, 3 to .7f, 4 to .35f, 5 to .5f, 6 to .55f, 7 to .3f, 8 to 0f, 9 to .15f, 10 to .4f, 11 to .1f,
            24 to .05f, 25 to .45f, 26 to .5f, 27 to 0f, 28 to .05f, 29 to .5f, 30 to .5f, 31 to 0f, 32 to .75f, 33 to .65f, 34 to .5f, 35 to 1f, 36 to 0f, 37 to 0f, 38 to .5f, 39 to .5f),
        mapOf(1 to .5f, 3 to .1f, 4 to .2f, 5 to .5f, 6 to .7f, 7 to .55f, 8 to 0f, 9 to .4f, 10 to .35f, 11 to .25f,
            24 to .02f, 25 to .3f, 26 to .3f, 27 to 0f, 28 to .01f, 29 to .38f, 30 to .3f, 31 to 0f, 32 to .6f, 33 to .5f, 34 to .5f, 35 to 0f, 36 to 0f, 37 to 0f, 38 to .4f, 39 to .8f),
        mapOf(1 to .5f, 3 to .5f, 4 to .45f, 5 to .6f, 6 to .45f, 7 to .45f, 8 to 0f, 9 to .1f, 10 to .55f, 11 to .2f,
            24 to .75f, 25 to .8f, 26 to .5f, 27 to 1f, 28 to .7f, 29 to .75f, 30 to .5f, 31 to 0f, 32 to .65f, 33 to .8f, 34 to .5f, 35 to 1f, 36 to .3f, 37 to 0f, 38 to .8f, 39 to .2f),
        mapOf(1 to .5f, 3 to 0f, 4 to .05f, 5 to .5f, 6 to .9f, 7 to .1f, 8 to 0f, 9 to .55f, 10 to .55f, 11 to 0f,
            24 to .02f, 25 to .55f, 26 to .3f, 27 to 0f, 28 to .02f, 29 to .7f, 30 to .3f, 31 to 0f, 32 to .5f, 33 to .5f, 34 to .5f, 35 to 0f, 36 to 0f, 37 to 0f, 38 to .6f, 39 to .6f),
        mapOf(1 to .5f, 3 to .4f, 4 to .25f, 5 to .55f, 6 to .65f, 7 to .3f, 8 to 0f, 9 to .3f, 10 to .2f, 11 to .2f,
            24 to .01f, 25 to .3f, 26 to .25f, 27 to 0f, 28 to .01f, 29 to .45f, 30 to .35f, 31 to 0f, 32 to .6f, 33 to .95f, 34 to .5f, 35 to 0f, 36 to 0f, 37 to 0f, 38 to .5f, 39 to .7f),
        mapOf(1 to .5f, 3 to .6f, 4 to .15f, 5 to .5f, 6 to .5f, 7 to .5f, 8 to 1f / 3f + .05f, 9 to .85f, 10 to .8f, 11 to .15f,
            24 to .02f, 25 to .5f, 26 to .5f, 27 to 0f, 28 to .02f, 29 to .55f, 30 to .4f, 31 to 0f, 32 to .7f, 33 to .5f, 34 to .5f, 35 to 0f, 36 to 0f, 37 to 0f, 38 to .5f, 39 to .5f),
        mapOf(1 to .5f, 3 to .9f, 4 to .1f, 5 to .5f, 6 to .3f, 7 to .35f, 8 to 0f, 9 to .1f, 10 to .3f, 11 to .35f,
            24 to .01f, 25 to .35f, 26 to .3f, 27 to 0f, 28 to .02f, 29 to .45f, 30 to .5f, 31 to 0f, 32 to .8f, 33 to .55f, 34 to .5f, 35 to 1f, 36 to .15f, 37 to 0f, 38 to .2f, 39 to .5f),
        mapOf(1 to .5f, 3 to .5f, 4 to 0f, 5 to .5f, 6 to .6f, 7 to .75f, 8 to 1f / 3f + .05f, 9 to .15f, 10 to 0f, 11 to .3f,
            24 to .01f, 25 to .25f, 26 to .2f, 27 to 0f, 28 to .01f, 29 to .3f, 30 to .25f, 31 to 0f, 32 to .8f, 33 to .5f, 34 to .5f, 35 to 0f, 36 to 0f, 37 to .9f, 38 to .5f, 39 to .7f),
    )

    // ---------------------------------------------------------------- Complex + Slopes (Serge family)
    fun isPatchEngine(m: Int) = m == SERGE || m == COMPLEX || m == SLOPES
    val complexPatchNames = listOf("Soft Sine", "Bongo", "Harsh Drone", "Bell", "Audio Loop", "Growl", "Sine Pad", "Chirp")
    val slopesPatchNames = listOf("Pure", "Skew Lead", "Time FM", "Folded", "Comb Pluck", "Harsh Edge", "Breathing", "Sub Grind")
    fun patchNames(m: Int) = when (m) { COMPLEX -> complexPatchNames; SLOPES -> slopesPatchNames; else -> sergePatchNames }
    fun presets(m: Int) = when (m) { COMPLEX -> complexPresets; SLOPES -> slopesPresets; else -> sergePresets }
    private val cxRatios = listOf("0.25", "0.5", "1", "1.5", "2", "2.5", "3", "3.5", "4", "5", "6", "7", "8")
    private val loopRatios = listOf("0.25", "0.5", "1", "1.5", "2", "3", "4", "6", "8")
    private val slRatios = listOf("0.25", "0.5", "1", "1.5", "2", "3", "4", "5", "6", "7", "8")
    private val combRatios = listOf("0.5", "1", "1.5", "2", "3", "4")
    private fun three(v: Float, a: String, b: String, c: String) = if (v < .33f) a else if (v < .66f) b else c
    private fun curveName(v: Float) = if (v < .4f) "Log" else if (v > .6f) "Exp" else "Lin"
    private fun formatComplex(i: Int, v: Float): String = when (i) {
        0 -> complexPatchNames[sergePatch(v)]
        1 -> { val st = ((v - .5f) * 48).roundToInt(); if (st > 0) "+$st" else "$st" }
        2 -> { val c = ((v - .5f) * 100).roundToInt(); if (c > 0) "+${c}c" else "${c}c" }
        3 -> if (v < .15f) "Sine" else if (v < .4f) "Sin>Tri" else if (v < .6f) "Tri" else if (v < .85f) "Tri>Saw" else "Saw"
        6 -> cxRatios[(v * 12.99f).toInt().coerceIn(0, 12)]
        24, 32 -> sergeSlopeMs(v, 0.0006, 4.0)
        25, 33 -> sergeSlopeMs(v, 0.002, 8.0)
        26 -> curveName(v)
        27 -> three(v, "Off", "LFO", "Audio")
        28 -> "×" + loopRatios[(v * 8.99f).toInt().coerceIn(0, 8)]
        34 -> three(v, "AD", "Hold", "Loop")
        5, 29, 30, 31, 35, 36 -> bip(v)
        else -> (v * 100).roundToInt().toString()
    }
    private fun formatSlopes(i: Int, v: Float): String = when (i) {
        0 -> slopesPatchNames[sergePatch(v)]
        1 -> { val st = ((v - .5f) * 48).roundToInt(); if (st > 0) "+$st" else "$st" }
        2 -> { val c = ((v - .5f) * 100).roundToInt(); if (c > 0) "+${c}c" else "${c}c" }
        3, 24 -> if (v < .1f) "Ramp" else if (v > .9f) "Saw" else if (v in .45f..0.55f) "Tri" else "${(v * 100).roundToInt()}%"
        4, 25, 30 -> curveName(v)
        7 -> "×" + slRatios[(v * 10.99f).toInt().coerceIn(0, 10)]
        26 -> "×" + combRatios[(v * 5.99f).toInt().coerceIn(0, 5)]
        28 -> sergeSlopeMs(v, 0.0006, 4.0)
        29 -> sergeSlopeMs(v, 0.003, 8.0)
        31 -> three(v, "AD", "Hold", "Loop")
        35 -> if (v < .01f) "Off" else (v * 100).roundToInt().toString()
        9, 32, 33, 34 -> bip(v)
        else -> (v * 100).roundToInt().toString()
    }
    private fun cr(k: Int) = (k + .5f) / 13f
    private fun lr(k: Int) = (k + .5f) / 9f
    private fun sr(k: Int) = (k + .5f) / 11f
    private fun cbr(k: Int) = (k + .5f) / 6f
    /** Complex presets: 1 Tune 2 Fine 3 Shape 4 Timbre 5 Symm 6 Ratio 7 FM 8 AM 9 Tone 10 Res 11 Drive,
     *  24-31 envelope 1 (rise fall curve loop ratio >FM >Timbre >Pitch), 32-35 envelope 2 (rise fall mode >Timbre), 36 ModFine 37 Noise 38 Spread 39 VelSens */
    private fun cx(shape: Float, timbre: Float, symm: Float, ratio: Int, fm: Float, am: Float, tone: Float, res: Float, drive: Float,
                   e1: FloatArray, e1ratio: Int, e2: FloatArray, spread: Float = .5f, fine: Float = .5f) = mapOf(
        1 to .5f, 2 to .5f, 3 to shape, 4 to timbre, 5 to symm, 6 to cr(ratio), 7 to fm, 8 to am, 9 to tone, 10 to res, 11 to drive,
        24 to e1[0], 25 to e1[1], 26 to e1[2], 27 to e1[3], 28 to lr(e1ratio), 29 to e1[4], 30 to e1[5], 31 to e1[6],
        32 to e2[0], 33 to e2[1], 34 to e2[2], 35 to e2[3], 36 to fine, 37 to 0f, 38 to spread, 39 to .5f)
    val complexPresets: List<Map<Int, Float>> = listOf(
        cx(0f, .05f, .5f, 2, .05f, 0f, .7f, .1f, 0f, floatArrayOf(.2f, .5f, .5f, 0f, .6f, .7f, .5f), 2, floatArrayOf(.05f, .5f, .5f, .5f)),
        cx(0f, .15f, .5f, 5, .35f, 0f, .75f, .3f, 0f, floatArrayOf(.02f, .25f, .4f, 0f, .8f, .7f, .5f), 2, floatArrayOf(.01f, .3f, 0f, .6f)),
        cx(.3f, .6f, .65f, 3, .4f, .2f, .8f, .2f, .3f, floatArrayOf(.7f, .75f, .5f, .5f, .75f, .85f, .5f), 2, floatArrayOf(.4f, .7f, .5f, .5f)),
        cx(0f, 0f, .5f, 7, .55f, 0f, .9f, 0f, 0f, floatArrayOf(.01f, .55f, .3f, 0f, .9f, .5f, .5f), 2, floatArrayOf(.01f, .7f, 0f, .5f)),
        cx(0f, .3f, .5f, 2, .2f, 0f, .8f, .25f, 0f, floatArrayOf(.3f, .5f, .5f, 1f, .5f, .9f, .5f), 3, floatArrayOf(.02f, .5f, .5f, .6f)),
        cx(.6f, .45f, .6f, 1, .5f, .3f, .6f, .45f, .4f, floatArrayOf(.3f, .5f, .5f, 1f, .75f, .7f, .5f), 1, floatArrayOf(.02f, .45f, .5f, .5f)),
        cx(0f, 0f, .5f, 4, .15f, 0f, .6f, .1f, 0f, floatArrayOf(.8f, .8f, .5f, .5f, .65f, .5f, .5f), 2, floatArrayOf(.6f, .7f, .5f, .65f), spread = .8f, fine = .55f),
        cx(.2f, .35f, .5f, 9, .4f, 0f, .85f, .5f, 0f, floatArrayOf(.01f, .15f, .2f, 0f, 1f, .8f, .75f), 2, floatArrayOf(.01f, .25f, 0f, .5f)),
    )
    /** Slopes presets: 1 Tune 2 Fine 3 Skew 4 Curve 5 Shape 6 Edge 7 B Ratio 8 B>Speed 9 B>Skew 10 Ring 11 Drive,
     *  24 B Skew 25 B Curve 26 Comb 27 Tone, 28-31 slope C (rise fall curve mode), 32 C>Shape 33 C>B 34 C>Tone 35 Glide 36 Noise 37 Sub 38 Spread 39 VelSens */
    private fun sl(skew: Float, curve: Float, shape: Float, edge: Float, bRatio: Int, bSpeed: Float, bSkew: Float, ring: Float, drive: Float,
                   comb: Int, tone: Float, c: FloatArray, cmod: FloatArray, glide: Float = 0f, sub: Float = 0f, spread: Float = .5f, vel: Float = .5f) = mapOf(
        1 to .5f, 2 to .5f, 3 to skew, 4 to curve, 5 to shape, 6 to edge, 7 to sr(bRatio), 8 to bSpeed, 9 to bSkew, 10 to ring, 11 to drive,
        24 to .5f, 25 to .5f, 26 to cbr(comb), 27 to tone, 28 to c[0], 29 to c[1], 30 to c[2], 31 to c[3],
        32 to cmod[0], 33 to cmod[1], 34 to cmod[2], 35 to glide, 36 to 0f, 37 to sub, 38 to spread, 39 to vel)
    val slopesPresets: List<Map<Int, Float>> = listOf(
        sl(.5f, .5f, 0f, 0f, 2, 0f, .5f, 0f, 0f, 1, .8f, floatArrayOf(.03f, .5f, .5f, .5f), floatArrayOf(.5f, .5f, .5f)),
        sl(.15f, .6f, .2f, .1f, 2, .1f, .6f, 0f, .2f, 1, .75f, floatArrayOf(.02f, .5f, .5f, .5f), floatArrayOf(.7f, .5f, .6f), glide = .2f),
        sl(.5f, .5f, .15f, 0f, 4, .55f, .5f, 0f, 0f, 1, .85f, floatArrayOf(.02f, .55f, .5f, .5f), floatArrayOf(.6f, .8f, .6f)),
        sl(.5f, .5f, .55f, 0f, 2, .1f, .5f, 0f, .15f, 1, .8f, floatArrayOf(.05f, .5f, .5f, .5f), floatArrayOf(.8f, .5f, .55f)),
        sl(.3f, .7f, .2f, 0f, 5, .2f, .5f, .75f, 0f, 1, .7f, floatArrayOf(.01f, .6f, .3f, 0f), floatArrayOf(.7f, .7f, .7f), vel = .7f),
        sl(.08f, .7f, .7f, .6f, 3, .4f, .7f, .2f, .5f, 1, .9f, floatArrayOf(.01f, .45f, .5f, .5f), floatArrayOf(.6f, .6f, .5f)),
        sl(.5f, .5f, .1f, 0f, 0, .25f, .5f, 0f, 0f, 1, .6f, floatArrayOf(.7f, .75f, .5f, 1f), floatArrayOf(.8f, .7f, .7f), spread = .8f),
        sl(.2f, .6f, .35f, .3f, 1, .35f, .5f, .1f, .4f, 1, .55f, floatArrayOf(.01f, .4f, .5f, .5f), floatArrayOf(.65f, .5f, .65f), sub = .6f),
    )

    // ---------------------------------------------------------------- arpeggiator (order matches arp.h)
    val arpModes = listOf("Up", "Down", "Up-Down", "Down-Up", "Up+Down", "Converge", "Diverge", "Thumb", "Pinky", "As played", "Random", "Walk", "Chord")
    /** rate names, grouped for the ARP page; flat index matches arp::kRates */
    val arpRateGroups: List<Pair<String, List<String>>> = listOf(
        "Straight" to listOf("1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64"),
        "Dotted" to listOf("1/2.", "1/4.", "1/8.", "1/16."),
        "Triplet" to listOf("1/4T", "1/8T", "1/16T", "1/32T"),
        "Tuplets" to listOf("5:4 ⅛", "5:4 ¹⁄₁₆", "7:4 ⅛", "7:4 ¹⁄₁₆", "9:8 ¹⁄₁₆", "11:8 ¹⁄₁₆"),
        "Odd lengths" to listOf("5/8", "5/16", "7/16", "5/32", "7/32"),
        "Per bar" to listOf("5 / bar", "7 / bar", "9 / bar", "11 / bar", "13 / bar"),
        "Irrational" to listOf("φ / beat", "√2 / beat", "π / bar"),
    )
    val arpRates: List<String> = arpRateGroups.flatMap { it.second }

    // ---------------------------------------------------------------- Plaits (Mutable Instruments)
    /** name, then what HARMONICS / TIMBRE / MORPH do on that model (from the Plaits manual) */
    val plaitsModels: List<List<String>> = listOf(
        listOf("VA + Filter", "Filter char", "Cutoff", "Wave · sub"),
        listOf("Phase Dist", "Dist freq", "Dist amt", "Asymmetry"),
        listOf("6-Op FM I", "Preset", "Mod level", "Env stretch"),
        listOf("6-Op FM II", "Preset", "Mod level", "Env stretch"),
        listOf("6-Op FM III", "Preset", "Mod level", "Env stretch"),
        listOf("Wave Terrain", "Terrain", "Path size", "Path offset"),
        listOf("String Mach", "Chord", "Chorus·filt", "Waveform"),
        listOf("Chiptune", "Chord", "Arpeggio", "PW · sync"),
        listOf("Virtual Analog", "Detune", "Square·sync", "Saw shape"),
        listOf("Waveshaper", "Shaper", "Fold", "Asymmetry"),
        listOf("2-Op FM", "Ratio", "FM index", "Feedback"),
        listOf("Formant", "Formant ratio", "Formant freq", "Width"),
        listOf("Harmonic", "Bumps", "Main harm", "Bump shape"),
        listOf("Wavetable", "Bank", "Row", "Column"),
        listOf("Chords", "Chord", "Inversion", "Waveform"),
        listOf("Speech", "Synth type", "Species", "Phoneme"),
        listOf("Swarm", "Pitch rand", "Density", "Grain size"),
        listOf("Filt Noise", "LP·BP·HP", "Clock", "Reso"),
        listOf("Particles", "Freq rand", "Density", "Filter"),
        listOf("String", "Inharmonic", "Brightness", "Decay"),
        listOf("Modal", "Material", "Brightness", "Decay"),
        listOf("Bass Drum", "Attack·drive", "Brightness", "Decay"),
        listOf("Snare", "Tone·noise", "Modes", "Decay"),
        listOf("Hi-Hat", "Metal·noise", "High-pass", "Decay"),
    )
    fun plaitsModel(v: Float) = (v * 23.99f).toInt().coerceIn(0, 23)
    /** models that make their own envelope (Decay / Colour / Mode do nothing there) */
    fun plaitsSelfEnveloped(k: Int) = k in 2..4 || k in 19..23 || k == 7
    private fun formatPlaits(i: Int, v: Float): String = when (i) {
        0 -> plaitsModels[plaitsModel(v)][0]
        1 -> { val st = ((v - .5f) * 48).roundToInt(); if (st > 0) "+$st" else "$st" }
        2 -> { val c = ((v - .5f) * 200).roundToInt(); if (c > 0) "+${c}c" else "${c}c" }
        8, 9, 10, 27 -> bip(v)
        11 -> when { v < .02f -> "OUT"; v > .98f -> "AUX"; else -> "${(v * 100).roundToInt()}%" }
        24 -> if (v < .5f) "Ping" else "Gate"
        25 -> if (v < .01f) "Off" else (v * 100).roundToInt().toString()
        29 -> "${1 + (v * 3.99f).toInt().coerceIn(0, 3)}"
        else -> (v * 100).roundToInt().toString()
    }

    /** knob sections for the SOUND page: (title, param indices). Serge has its own layout; other engines are grouped by name. */
    fun sections(machine: Int): List<Pair<String, List<Int>>> {
        if (machine == SURGEXT) return listOf(
            "Macros" to (0..7).toList(),
            "Filter" to listOf(8, 9, 26, 27),
            "Amp envelope" to listOf(10, 24, 25, 11),
            "Scene" to listOf(28, 29, 30))
        if (machine == COMPLEX) return listOf(
            "Oscillators" to listOf(1, 2, 3, 6, 36, 37),
            "Modulation" to listOf(7, 8),
            "Timbre (folder)" to listOf(4, 5),
            "Low-pass gate" to listOf(9, 10, 11),
            "Envelope 1 · loops" to listOf(24, 25, 26, 27, 28),
            "E1 routes" to listOf(29, 30, 31),
            "Envelope 2 · LPG" to listOf(32, 33, 34, 35),
            "Voice" to listOf(38, 39))
        if (machine == SLOPES) return listOf(
            "Slope A · oscillator" to listOf(1, 2, 3, 4),
            "Slope B · modulator" to listOf(7, 8, 9, 24, 25),
            "Waveshaper" to listOf(5, 6, 11),
            "Resonant comb" to listOf(10, 26, 27),
            "Slope C · VCA" to listOf(28, 29, 30, 31),
            "C routes" to listOf(32, 33, 34),
            "Voice" to listOf(35, 36, 37, 38, 39))
        if (machine == PLAITS) return listOf(
            "Macro oscillator" to listOf(1, 2, 3, 4, 5),
            "Low-pass gate" to listOf(24, 6, 7),
            "Envelope → (attenuverters)" to listOf(8, 9, 10),
            "Output" to listOf(11, 26, 31),
            "Voice" to listOf(25, 27, 28, 29, 30))
        if (machine == SERGE) return listOf(
            "Oscillators" to listOf(1, 2, 3, 9, 10, 37),
            "Wave multiplier" to listOf(4, 5, 33),
            "VCFQ filter" to listOf(6, 7, 8, 32),
            "Slope 1" to listOf(24, 25, 26, 27, 34),
            "Slope 2 · VCA" to listOf(28, 29, 30, 31, 35),
            "Voice" to listOf(36, 38, 39, 11))
        val m = machines[machine]
        val all = m.params.indices.toList() + m.params2.indices.map { 24 + it }
        fun nm(i: Int) = paramName(machine, i)
        val env = Regex("(?i)(atk|attack|dec|decay|sus|sustain|rel|release|swptime|nzdecay|idxdec|dcw dec|fenvdec|gate|choke)")
        val filt = Regex("(?i)(cutoff|reso|filt|keytrk|fenv|^q$|lpg|tone|damp|bright|filter|vel>filt|dcw$|dcw env)")
        val chr = Regex("(?i)(drive|gain|vibrato|unison|velsens|vel>amp|glide|spread|width)")
        val envL = ArrayList<Int>(); val filtL = ArrayList<Int>(); val chrL = ArrayList<Int>(); val src = ArrayList<Int>()
        for (i in all) {
            val n = nm(i)
            if (n.isEmpty()) continue
            when {
                env.containsMatchIn(n) && !n.contains("Env", ignoreCase = false) || n.endsWith("Dec") || n.endsWith("Sus") -> envL.add(i)
                filt.containsMatchIn(n) -> filtL.add(i)
                chr.containsMatchIn(n) -> chrL.add(i)
                else -> src.add(i)
            }
        }
        val out = ArrayList<Pair<String, List<Int>>>()
        val kind = m.kind
        val srcTitle = when (kind) { Kind.DRUM -> "Body"; Kind.SLICER -> "Sample"; Kind.GRAIN -> "Grains"; Kind.SYNTH -> "Oscillators" }
        if (src.isNotEmpty()) out.add(srcTitle to src)
        if (filtL.isNotEmpty()) out.add("Filter · tone" to filtL)
        if (envL.isNotEmpty()) out.add("Envelopes" to envL)
        if (chrL.isNotEmpty()) out.add("Character" to chrL)
        return out
    }

    fun formatMaster(i: Int, v: Float): String = when (i) {
        0 -> pick(echoDivs, v)
        1 -> "${(v * 110).roundToInt()}%"
        13 -> pick(echoModels, v)
        32 -> when { v < .03f -> "Mono"; v > .97f -> "Ping-pong"; else -> "${(v * 100).roundToInt()}%" }
        9 -> "${(v * 100).roundToInt()}%"
        10 -> "${(30.0 * Math.pow(800.0 / 30.0, v.toDouble())).roundToInt()}ms"
        11 -> { val k = (v * 8f).roundToInt(); if (k == 0) "Self" else "T$k" }
        12 -> if (v <= 0.001f) "Off" else "${(v * 100).roundToInt()}%"
        else -> (v * 100).roundToInt().toString()
    }
}

class StepData {
    var on = false; var vel = 100; var prob = 100; var cond = 0; var ratchet = 1; var chord = 0
    var note = 60; var micro = 0; var len = 1f
    val extra = IntArray(3) { -1 }   // extra chord notes
    val lock = FloatArray(TRACK_PARAMS) { -1f }
    /** the p-locks' own chance and condition, whether each lock rolls separately, and lock-only (no note) */
    var lprob = 100; var lcond = 0; var lsep = false; var lockOnly = false
    val lflags get() = (if (lsep) 1 else 0) or (if (lockOnly) 2 else 0)
    fun copyFrom(o: StepData) {
        on = o.on; vel = o.vel; prob = o.prob; cond = o.cond; ratchet = o.ratchet; chord = o.chord
        note = o.note; micro = o.micro; len = o.len; o.lock.copyInto(lock); o.extra.copyInto(extra)
        lprob = o.lprob; lcond = o.lcond; lsep = o.lsep; lockOnly = o.lockOnly
    }
    fun isDefault() = !on && vel == 100 && prob == 100 && cond == 0 && ratchet == 1 && chord == 0 &&
        note == 60 && micro == 0 && len == 1f && lock.all { it < 0f } && extra.all { it < 0 } &&
        lprob == 100 && lcond == 0 && !lsep && !lockOnly
    fun clearExtra() { extra.fill(-1) }
    fun addNote(n: Int): Boolean {
        if (n == note || extra.contains(n)) return true
        val i = extra.indexOf(-1); if (i < 0) return false
        extra[i] = n; return true
    }
    fun noteCount() = 1 + extra.count { it >= 0 }
    fun hasLocks() = lock.any { it >= 0f }
}

class PatternData {
    val len = IntArray(TRACKS) { 16 }
    val res = IntArray(TRACKS)   // 0 = 1/16, 1 = 1/32, 2 = 1/64
    val steps = Array(TRACKS) { Array(MAX_STEPS) { StepData() } }
    fun copyFrom(o: PatternData) {
        o.len.copyInto(len); o.res.copyInto(res)
        for (t in 0 until TRACKS) for (i in 0 until MAX_STEPS) steps[t][i].copyFrom(o.steps[t][i])
    }
}

/** per-track arpeggiator settings (not p-lockable) */
class ArpData {
    var on = false; var mode = 0; var rate = 4; var oct = 1; var gate = 50; var ramp = 50; var reps = 1; var hold = false
    fun push(t: Int) = Native.setArp(t, if (on) 1 else 0, mode, rate, oct, gate, ramp, reps, if (hold) 1 else 0)
    fun toJson() = JSONObject().put("on", on).put("mode", mode).put("rate", rate).put("oct", oct).put("gate", gate)
        .put("ramp", ramp).put("reps", reps).put("hold", hold)
    fun fromJson(j: JSONObject) {
        on = j.optBoolean("on"); mode = j.optInt("mode").coerceIn(0, Defs.arpModes.size - 1)
        rate = j.optInt("rate", 4).coerceIn(0, Defs.arpRates.size - 1); oct = j.optInt("oct", 1).coerceIn(1, 4)
        gate = j.optInt("gate", 50).coerceIn(5, 100); ramp = j.optInt("ramp", 50).coerceIn(0, 100)
        reps = j.optInt("reps", 1).coerceIn(1, 8); hold = j.optBoolean("hold")
    }
}

class TrackData {
    val arp = ArpData()
    var machine = 0
    val params = FloatArray(TRACK_PARAMS) { i -> Defs.paramDefault(0, i).let { d -> if (i in 48..59) d else .5f } }
    /** mod matrix: source (Defs.modSources index) and destination track param (-1 = none) per slot */
    val modSrc = IntArray(MOD_SLOTS)
    val modDst = IntArray(MOD_SLOTS) { -1 }
    var mute = false
    var solo = false
    val insType = IntArray(2)
    var sampleUri: String? = null
    var sampleName: String? = null
    /** folder path (document ids, root first) the sample was browsed from; prev/next stay in this folder */
    var sampleDir: List<String> = listOf()
    var sampleDirName: String? = null
    var slices: IntArray = intArrayOf(0)
    var sliceSens = .6f
    /** Surge XT patch file (factory path, relative to the Surge data folder) */
    var surgePatch: String? = null
    /** Surge parameters assigned to the deep slots (p-lockable), their names, and the FX bypass mode (-1 = as patch) */
    val surgeSlots = IntArray(SURGE_SLOTS) { -1 }
    val surgeSlotNames = Array(SURGE_SLOTS) { "" }
    var surgeFx = -1
    /** Surge modulation routings ("ptag,source,scene,index,knob"), only kept once you've edited them */
    var surgeMods: List<String>? = null
    fun setMachineDefaults(m: Int) {
        machine = m
        surgeSlots.fill(-1); surgeSlotNames.fill(""); surgeFx = -1; surgePatch = null; surgeMods = null
        for (i in 0 until 12) params[i] = Defs.paramDefault(m, i)
        for (i in 24 until 40) params[i] = Defs.paramDefault(m, i)
        if (Defs.isPatchEngine(m)) applyPatch(Defs.sergePatch(params[0]))
    }
    fun applyPatch(k: Int) {
        params[0] = (k + .5f) / 8f
        for ((i, v) in Defs.presets(machine)[k.coerceIn(0, 7)]) params[i] = v
    }
    fun applySergePatch(k: Int) = applyPatch(k)
}

class LfoData {
    var wave = 0; var rate = .4f; var sync = true; var retrig = false
    val dest = IntArray(3) { -1 }
    val depth = FloatArray(3)
}

class Project {
    var name = "untitled"
    var bpm = 120f
    var swing = 50f
    val master = FloatArray(MASTER_PARAMS) { i -> Defs.masterDefault(i) }
    val tracks = Array(TRACKS) { TrackData() }
    val patterns = Array(PATTERNS) { PatternData() }
    val songPat = ArrayList<Int>()
    val songRep = ArrayList<Int>()
    var songMode = false
    var songLoop = true
    val lfos = Array(4) { LfoData() }
    val fxSlots = Defs.defaultFxSlots.copyOf()

    fun pushLfo(k: Int) {
        val l = lfos[k]
        Native.setLfo(k, l.wave, l.rate, l.sync, l.retrig)
        for (d in 0 until 3) Native.setLfoDest(k, d, l.dest[d], l.depth[d])
    }
    /** name of a track parameter, including the insert slots (16..23) */
    fun paramName(t: Int, i: Int): String {
        if (tracks[t].machine == SURGEXT && i < 8) { val l = SurgeInfo.macroLabel(t, i); if (l != null) return l }
        if (tracks[t].machine == SURGEXT) { val k = surgeSlotOf(i); if (k >= 0) return if (tracks[t].surgeSlots[k] >= 0) tracks[t].surgeSlotNames[k] else "" }
        if (tracks[t].machine == PLAITS && i in 3..5) return Defs.plaitsModels[Defs.plaitsModel(tracks[t].params[0])][i - 2]
        val sc = Defs.insSlot(i, 2) ?: return Defs.paramName(tracks[t].machine, i)
        val n = Defs.insName(tracks[t].insType[sc.first], sc.second)
        return if (n.isEmpty()) "" else "${if (sc.first == 0) "A" else "B"} $n"
    }
    fun paramDefault(t: Int, i: Int): Float {
        val sc = Defs.insSlot(i, 2) ?: return Defs.paramDefault(tracks[t].machine, i)
        return Defs.insDefault(tracks[t].insType[sc.first], sc.second)
    }
    fun formatParam(t: Int, i: Int, v: Float): String {
        val sc = Defs.insSlot(i, 2) ?: return Defs.formatParam(tracks[t].machine, i, v)
        return Defs.formatInsert(tracks[t].insType[sc.first], sc.second, v)
    }
    // ---------------- master FX chain (master params 16..31)
    val mfxType = IntArray(4)
    fun masterParamName(i: Int): String {
        if (i < Defs.masterParams.size) return Defs.masterParams[i]
        Defs.masterExtra[i]?.let { return it.first }
        val sc = Defs.insSlot(i, 4) ?: return ""
        val n = Defs.insName(mfxType[sc.first], sc.second)
        return if (n.isEmpty()) "" else "FX${sc.first + 1} $n"
    }
    fun masterParamDefault(i: Int): Float {
        if (i < Defs.masterDefaults.size || i in Defs.masterExtra) return Defs.masterDefault(i)
        val sc = Defs.insSlot(i, 4) ?: return .5f
        return Defs.insDefault(mfxType[sc.first], sc.second)
    }
    fun formatMasterParam(i: Int, v: Float): String {
        if (i < 16 || i in Defs.masterExtra) return Defs.formatMaster(i, v)
        val sc = Defs.insSlot(i, 4) ?: return (v * 100).roundToInt().toString()
        return Defs.formatInsert(mfxType[sc.first], sc.second, v)
    }
    fun setMasterFx(slot: Int, type: Int) {
        mfxType[slot] = type
        for (c in 0..6) { val i = Defs.insIndex(slot, c); master[i] = Defs.insDefault(type, c); Native.setMaster(i, master[i]) }
        Native.setMasterFx(slot, type)
    }
    fun setInsert(t: Int, slot: Int, type: Int) {
        val tr = tracks[t]
        tr.insType[slot] = type
        for (c in 0..6) { val i = Defs.insIndex(slot, c); tr.params[i] = Defs.insDefault(type, c); Native.setParam(t, i, tr.params[i]) }
        Native.setInsert(t, slot, type)
    }
    fun destName(d: Int): String = when {
        d < 0 -> "— none —"
        d < 1000 -> { val t = d / DEST_STRIDE; val i = d % DEST_STRIDE; "T${t + 1} ${paramName(t, i).ifEmpty { "(unused)" }}" }
        else -> "Master ${masterParamName(d - 1000).ifEmpty { "(unused)" }}"
    }

    // ---------------- engine sync
    fun pushStep(p: Int, t: Int, i: Int) {
        val s = patterns[p].steps[t][i]
        pushStepFields(p, t, i)
        for (k in 0 until TRACK_PARAMS) Native.setLock(p, t, i, k, s.lock[k])
    }
    fun pushStepFields(p: Int, t: Int, i: Int) {
        val s = patterns[p].steps[t][i]
        Native.setStep(p, t, i, if (s.on) 1 else 0, s.vel, s.prob, s.cond, s.ratchet, s.chord, s.note, s.micro, s.len,
            s.extra[0], s.extra[1], s.extra[2])
        Native.setStepLockRules(p, t, i, s.lprob, s.lcond, s.lflags)
    }
    fun pushSong(startRow: Int = 0) {
        Native.setSong(songPat.toIntArray(), songRep.toIntArray())
        Native.setSongMode(songMode && songPat.isNotEmpty(), songLoop, startRow)
    }
    fun pushPattern(p: Int) {
        for (t in 0 until TRACKS) pushPatternTrack(p, t)
    }
    fun pushPatternTrack(p: Int, t: Int) {
        Native.setLength(p, t, patterns[p].len[t]); Native.setRes(p, t, patterns[p].res[t])
        for (i in 0 until MAX_STEPS) pushStep(p, t, i)
    }
    fun pushTrack(t: Int, withMachine: Boolean) {
        val tr = tracks[t]
        if (withMachine) Native.setMachine(t, tr.machine)
        for (i in 0 until TRACK_PARAMS) Native.setParam(t, i, tr.params[i])
        Native.setMute(t, tr.mute)
        Native.setSolo(t, tr.solo)
        Native.setInsert(t, 0, tr.insType[0]); Native.setInsert(t, 1, tr.insType[1])
        Native.setSlices(t, tr.slices)
        for (k in 0 until MOD_SLOTS) Native.setModSlot(t, k, tr.modSrc[k], tr.modDst[k])
        tr.arp.push(t)
        if (withMachine && tr.machine == SURGEXT) SurgeInfo.requestPatch(t, tr.surgePatch)
    }
    fun pushMod(t: Int, k: Int) { val tr = tracks[t]; Native.setModSlot(t, k, tr.modSrc[k], tr.modDst[k]) }
    fun pushAll() {
        Native.setBpm(bpm); Native.setSwing(swing)
        for (i in 0 until MASTER_PARAMS) Native.setMaster(i, master[i])
        for (s in 0 until 4) Native.setMasterFx(s, mfxType[s])
        for (t in 0 until TRACKS) pushTrack(t, true)
        // the engine starts from empty patterns, so only non-empty steps need sending
        Native.clearPatterns()
        for (p in 0 until PATTERNS) for (t in 0 until TRACKS) {
            Native.setLength(p, t, patterns[p].len[t]); Native.setRes(p, t, patterns[p].res[t])
            for (i in 0 until MAX_STEPS) if (!patterns[p].steps[t][i].isDefault()) pushStep(p, t, i)
        }
        pushSong()
        for (k in 0 until 4) pushLfo(k)
    }

    // ---------------- JSON
    fun toJson(): JSONObject {
        val o = JSONObject()
        o.put("format", "tinystudio-1"); o.put("name", name); o.put("bpm", bpm.toDouble()); o.put("swing", swing.toDouble())
        o.put("master", JSONArray(master.map { it.toDouble() }))
        val ta = JSONArray()
        for (tr in tracks) {
            val j = JSONObject()
            j.put("machine", tr.machine); j.put("mute", tr.mute); j.put("solo", tr.solo)
            j.put("ins", JSONArray(tr.insType.toList()))
            j.put("params", JSONArray(tr.params.map { it.toDouble() }))
            tr.sampleUri?.let { j.put("sampleUri", it) }
            tr.sampleName?.let { j.put("sampleName", it) }
            if (tr.sampleDir.isNotEmpty()) j.put("sampleDir", JSONArray(tr.sampleDir))
            tr.sampleDirName?.let { j.put("sampleDirName", it) }
            j.put("slices", JSONArray(tr.slices.toList()))
            j.put("sliceSens", tr.sliceSens.toDouble())
            j.put("modSrc", JSONArray(tr.modSrc.toList())); j.put("modDst", JSONArray(tr.modDst.toList()))
            j.put("arp", tr.arp.toJson())
            tr.surgePatch?.let { j.put("surgePatch", it) }
            if (tr.surgeSlots.any { it >= 0 }) { j.put("surgeSlots", JSONArray(tr.surgeSlots.toList())); j.put("surgeSlotNames", JSONArray(tr.surgeSlotNames.toList())) }
            if (tr.surgeFx >= 0) j.put("surgeFx", tr.surgeFx)
            tr.surgeMods?.let { j.put("surgeMods", JSONArray(it)) }
            ta.put(j)
        }
        o.put("tracks", ta)
        val pa = JSONArray()
        for (p in patterns) {
            val j = JSONObject()
            j.put("len", JSONArray(p.len.toList()))
            j.put("res", JSONArray(p.res.toList()))
            val sa = JSONArray()
            for (t in 0 until TRACKS) for (i in 0 until MAX_STEPS) {
                val s = p.steps[t][i]
                if (s.isDefault()) continue
                val sj = JSONObject()
                sj.put("t", t); sj.put("i", i); sj.put("on", s.on); sj.put("vel", s.vel); sj.put("prob", s.prob)
                sj.put("cond", s.cond); sj.put("rat", s.ratchet); sj.put("chord", s.chord); sj.put("note", s.note)
                sj.put("micro", s.micro); sj.put("len", s.len.toDouble())
                if (s.lprob != 100) sj.put("lprob", s.lprob)
                if (s.lcond != 0) sj.put("lcond", s.lcond)
                if (s.lflags != 0) sj.put("lflags", s.lflags)
                if (s.extra.any { it >= 0 }) sj.put("ex", JSONArray(s.extra.toList()))
                if (s.hasLocks()) {
                    val la = JSONArray()
                    for (k in 0 until TRACK_PARAMS) if (s.lock[k] >= 0f) la.put(JSONArray(listOf(k, s.lock[k].toDouble())))
                    sj.put("locks", la)
                }
                sa.put(sj)
            }
            j.put("steps", sa)
            pa.put(j)
        }
        o.put("patterns", pa)
        val sa = JSONArray()
        for (k in songPat.indices) sa.put(JSONArray(listOf(songPat[k], songRep[k])))
        o.put("song", sa); o.put("songMode", songMode); o.put("songLoop", songLoop)
        val la = JSONArray()
        for (l in lfos) {
            val j = JSONObject()
            j.put("wave", l.wave); j.put("rate", l.rate.toDouble()); j.put("sync", l.sync); j.put("retrig", l.retrig)
            j.put("dest", JSONArray(l.dest.toList())); j.put("depth", JSONArray(l.depth.map { it.toDouble() }))
            la.put(j)
        }
        o.put("lfos", la)
        o.put("destStride", DEST_STRIDE)
        o.put("mfx", JSONArray(mfxType.toList()))
        o.put("masterVer", 2)
        o.put("fxSlots", JSONArray(fxSlots.toList()))
        return o
    }

    companion object {
        fun fromJson(o: JSONObject): Project {
            val pr = Project()
            pr.name = o.optString("name", "untitled")
            pr.bpm = o.optDouble("bpm", 120.0).toFloat()
            pr.swing = o.optDouble("swing", 50.0).toFloat()
            o.optJSONArray("master")?.let { a -> for (i in 0 until minOf(a.length(), MASTER_PARAMS)) pr.master[i] = a.getDouble(i).toFloat() }
            if (o.optInt("masterVer", 1) < 2) {   // older projects: new compressor starts at defaults, off
                for (i in 9 until MASTER_PARAMS) pr.master[i] = Defs.masterDefault(i)
            }
            o.optJSONArray("mfx")?.let { a -> for (s in 0 until minOf(4, a.length())) pr.mfxType[s] = a.getInt(s).coerceIn(0, Defs.inserts.size - 1) }
            o.optJSONArray("tracks")?.let { ta ->
                for (t in 0 until minOf(ta.length(), TRACKS)) {
                    val j = ta.getJSONObject(t); val tr = pr.tracks[t]
                    tr.machine = j.optInt("machine", 0).coerceIn(0, Defs.machines.size - 1)
                    tr.mute = j.optBoolean("mute", false)
                    tr.solo = j.optBoolean("solo", false)
                    j.optJSONArray("ins")?.let { a -> for (s in 0 until minOf(2, a.length())) tr.insType[s] = a.getInt(s).coerceIn(0, Defs.inserts.size - 1) }
                    j.optJSONArray("params")?.let { a -> for (i in 0 until minOf(a.length(), TRACK_PARAMS)) tr.params[i] = a.getDouble(i).toFloat() }
                    tr.sampleUri = if (j.has("sampleUri")) j.getString("sampleUri") else null
                    tr.sampleName = if (j.has("sampleName")) j.getString("sampleName") else null
                    j.optJSONArray("sampleDir")?.let { a -> tr.sampleDir = List(a.length()) { a.getString(it) } }
                    tr.sampleDirName = if (j.has("sampleDirName")) j.getString("sampleDirName") else null
                    j.optJSONArray("slices")?.let { a -> tr.slices = IntArray(a.length()) { a.getInt(it) } }
                    if (tr.slices.isEmpty()) tr.slices = intArrayOf(0)
                    tr.sliceSens = j.optDouble("sliceSens", .6).toFloat()
                    tr.surgePatch = if (j.has("surgePatch")) j.getString("surgePatch") else null
                    j.optJSONArray("surgeSlots")?.let { a -> for (k in 0 until minOf(SURGE_SLOTS, a.length())) tr.surgeSlots[k] = a.getInt(k) }
                    j.optJSONArray("surgeSlotNames")?.let { a -> for (k in 0 until minOf(SURGE_SLOTS, a.length())) tr.surgeSlotNames[k] = a.getString(k) }
                    tr.surgeFx = j.optInt("surgeFx", -1)
                    tr.surgeMods = j.optJSONArray("surgeMods")?.let { a -> List(a.length()) { a.getString(it) } }
                    j.optJSONArray("modSrc")?.let { a -> for (k in 0 until minOf(MOD_SLOTS, a.length())) tr.modSrc[k] = a.getInt(k).coerceIn(0, Defs.modSources.size - 1) }
                    j.optJSONArray("modDst")?.let { a -> for (k in 0 until minOf(MOD_SLOTS, a.length())) tr.modDst[k] = a.getInt(k).coerceIn(-1, 47) }
                    j.optJSONObject("arp")?.let { tr.arp.fromJson(it) } ?: run { tr.arp.fromJson(JSONObject()) }
                }
            }
            o.optJSONArray("patterns")?.let { pa ->
                for (p in 0 until minOf(pa.length(), PATTERNS)) {
                    val j = pa.getJSONObject(p); val pd = pr.patterns[p]
                    j.optJSONArray("len")?.let { a -> for (t in 0 until minOf(a.length(), TRACKS)) pd.len[t] = a.getInt(t).coerceIn(1, MAX_STEPS) }
                    j.optJSONArray("res")?.let { a -> for (t in 0 until minOf(a.length(), TRACKS)) pd.res[t] = a.getInt(t).coerceIn(0, 2) }
                    j.optJSONArray("steps")?.let { sa ->
                        for (k in 0 until sa.length()) {
                            val sj = sa.getJSONObject(k)
                            val t = sj.getInt("t"); val i = sj.getInt("i")
                            if (t !in 0 until TRACKS || i !in 0 until MAX_STEPS) continue
                            val s = pd.steps[t][i]
                            s.on = sj.optBoolean("on"); s.vel = sj.optInt("vel", 100); s.prob = sj.optInt("prob", 100)
                            s.cond = sj.optInt("cond", 0); s.ratchet = sj.optInt("rat", 1); s.chord = sj.optInt("chord", 0)
                            s.note = sj.optInt("note", 60); s.micro = sj.optInt("micro", 0); s.len = sj.optDouble("len", 1.0).toFloat()
                            s.lprob = sj.optInt("lprob", 100); s.lcond = sj.optInt("lcond", 0)
                            sj.optInt("lflags", 0).let { f -> s.lsep = f and 1 != 0; s.lockOnly = f and 2 != 0 }
                            sj.optJSONArray("ex")?.let { ea -> for (q in 0 until minOf(3, ea.length())) s.extra[q] = ea.getInt(q) }
                            sj.optJSONArray("locks")?.let { la ->
                                for (q in 0 until la.length()) {
                                    val e = la.getJSONArray(q); val idx = e.getInt(0)
                                    if (idx in 0 until TRACK_PARAMS) s.lock[idx] = e.getDouble(1).toFloat()
                                }
                            }
                        }
                    }
                }
            }
            o.optJSONArray("song")?.let { sa ->
                for (k in 0 until minOf(sa.length(), 64)) {
                    val e = sa.getJSONArray(k)
                    pr.songPat.add(e.getInt(0).coerceIn(0, PATTERNS - 1)); pr.songRep.add(e.getInt(1).coerceIn(1, 64))
                }
            }
            pr.songMode = o.optBoolean("songMode", false)
            pr.songLoop = o.optBoolean("songLoop", true)
            o.optJSONArray("lfos")?.let { la ->
                for (k in 0 until minOf(4, la.length())) {
                    val j = la.getJSONObject(k); val l = pr.lfos[k]
                    l.wave = j.optInt("wave", 0).coerceIn(0, 6); l.rate = j.optDouble("rate", .4).toFloat()
                    l.sync = j.optBoolean("sync", true); l.retrig = j.optBoolean("retrig", false)
                    val oldStride = o.optInt("destStride", 16)
                    j.optJSONArray("dest")?.let { a -> for (d in 0 until minOf(3, a.length())) {
                        val v = a.getInt(d)
                        l.dest[d] = if (v in 0 until 1000 && oldStride != DEST_STRIDE) (v / oldStride) * DEST_STRIDE + v % oldStride else v
                    } }
                    j.optJSONArray("depth")?.let { a -> for (d in 0 until minOf(3, a.length())) l.depth[d] = a.getDouble(d).toFloat() }
                }
            }
            o.optJSONArray("fxSlots")?.let { a -> for (i in 0 until minOf(12, a.length())) pr.fxSlots[i] = a.getInt(i) }
            return pr
        }

        /** A small starter kit + beat so the app makes sound straight away. */
        fun demo(): Project {
            val pr = Project()
            pr.name = "demo"
            val kit = intArrayOf(0, 1, 2, 3, 6, 7, 9, SERGE)
            for (t in 0 until TRACKS) {
                val tr = pr.tracks[t]
                tr.setMachineDefaults(kit[t])
                for (i in 0 until 4) tr.params[12 + i] = Defs.trackDefaults[i]
            }
            pr.tracks[2].params[13] = .62f
            pr.tracks[4].params[15] = .35f
            pr.tracks[5].params[15] = .45f; pr.tracks[5].params[12] = .55f
            pr.tracks[7].params[14] = .35f; pr.tracks[7].params[15] = .3f; pr.tracks[7].params[12] = .6f
            val p = pr.patterns[0]
            for (i in 0 until 16 step 4) p.steps[0][i].on = true
            p.steps[0][14].apply { on = true; prob = 50; vel = 80 }
            p.steps[1][4].on = true; p.steps[1][12].on = true
            p.steps[1][15].apply { on = true; vel = 50; cond = Defs.conditions.indexOf("4:4") }
            for (i in 0 until 16) p.steps[2][i].apply {
                on = true; vel = if (i % 4 == 2) 110 else 70
                if (i % 2 == 1) { prob = 65; micro = -2 }
            }
            p.steps[2][7].ratchet = 3
            p.steps[3][12].apply { on = true; cond = Defs.conditions.indexOf("2:2") }
            p.steps[4][3].on = true; p.steps[4][10].on = true; p.steps[4][11].apply { on = true; micro = 4; vel = 80; lock[0] = .38f }
            p.steps[5][0].apply { on = true; cond = Defs.conditions.indexOf("1:2") }
            val bass = intArrayOf(36, -1, 36, -1, 39, -1, -1, 36, -1, 43, -1, 36, 41, -1, 39, -1)
            for (i in 0 until 16) if (bass[i] >= 0) p.steps[7][i].apply { on = true; note = bass[i]; len = .75f }
            // track 8: Serge "Sub Bass" patch, mod matrix: random -> fold, velocity -> cutoff
            pr.tracks[7].applySergePatch(6)
            p.steps[7][0].lock[4] = .45f
            pr.tracks[7].modSrc[0] = 5; pr.tracks[7].modDst[0] = 4; pr.tracks[7].params[P_MOD_AMT0] = .65f
            pr.tracks[7].modSrc[1] = 3; pr.tracks[7].modDst[1] = 6; pr.tracks[7].params[P_MOD_AMT0 + 1] = .62f
            // track 1: random pitch wobble per hit
            pr.tracks[0].modSrc[0] = 5; pr.tracks[0].modDst[0] = 0; pr.tracks[0].params[P_MOD_AMT0] = .53f
            // pattern B: variation
            pr.patterns[1].copyFrom(p)
            pr.patterns[1].steps[0][10].on = true
            pr.patterns[1].steps[1][4].ratchet = 2
            pr.songPat.addAll(listOf(0, 1)); pr.songRep.addAll(listOf(2, 2))
            return pr
        }
    }
}

