// TinyStudio plugin - engine/parameter definitions, ported from the Android app's Model.kt (Defs)
#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include <string>
#include <vector>

namespace defs {

constexpr int TRACKS = 8, MAX_STEPS = 128, PATTERNS = 8, TRACK_PARAMS = 64, MOD_SLOTS = 8, MASTER_PARAMS = 56;
constexpr int P_MENV_A = 48, P_MENV_D = 49, P_MLFO_RATE = 50, P_MLFO_SHAPE = 51, P_MOD_AMT0 = 52;
constexpr int SERGE = 25, SURGEXT = 26, COMPLEX = 27, SLOPES = 28, PLAITS = 29;
constexpr int DEST_STRIDE = 64;

enum class Kind { DRUM, SLICER, SYNTH, GRAIN };

struct MachineDef {
    juce::String name, shortName; Kind kind;
    std::vector<juce::String> params; std::vector<float> defaults;
    std::vector<juce::String> params2; std::vector<float> defaults2;
};

using S = std::vector<juce::String>;
using F = std::vector<float>;
inline std::vector<float> fill(int n, float v) { return std::vector<float>((size_t)n, v); }

inline const std::vector<MachineDef> &machines() {
    static const std::vector<MachineDef> m = {
        {"BD Classic", "BD", Kind::DRUM, S{"Pitch", "Decay", "Sweep", "SwpTime", "Click", "Drive", "Tone", "Noise"}, F{.35f, .45f, .5f, .35f, .3f, 0, .7f, 0}, {}, {}},
        {"SD Classic", "SD", Kind::DRUM, S{"Pitch", "Decay", "Snappy", "NzDecay", "NzTone", "Detune", "Sweep", "Drive"}, F{.4f, .35f, .55f, .4f, .5f, .4f, .2f, 0}, {}, {}},
        {"HH Metal", "HH", Kind::DRUM, S{"Tune", "Decay", "Color", "Metal", "Reso", "Drive"}, F{.5f, .15f, .6f, .6f, .3f, 0}, {}, {}},
        {"Clap", "CP", Kind::DRUM, S{"Tone", "Decay", "Spread", "Reps", "Q", "Drive", "Room"}, F{.5f, .4f, .4f, .5f, .3f, 0, .4f}, {}, {}},
        {"FM Perc", "FM", Kind::DRUM, S{"Pitch", "Decay", "Ratio", "FM Amt", "FM Dec", "Sweep", "Noise", "Drive"}, F{.45f, .35f, .3f, .4f, .3f, .2f, .05f, 0}, {}, {}},
        {"Metal Bell", "CB", Kind::DRUM, S{"Pitch", "Decay", "Detune", "Tone", "Reso", "Drive"}, F{.5f, .3f, .45f, .4f, .3f, 0}, {}, {}},
        {"PM Drum", "PMD", Kind::DRUM, S{"Pitch", "Decay", "Damp", "Tension", "Strike", "Hardness", "Wires", "Shape", "Drive"}, F{.3f, .45f, .4f, .3f, .3f, .5f, 0, 0, 0}, {}, {}},
        {"PM Cymbal", "PMC", Kind::DRUM, S{"Pitch", "Decay", "Damp", "Spread", "Strike", "Hardness", "Sizzle", "Bell", "Drive"}, F{.4f, .55f, .3f, .6f, .5f, .7f, .4f, .2f, 0}, {}, {}},
        {"PM Bar", "PMB", Kind::DRUM, S{"Pitch", "Decay", "Damp", "Material", "Strike", "Hardness", "Tube", "Noise", "Drive"}, F{.5f, .45f, .3f, .5f, .3f, .5f, .3f, .05f, 0}, {}, {}},
        {"Slicer", "SLC", Kind::SLICER, S{"Pitch", "Start", "Length", "Decay", "Reverse", "Filter", "Reso", "Drive", "Choke", "Gain", "Gate", "Release"}, F{.5f, 0, 1, 1, 0, .5f, .2f, 0, 1, .77f, 1, .15f}, {}, {}},
        {"Poly Synth", "SYN", Kind::SYNTH, S{"Wave", "Detune", "Sub", "Cutoff", "Reso", "FEnv", "Attack", "Decay", "Sustain", "Release", "Vibrato", "Drive"}, F{0, .3f, .2f, .45f, .3f, .35f, .05f, .4f, .6f, .35f, 0, 0}, {}, {}},
        {"Granular", "GRN", Kind::GRAIN, S{"Position", "Size", "Density", "Spray", "Pitch", "Jitter", "Spread", "Reverse", "Scan", "Attack", "Release", "Tone"}, F{.3f, .5f, .5f, .2f, .5f, .1f, .5f, 0, .5f, .25f, .4f, .85f}, {}, {}},
        {"FM Poly", "FMS", Kind::SYNTH, S{"Ratio", "Fine", "Index", "IdxEnv", "IdxDec", "Feedbk", "Attack", "Decay", "Sustain", "Release", "Vibrato", "Drive"}, F{.1f, .5f, .2f, .35f, .35f, .1f, .02f, .45f, .5f, .35f, 0, 0}, {}, {}},
        {"PM String", "STR", Kind::SYNTH, S{"Decay", "Damp", "Pick", "Bright", "Body", "Detune", "Release", "Drive"}, F{.55f, .35f, .3f, .6f, .3f, .2f, .35f, 0}, {}, {}},
        {"Chip Perc", "CHP", Kind::DRUM, S{"Pitch", "Decay", "Sweep", "SwpTime", "Noise", "Metal", "Bits", "Rate", "Duty"}, F{.45f, .3f, .3f, .3f, .2f, 0, .3f, .1f, .5f}, {}, {}},
        {"KS Drum", "KSD", Kind::DRUM, S{"Pitch", "Decay", "Blend", "Bright", "Damp", "Bend", "Drive"}, F{.35f, .4f, .5f, .7f, .3f, .3f, 0}, {}, {}},
        {"Vox Perc", "VOX", Kind::DRUM, S{"Vowel", "Decay", "Pitch", "Breath", "Shift", "Sweep", "Q", "Drive"}, F{.3f, .3f, .4f, .5f, .5f, .5f, .4f, 0}, {}, {}},
        {"West Coast", "WST", Kind::SYNTH, S{"Ratio", "FM", "Fold", "Symm", "FoldEnv", "Vibrato", "Attack", "Decay", "Sustain", "Release", "LPG Res", "Drive"}, F{.1f, .3f, .3f, .5f, .4f, 0, .05f, .45f, .3f, .4f, .2f, 0}, {}, {}},
        {"Phase Dist", "PD", Kind::SYNTH, S{"Wave", "DCW", "DCW Env", "DCW Dec", "Reso", "Detune", "Attack", "Decay", "Sustain", "Release", "Vibrato", "Drive"}, F{0, .3f, .5f, .4f, .3f, .3f, .03f, .5f, .6f, .4f, 0, 0}, {}, {}},
        {"Formant", "FMT", Kind::SYNTH, S{"Vowel", "VowelEnv", "Shift", "Q", "Breath", "Detune", "Attack", "Decay", "Sustain", "Release", "Vibrato", "Drive"}, F{.2f, .65f, .5f, .5f, .1f, .3f, .1f, .5f, .7f, .45f, .2f, 0}, {}, {}},
        {"Sampler", "SMP", Kind::DRUM, S{"Pitch", "Start", "Length", "Decay", "Reverse", "Filter", "Reso", "Drive", "Choke", "Gain", "Gate", "Release"}, F{.5f, 0, 1, 1, 0, .5f, .2f, 0, 1, .77f, 0, .15f}, {}, {}},
        {"PM Voice", "VOC", Kind::SYNTH, S{"Vowel", "Lips", "Throat", "Tension", "Breath", "Vibrato", "Attack", "Decay", "Sustain", "Release", "Jitter", "Drive"}, F{0, 0, .4f, .5f, .15f, .25f, .08f, .5f, .8f, .35f, .3f, 0}, {}, {}},
        {"FM4", "FM4", Kind::SYNTH, S{"Algo", "Feedbk", "Op1 Rat", "Op1 Lvl", "Op2 Rat", "Op2 Lvl", "Op3 Rat", "Op3 Lvl", "Op4 Rat", "Op4 Lvl", "Vibrato", "Drive"},
            F{.05f, .1f, .1f, .85f, .1f, .5f, .17f, .3f, .1f, .2f, 0, 0},
            S{"Op1 Dec", "Op1 Sus", "Op2 Dec", "Op2 Sus", "Op3 Dec", "Op3 Sus", "Op4 Dec", "Op4 Sus", "Attack", "Release", "Detune", "VelSens", "Cutoff", "Reso", "FEnv", "FEnvDec"},
            F{.5f, .7f, .4f, .4f, .35f, .2f, .3f, .1f, .02f, .35f, .1f, .5f, 1, .2f, 0, .4f}},
        {"Analog", "ANA", Kind::SYNTH, S{"Osc1", "Osc2", "Tune2", "Fine2", "Mix", "Sub", "Noise", "Cutoff", "Reso", "FEnv", "Drive", "Glide"},
            F{0, 0, .5f, .55f, .5f, 0, 0, .45f, .2f, .75f, 0, 0},
            S{"F Atk", "F Dec", "F Sus", "F Rel", "A Atk", "A Dec", "A Sus", "A Rel", "FiltType", "KeyTrk", "PWM", "Sync", "Unison", "Vel>Filt", "Vel>Amp", "Vibrato"},
            F{.02f, .45f, .3f, .4f, .02f, .5f, .8f, .4f, .3f, .5f, 0, 0, 0, .3f, .5f, 0}},
        {"Wavetable", "WT", Kind::SYNTH, S{"Table", "Position", "PosEnv", "LFO Dep", "LFO Rate", "Detune", "Unison", "Sub", "Cutoff", "Reso", "FEnv", "Drive"},
            F{.01f, .3f, .5f, 0, .3f, .3f, 0, 0, .55f, .2f, .7f, 0},
            S{"P Atk", "P Dec", "P Sus", "P Rel", "F Atk", "F Dec", "F Sus", "F Rel", "A Atk", "A Dec", "A Sus", "A Rel", "FiltType", "KeyTrk", "Vel>Amp", "Vibrato"},
            F{.02f, .5f, .4f, .4f, .02f, .45f, .3f, .4f, .02f, .5f, .8f, .4f, 0, .5f, .5f, 0}},
        {"Serge", "SRG", Kind::SYNTH, S{"Patch", "Tune", "Fine", "Shape", "Fold", "Symm", "Cutoff", "Q", "Mode", "Ratio", "ModAmt", "Drive"},
            F{.06f, .5f, .5f, .7f, .35f, .5f, .55f, .3f, 0, .15f, .4f, .1f},
            S{"S1 Rise", "S1 Fall", "S1 Curve", "S1 Cycle", "S2 Rise", "S2 Fall", "S2 Curve", "S2 Cycle", "S1>Cut", "S1>Fold", "S1>Pitch", "S2 Hold", "Glide", "Noise", "Spread", "VelSens"},
            F{.05f, .45f, .5f, 0, .05f, .5f, .5f, 0, .75f, .65f, .5f, 1, 0, 0, .5f, .5f}},
        {"Surge XT", "SXT", Kind::SYNTH, S{"Macro 1", "Macro 2", "Macro 3", "Macro 4", "Macro 5", "Macro 6", "Macro 7", "Macro 8", "Cutoff", "Reso", "Attack", "Release"},
            fill(12, .5f), S{"Decay", "Sustain", "Env>Filt", "F Decay", "Pitch", "Volume", "Width"}, fill(7, .5f)},
        {"Complex", "CPX", Kind::SYNTH, S{"Patch", "Tune", "Fine", "Shape", "Timbre", "Symm", "Ratio", "FM", "AM", "Tone", "Res", "Drive"}, fill(12, .5f),
            S{"E1 Rise", "E1 Fall", "E1 Curve", "E1 Loop", "E1 Ratio", "E1>FM", "E1>Timbre", "E1>Pitch", "E2 Rise", "E2 Fall", "E2 Mode", "E2>Timbre", "ModFine", "Noise", "Spread", "VelSens"}, fill(16, .5f)},
        {"Slopes", "SLP", Kind::SYNTH, S{"Patch", "Tune", "Fine", "Skew", "Curve", "Shape", "Edge", "B Ratio", "B>Speed", "B>Skew", "Ring", "Drive"}, fill(12, .5f),
            S{"B Skew", "B Curve", "Comb", "Tone", "C Rise", "C Fall", "C Curve", "C Mode", "C>Shape", "C>B", "C>Tone", "Glide", "Noise", "Sub", "Spread", "VelSens"}, fill(16, .5f)},
        {"Plaits", "PLT", Kind::SYNTH, S{"Model", "Tune", "Fine", "Harmonics", "Timbre", "Morph", "Decay", "Colour", "Env>Timb", "Env>Morph", "Env>FM", "Aux Mix"},
            F{8.5f / 24.f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, 0},
            S{"Mode", "Glide", "Width", "Vel>Timb", "Vel>Lvl", "Voices", "Spread", "Level"}, F{0, 0, .3f, .5f, .5f, 1, .5f, .5f}},
    };
    return m;
}
inline int machineCount() { return (int)machines().size(); }
/** picker groups for the plugin (Surge XT is not in the plugin build) */
inline const std::vector<std::pair<juce::String, std::vector<int>>> &machineGroups() {
    static const std::vector<std::pair<juce::String, std::vector<int>>> g = {
        {"Classic drum", {0, 1, 2, 3, 4, 5}}, {"Unusual drum", {14, 15, 16}}, {"Physical model", {6, 7, 8, 13, 21}},
        {"Sample", {9, 20, 11}}, {"Synth", {10, 23, 24, 12, 22, 17, 18, 19}},
        {"Serge / West Coast", {25, 27, 28}}, {"Mutable Plaits", {29}},
    };
    return g;
}
inline bool usesSample(int m) { return m == 9 || m == 11 || m == 20; }
inline bool isPatchEngine(int m) { return m == SERGE || m == COMPLEX || m == SLOPES; }

struct InsertDef { juce::String name; S params; F defaults; };
inline const std::vector<InsertDef> &inserts() {
    static const std::vector<InsertDef> v = {
        {"Off", {}, {}}, {"Filter", {"Cutoff", "Reso", "Mode"}, {.6f, .3f, 0}}, {"Drive", {"Drive", "Tone", "Output"}, {.4f, .6f, .6f}},
        {"Crush", {"Bits", "Rate"}, {.5f, .3f}}, {"Chorus", {"Rate", "Depth", "Delay"}, {.3f, .5f, .4f}}, {"Phaser", {"Rate", "Depth", "Feedbk"}, {.3f, .7f, .5f}},
        {"Comp", {"Thresh", "Ratio", "Makeup"}, {.6f, .5f, .2f}}, {"EQ", {"Low", "Mid", "High"}, {.5f, .5f, .5f}}, {"Trem/Pan", {"Rate", "Depth", "Mode"}, {.5f, .6f, 0}},
        {"Echo", {"Time", "Feedbk", "Tone"}, {.4f, .4f, .6f}}, {"Ring Mod", {"Freq"}, {.4f}}, {"Fold", {"Fold", "Symm"}, {.3f, .5f}},
        {"Tape", {"Drive", "Wobble", "Tone"}, {.3f, .3f, .6f}}, {"Width", {"Width", "BassMono"}, {.6f, .5f}},
        {"Tape Deck", {"Saturate", "Warmth", "Wow", "Flutter", "WowRate", "Age"}, {.3f, .4f, .3f, .25f, .4f, .15f}},
        {"Reverb", {"Size", "Damp", "Level"}, {.5f, .4f, .3f}}, {"Sync Delay", {"Time", "Feedbk", "PingPong", "Tone", "Mod"}, {.4f, .4f, .6f, .6f, .1f}},
        {"Auto Filter", {"Cutoff", "Reso", "EnvAmt", "LFORate", "LFODep", "Mode"}, {.35f, .45f, .75f, .3f, 0, 0}},
        {"Transient", {"Attack", "Sustain", "Output"}, {.65f, .5f, .5f}}, {"Vinyl", {"Crackle", "Hiss", "Wear", "Warp"}, {.3f, .2f, .3f, .1f}},
        {"Exciter", {"Freq", "Amount", "Air"}, {.5f, .3f, .2f}}, {"Gate", {"Thresh", "Release", "Range"}, {.3f, .3f, 1}},
        {"Distortion", {"Type", "Drive", "Tone", "Bias", "Tight", "Output"}, {1.5f / 10.f, .4f, .6f, .5f, .15f, 1.f / 3.f}},
        {"Dub Echo", {"Time", "Feedbk", "Tone", "Model", "Wear", "Spread"}, {5.5f / 14.f, .5f, .45f, .5f / 6.f, .35f, .6f}},
        {"Spring", {"Decay", "Tone", "Drip", "Tension", "LowCut", "Drive"}, {.5f, .5f, .6f, .5f, .3f, .25f}},
        {"Multi Filter", {"Type", "Cutoff", "Reso", "Drive", "Env", "EnvTime"}, {.05f, .55f, .3f, .1f, .5f, .3f}},
    };
    return v;
}
inline const std::vector<std::pair<juce::String, std::vector<int>>> &insertGroups() {
    static const std::vector<std::pair<juce::String, std::vector<int>>> g = {
        {"Drive", {22, 11, 3, 10}}, {"Filter / EQ", {25, 17, 7, 20}}, {"Delay / Space", {23, 16, 24, 15}},
        {"Modulation", {4, 5, 8, 13}}, {"Dynamics", {6, 18, 21}}, {"Colour", {14, 19}}, {"Legacy", {1, 2, 9, 12}},
    };
    return g;
}

// ---------------------------------------------------------------- small formatters
inline juce::String pick(const S &list, float v) { int i = juce::jlimit(0, (int)list.size() - 1, (int)(v * ((float)list.size() - .01f))); return list[(size_t)i]; }
inline juce::String hz(float v, float lo, float hi) { double f = lo * std::pow((double)hi / lo, (double)v); return f >= 1000 ? juce::String(f / 1000, 1) + "k" : juce::String(juce::roundToInt(f)) + "Hz"; }
inline juce::String sgn(int x) { return x > 0 ? "+" + juce::String(x) : juce::String(x); }
inline juce::String dbs(float db) { int d = juce::roundToInt(db); return sgn(d) + "dB"; }
inline juce::String bip(float v) { return sgn(juce::roundToInt((v - .5f) * 200)); }
inline juce::String pct(float v) { return juce::String(juce::roundToInt(v * 100)); }
inline int idx(float v, int n) { return juce::jlimit(0, n - 1, (int)(v * ((float)n - .01f))); }
inline juce::String three(float v, const char *a, const char *b, const char *c) { return v < .33f ? a : (v < .66f ? b : c); }
inline juce::String curveName(float v) { return v < .4f ? "Log" : (v > .6f ? "Exp" : "Lin"); }
inline juce::String slopeMs(float v, double lo, double hi) { double s = lo * std::pow(hi / lo, (double)v); return s < 1 ? juce::String(juce::roundToInt(s * 1000)) + "ms" : juce::String(s, 1) + "s"; }
inline juce::String semis(float v) { return sgn(juce::roundToInt((v - .5f) * 48)); }
inline juce::String cents(float v, float range = 100) { return sgn(juce::roundToInt((v - .5f) * range)) + "c"; }

inline const S &distTypes() { static S s{"Soft", "Tube", "Overdrive", "Distortion", "Fuzz", "Rectify", "Fold", "Harmonic", "Transformer", "Destroy"}; return s; }
inline const S &echoModels() { static S s{"Tape", "Space 2-head", "Space 3-head", "BBD", "Digital", "Cassette"}; return s; }
inline const S &echoDivs() { static S s{"1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2", "1/2.", "1/1"}; return s; }
inline const S &filterTypes() { static S s{"Ladder 24", "LP 12", "Band", "HP 12", "HP 24", "Notch", "Peak", "Comb +", "Comb -", "Vowel"}; return s; }

inline int insIndex(int slot, int c) { return c == 6 ? 16 + slot * 4 + 3 : (c < 3 ? 16 + slot * 4 + c : 40 + slot * 4 + (c - 3)); }
/** inverse of insIndex: slot (first) and control (second), or {-1,-1} */
inline std::pair<int, int> insSlot(int i, int slots) {
    if (i >= 16 && i < 16 + slots * 4) { int s = (i - 16) / 4, j = (i - 16) % 4; return {s, j == 3 ? 6 : j}; }
    if (i >= 40 && i < 40 + slots * 4) { int s = (i - 40) / 4, j = (i - 40) % 4; if (j == 3) return {-1, -1}; return {s, 3 + j}; }
    return {-1, -1};
}
inline juce::String insName(int ty, int c) {
    if (ty <= 0) return {};
    if (c == 6) return "Mix";
    const auto &p = inserts()[(size_t)ty].params; return c < (int)p.size() ? p[(size_t)c] : juce::String();
}
inline float insDefault(int ty, int c) {
    if (c == 6) return 1.f;
    const auto &d = inserts()[(size_t)juce::jmax(0, ty)].defaults; return c < (int)d.size() ? d[(size_t)c] : .5f;
}
inline juce::String formatInsert(int ty, int c, float v) {
    static const S syncDivs{"1/32", "1/16", "3/32", "1/8", "3/16", "1/4", "3/8", "1/2"};
    if (c == 6) return pct(v) + "%";
    if (ty == 22) switch (c) { case 0: return pick(distTypes(), v); case 1: return "+" + juce::String(juce::roundToInt(v * 48)) + "dB"; case 2: return hz(v, 900, 18000);
                                case 3: return bip(v); case 4: return hz(v, 20, 900); default: return dbs(v * 36 - 12); }
    if (ty == 23) switch (c) { case 0: return pick(echoDivs(), v); case 1: return juce::String(juce::roundToInt(v * 110)) + "%"; case 3: return pick(echoModels(), v);
                                case 5: return v < .03f ? "Mono" : (v > .97f ? "Ping-pong" : pct(v) + "%"); default: return pct(v); }
    if (ty == 24) switch (c) { case 3: return juce::String(juce::roundToInt((.022f + v * .05f) * 1000)) + "ms"; case 4: return hz(v, 60, 600); default: return pct(v); }
    if (ty == 25) switch (c) { case 0: return pick(filterTypes(), v); case 1: return hz(v, 25, 18000); case 4: return bip(v);
                                case 5: return juce::String(juce::roundToInt(20.0 * std::pow(45.0, (double)v))) + "ms"; default: return pct(v); }
    if (ty == 1 && c == 2) return v < .33f ? "LP" : (v < .66f ? "BP" : "HP");
    if (ty == 17 && c == 5) return v < .33f ? "LP" : (v < .66f ? "BP" : "HP");
    if (ty == 8 && c == 2) return v < .5f ? "Trem" : "Pan";
    if (ty == 7) return dbs((v - .5f) * 24);
    if (ty == 18 && c < 2) return dbs((v - .5f) * 24);
    if (ty == 9 && c == 0) return juce::String(juce::roundToInt(10.0 * std::pow(60.0, (double)v))) + "ms";
    if (ty == 13 && c == 0) return juce::String(juce::roundToInt(v * 250)) + "%";
    if (ty == 16 && c == 0) return syncDivs[(size_t)juce::jlimit(0, 7, (int)(v * 7.99f))];
    if (ty == 14 && c == 4) return juce::String(0.15 * std::pow(2.5 / 0.15, (double)v), 2) + "Hz";
    if (ty == 21 && c == 0) return juce::String(juce::roundToInt(-70.f + v * 70.f)) + "dB";
    return pct(v);
}

inline const S &wtNames() { static S s{"Basic", "PWM", "Sync Saw", "Sync Sine", "Formant", "Vowels", "Harmonic", "Odd Build", "Saw Build", "Organ", "Bell", "FM 1:1", "FM 1:2", "FM 1:3", "Wavefold", "Drive",
    "Bit Saw", "Noise Spec", "Chebyshev", "Comb", "Reso Sweep", "Tilt", "PPG Steps", "Octaves", "Asym Pulse", "Phase Dist", "Choir", "Glass", "Metallic", "Gaps", "Drift", "Ring"}; return s; }
inline const S &resNames() { static S s{"1/16", "1/32", "1/64"}; return s; }
inline const S &trackParamNames() { static S s{"Level", "Pan", "Delay", "Reverb"}; return s; }
inline const F &trackDefaults() { static F f{.75f, .5f, 0, 0}; return f; }
inline const S &masterParams() { static S s{"DlyTime", "DlyFdbk", "DlyTone", "DlyLvl", "RevSize", "RevDamp", "RevLvl", "Drive", "Volume", "Comp", "Speed", "Key", "CmpMix", "DlyModel", "DlyWow", "DlyAge"}; return s; }
inline const F &masterDefaults() { static F f{5.5f / 14.f, .45f, .5f, .6f, .6f, .4f, .6f, 0, .8f, .5f, .4f, 0, 0, .5f / 6.f, .3f, .3f}; return f; }
inline float masterDefault(int i) {
    if (i < (int)masterDefaults().size()) return masterDefaults()[(size_t)i];
    if (i == 32) return .6f; if (i == 33) return .2f;
    if (i >= 16 && i < 32 && (i - 16) % 4 == 3) return 1.f;
    return .5f;
}
inline const S &lfoWaves() { static S s{"Sine", "Triangle", "Saw up", "Saw down", "Square", "S&H", "Random"}; return s; }
inline const S &lfoDivs() { static S s{"1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars"}; return s; }
inline juce::String lfoRate(bool sync, float v) {
    if (sync) return lfoDivs()[(size_t)juce::jlimit(0, 8, (int)(v * 8.99f))];
    double h = 0.02 * std::pow(1000.0, (double)v); return h < 1 ? juce::String(h, 2) + "Hz" : juce::String(h, 1) + "Hz";
}
/** performance FX library: engine id, pad label */
inline const std::vector<std::pair<int, juce::String>> &fxLib() {
    static const std::vector<std::pair<int, juce::String>> v = {
        {0, "REPEAT 1/4"}, {1, "REPEAT 1/8"}, {2, "REPEAT 1/16"}, {3, "REPEAT 1/32"}, {12, "REPEAT 1/8T"}, {13, "REPEAT 1/16T"},
        {14, "GLITCH"}, {4, "REVERSE"}, {5, "TAPE STOP"}, {15, "HALF SPEED"}, {6, "GATE 1/16"}, {16, "PUMP 1/4"},
        {7, "CRUSH"}, {22, "DISTORT"}, {20, "RING MOD"}, {21, "FLANGER"}, {17, "KILL LOW"}, {18, "KILL MID"}, {19, "KILL HIGH"},
        {8, "DUB THROW"}, {9, "FREEZE"}, {10, "LO-FI"}, {23, "MONO"}, {24, "WIDE"}, {11, "XY FILTER"}};
    return v;
}
inline juce::uint32 fxColour(int id) {
    switch (id) { case 0: case 1: case 2: case 3: case 12: case 13: case 14: return 0xFFFF6B5A; case 4: case 5: case 15: return 0xFFFFA94D;
        case 6: case 16: return 0xFFF5E663; case 7: case 22: case 20: return 0xFF6FE07A; case 21: case 17: case 18: case 19: return 0xFF4FD6C8;
        case 8: case 9: return 0xFF5AA9FF; default: return 0xFFA884FF; }
}
inline const S &vowels() { static S s{"A", "E", "I", "O", "U"}; return s; }
inline juce::String vowelName(float v) { return vowels()[(size_t)juce::jlimit(0, 4, (int)(v * 4.f + .5f))]; }

inline const S &conditions() {
    static S s = [] { S c{"-", "FILL", "!FILL", "PRE", "!PRE", "NEI", "!NEI", "1ST", "!1ST"}; for (int b = 2; b <= 8; ++b) for (int a = 1; a <= b; ++a) c.push_back(juce::String(a) + ":" + juce::String(b)); return c; }();
    return s;
}
inline const S &chords() { static S s{"-", "maj", "min", "maj7", "min7", "sus4", "5th", "oct", "7"}; return s; }
inline const S &fmRatios() { static S s{"0.5", "1", "1.5", "2", "2.5", "3", "3.5", "4", "5", "6", "7", "9"}; return s; }
inline juce::String noteName(int n) { static const char *nn[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}; return juce::String(nn[((n % 12) + 12) % 12]) + juce::String(n / 12 - 1); }

inline const S &modParamNames() { static S s{"Env Atk", "Env Dec", "LFO Rate", "LFO Shape"}; return s; }
inline const S &modSources() { static S s{"- off -", "Mod Env", "Track LFO", "Velocity", "Note", "Random", "LFO 1", "LFO 2", "LFO 3", "LFO 4"}; return s; }
inline const S &trackLfoShapes() { static S s{"Sine", "Tri", "Saw", "Square", "S&H"}; return s; }

inline juce::String paramName(int machine, int i) {
    const auto &m = machines()[(size_t)juce::jlimit(0, machineCount() - 1, machine)];
    if (i >= 48 && i <= 51) return modParamNames()[(size_t)(i - 48)];
    if (i >= 52 && i <= 59) return "Amt " + juce::String(i - 51);
    if (i >= 60) return {};
    if (i >= 24 && i <= 39) return i - 24 < (int)m.params2.size() ? m.params2[(size_t)(i - 24)] : juce::String();
    if (i >= 16) return {};
    if (i >= 12) return trackParamNames()[(size_t)(i - 12)];
    return i < (int)m.params.size() ? m.params[(size_t)i] : juce::String();
}
inline float paramDefault(int machine, int i) {
    const auto &m = machines()[(size_t)juce::jlimit(0, machineCount() - 1, machine)];
    if (i == 48) return 0; if (i == 49) return .4f; if (i == 50) return .4f; if (i == 51) return 0;
    if (i >= 52) return .5f;
    if (i >= 24 && i <= 39) return i - 24 < (int)m.defaults2.size() ? m.defaults2[(size_t)(i - 24)] : .5f;
    if (i >= 16) return .5f;
    if (i >= 12) return trackDefaults()[(size_t)(i - 12)];
    return i < (int)m.defaults.size() ? m.defaults[(size_t)i] : .5f;
}

// ---------------------------------------------------------------- patch engines
inline const S &sergePatchNames() { static S s{"Classic", "Bongo LPG", "Drone", "FM Bell", "Fold Pluck", "Ring Metal", "Sub Bass", "Noise Perc"}; return s; }
inline const S &complexPatchNames() { static S s{"Soft Sine", "Bongo", "Harsh Drone", "Bell", "Audio Loop", "Growl", "Sine Pad", "Chirp"}; return s; }
inline const S &slopesPatchNames() { static S s{"Pure", "Skew Lead", "Time FM", "Folded", "Comb Pluck", "Harsh Edge", "Breathing", "Sub Grind"}; return s; }
inline int sergePatch(float v) { return juce::jlimit(0, 7, (int)(v * 7.99f)); }
inline const S &patchNames(int m) { return m == COMPLEX ? complexPatchNames() : (m == SLOPES ? slopesPatchNames() : sergePatchNames()); }

using Preset = std::map<int, float>;
const std::vector<Preset> &presets(int m);   // Defs.cpp

inline const std::vector<S> &plaitsModels() {
    static const std::vector<S> v = {
        {"VA + Filter", "Filter char", "Cutoff", "Wave / sub"}, {"Phase Dist", "Dist freq", "Dist amt", "Asymmetry"},
        {"6-Op FM I", "Preset", "Mod level", "Env stretch"}, {"6-Op FM II", "Preset", "Mod level", "Env stretch"}, {"6-Op FM III", "Preset", "Mod level", "Env stretch"},
        {"Wave Terrain", "Terrain", "Path size", "Path offset"}, {"String Mach", "Chord", "Chorus/filt", "Waveform"}, {"Chiptune", "Chord", "Arpeggio", "PW / sync"},
        {"Virtual Analog", "Detune", "Square/sync", "Saw shape"}, {"Waveshaper", "Shaper", "Fold", "Asymmetry"}, {"2-Op FM", "Ratio", "FM index", "Feedback"},
        {"Formant", "Formant ratio", "Formant freq", "Width"}, {"Harmonic", "Bumps", "Main harm", "Bump shape"}, {"Wavetable", "Bank", "Row", "Column"},
        {"Chords", "Chord", "Inversion", "Waveform"}, {"Speech", "Synth type", "Species", "Phoneme"}, {"Swarm", "Pitch rand", "Density", "Grain size"},
        {"Filt Noise", "LP/BP/HP", "Clock", "Reso"}, {"Particles", "Freq rand", "Density", "Filter"}, {"String", "Inharmonic", "Brightness", "Decay"},
        {"Modal", "Material", "Brightness", "Decay"}, {"Bass Drum", "Attack/drive", "Brightness", "Decay"}, {"Snare", "Tone/noise", "Modes", "Decay"},
        {"Hi-Hat", "Metal/noise", "High-pass", "Decay"}};
    return v;
}
inline int plaitsModel(float v) { return juce::jlimit(0, 23, (int)(v * 23.99f)); }

juce::String formatParam(int machine, int i, float v);   // Defs.cpp
std::vector<std::pair<juce::String, std::vector<int>>> sections(int machine);   // Defs.cpp
juce::String formatMaster(int i, float v);

// ---------------------------------------------------------------- arpeggiator (order matches arp.h)
inline const S &arpModes() { static S s{"Up", "Down", "Up-Down", "Down-Up", "Up+Down", "Converge", "Diverge", "Thumb", "Pinky", "As played", "Random", "Walk", "Chord"}; return s; }
inline const S &arpRates() {
    static S s{"1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/2.", "1/4.", "1/8.", "1/16.", "1/4T", "1/8T", "1/16T", "1/32T",
               "5:4 1/8", "5:4 1/16", "7:4 1/8", "7:4 1/16", "9:8 1/16", "11:8 1/16", "5/8", "5/16", "7/16", "5/32", "7/32",
               "5 / bar", "7 / bar", "9 / bar", "11 / bar", "13 / bar", "phi / beat", "sqrt2 / beat", "pi / bar"};
    return s;
}

} // namespace defs
