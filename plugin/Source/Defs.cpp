// TinyStudio plugin - value formatting, presets and knob sections (port of Model.kt)
#include "Defs.h"
#include <array>
#include <regex>

namespace defs {

static juce::String waveName(float v) {
    static const char *n[4] = {"Saw", "Sq", "Tri", "Sin"};
    float seg = v * 3.f; int i = juce::jlimit(0, 3, (int)seg); float f = seg - (float)i;
    if (f < .08f || i == 3) return n[i];
    if (f > .92f) return n[i + 1];
    return juce::String(n[i]) + ">" + n[i + 1];
}

static juce::String formatSerge(int i, float v) {
    static const S modes{"LP", "BP", "HP", "Notch"}, ratios{"0.5", "1", "1.5", "2", "3", "3.5", "4", "5", "7"};
    switch (i) {
        case 0: return sergePatchNames()[(size_t)sergePatch(v)];
        case 1: return semis(v);
        case 2: return cents(v);
        case 3: return v < .15f ? "Sine" : v < .4f ? "Sin>Tri" : v < .6f ? "Tri" : v < .85f ? "Tri>Saw" : "Saw";
        case 5: case 32: case 33: case 34: return bip(v);
        case 8: return modes[(size_t)juce::jlimit(0, 3, (int)(v * 3.99f))];
        case 9: return ratios[(size_t)juce::jlimit(0, 8, (int)(v * 8.99f))];
        case 24: case 28: return slopeMs(v, 0.0008, 4.0);
        case 25: case 29: return slopeMs(v, 0.003, 8.0);
        case 26: case 30: return curveName(v);
        case 27: case 31: case 35: return v > .5f ? "On" : "Off";
        case 36: return v < .01f ? juce::String("Off") : pct(v);
        default: return pct(v);
    }
}

static juce::String formatComplex(int i, float v) {
    static const S cxRatios{"0.25", "0.5", "1", "1.5", "2", "2.5", "3", "3.5", "4", "5", "6", "7", "8"}, loopRatios{"0.25", "0.5", "1", "1.5", "2", "3", "4", "6", "8"};
    switch (i) {
        case 0: return complexPatchNames()[(size_t)sergePatch(v)];
        case 1: return semis(v);
        case 2: return cents(v);
        case 3: return v < .15f ? "Sine" : v < .4f ? "Sin>Tri" : v < .6f ? "Tri" : v < .85f ? "Tri>Saw" : "Saw";
        case 6: return cxRatios[(size_t)juce::jlimit(0, 12, (int)(v * 12.99f))];
        case 24: case 32: return slopeMs(v, 0.0006, 4.0);
        case 25: case 33: return slopeMs(v, 0.002, 8.0);
        case 26: return curveName(v);
        case 27: return three(v, "Off", "LFO", "Audio");
        case 28: return "x" + loopRatios[(size_t)juce::jlimit(0, 8, (int)(v * 8.99f))];
        case 34: return three(v, "AD", "Hold", "Loop");
        case 5: case 29: case 30: case 31: case 35: case 36: return bip(v);
        default: return pct(v);
    }
}

static juce::String formatSlopes(int i, float v) {
    static const S slRatios{"0.25", "0.5", "1", "1.5", "2", "3", "4", "5", "6", "7", "8"}, combRatios{"0.5", "1", "1.5", "2", "3", "4"};
    switch (i) {
        case 0: return slopesPatchNames()[(size_t)sergePatch(v)];
        case 1: return semis(v);
        case 2: return cents(v);
        case 3: case 24: return v < .1f ? juce::String("Ramp") : v > .9f ? juce::String("Saw") : (v >= .45f && v <= .55f) ? juce::String("Tri") : pct(v) + "%";
        case 4: case 25: case 30: return curveName(v);
        case 7: return "x" + slRatios[(size_t)juce::jlimit(0, 10, (int)(v * 10.99f))];
        case 26: return "x" + combRatios[(size_t)juce::jlimit(0, 5, (int)(v * 5.99f))];
        case 28: return slopeMs(v, 0.0006, 4.0);
        case 29: return slopeMs(v, 0.003, 8.0);
        case 31: return three(v, "AD", "Hold", "Loop");
        case 35: return v < .01f ? juce::String("Off") : pct(v);
        case 9: case 32: case 33: case 34: return bip(v);
        default: return pct(v);
    }
}

static juce::String formatPlaits(int i, float v) {
    switch (i) {
        case 0: return plaitsModels()[(size_t)plaitsModel(v)][0];
        case 1: return semis(v);
        case 2: return cents(v, 200);
        case 8: case 9: case 10: case 27: return bip(v);
        case 11: return v < .02f ? juce::String("OUT") : v > .98f ? juce::String("AUX") : pct(v) + "%";
        case 24: return v < .5f ? "Ping" : "Gate";
        case 25: return v < .01f ? juce::String("Off") : pct(v);
        case 29: return juce::String(1 + juce::jlimit(0, 3, (int)(v * 3.99f)));
        default: return pct(v);
    }
}

juce::String formatParam(int machine, int i, float v) {
    static const S fm4Algos{"1 Stack", "2 Y-branch", "3 Dual mod", "4 Two stacks", "5 One>three", "6 Pair+2", "7 Stack+1", "8 Additive"};
    static const S fm4Ratios{"0.5", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "14", "16"};
    static const S filt4{"LP12", "LP24", "BP", "HP"};
    const juce::String name = paramName(machine, i);
    const bool smp = machine == 9 || machine == 20;
    if (i >= 52 && i <= 59) return bip(v);
    if (i == 48) return juce::String(juce::roundToInt(0.5 * std::pow(8000.0, (double)v))) + "ms";
    if (i == 49) return juce::String(juce::roundToInt(10.0 * std::pow(800.0, (double)v))) + "ms";
    if (i == 50) return juce::String(0.05 * std::pow(600.0, (double)v), 2) + "Hz";
    if (i == 51) return trackLfoShapes()[(size_t)juce::jlimit(0, 4, (int)(v * 4.99f))];
    if (i == 12 || i == 14 || i == 15) return pct(v);
    if (i == 13) { int p = juce::roundToInt((v - .5f) * 200); return p == 0 ? juce::String("C") : p < 0 ? "L" + juce::String(-p) : "R" + juce::String(p); }
    if (machine == SERGE) return formatSerge(i, v);
    if (machine == COMPLEX) return formatComplex(i, v);
    if (machine == SLOPES) return formatSlopes(i, v);
    if (machine == PLAITS) return formatPlaits(i, v);
    if (smp && i == 0) return semis(v);
    if (smp && (i == 4 || i == 8 || i == 10)) return v > .5f ? "On" : "Off";
    if (smp && i == 11) return juce::String(juce::roundToInt(5.0 * std::pow(200.0, (double)v))) + "ms";
    if (smp && i == 5) { int p = juce::roundToInt((v - .5f) * 200); return p == 0 ? juce::String("Off") : p < 0 ? "LP" + juce::String(-p) : "HP" + juce::String(p); }
    if (smp && i == 3) return v >= .99f ? juce::String("Hold") : pct(v);
    if (name == "Ratio" && machine == 4) return juce::String(.5f + v * 7.5f, 2);
    if (machine == 22 && i == 0) return fm4Algos[(size_t)juce::jlimit(0, 7, (int)(v * 7.99f))];
    if (machine == 22 && i >= 2 && i <= 9 && i % 2 == 0) return fm4Ratios[(size_t)juce::jlimit(0, 14, (int)(v * 14.99f))];
    if (machine == 22 && i == 36) return v >= .99f ? juce::String("Off") : pct(v);
    if (machine == 23 && (i == 0 || i == 1)) return waveName(v);
    if (machine == 23 && i == 2) return semis(v);
    if (machine == 23 && i == 3) return cents(v);
    if (machine == 23 && i == 9) return bip(v);
    if (machine == 23 && i == 32) return filt4[(size_t)juce::jlimit(0, 3, (int)(v * 3.99f))];
    if (machine == 23 && i == 35) return v > .5f ? "On" : "Off";
    if (machine == 23 && i == 36) return juce::String(1 + juce::jlimit(0, 2, (int)(v * 2.99f))) + "x";
    if (machine == 24 && i == 0) return wtNames()[(size_t)juce::jlimit(0, 31, (int)(v * 31.99f))];
    if (machine == 24 && i == 1) return juce::String(1.f + v * 15.f, 1);
    if (machine == 24 && (i == 2 || i == 10)) return bip(v);
    if (machine == 24 && i == 6) return juce::String(1 + juce::jlimit(0, 3, (int)(v * 3.99f))) + "x";
    if (machine == 24 && i == 36) return filt4[(size_t)juce::jlimit(0, 3, (int)(v * 3.99f))];
    if (machine == 11 && i == 4) return semis(v);
    if (machine == 11 && i == 8) { int p = juce::roundToInt((v - .5f) * 200); return p == 0 ? juce::String("Stop") : p < 0 ? "<" + juce::String(p) : ">" + juce::String(p); }
    if ((machine == 12 || machine == 17) && i == 0) return fmRatios()[(size_t)juce::jlimit(0, 11, (int)(v * 11.99f))];
    if (machine == 18 && i == 0) { static const S w{"Saw", "Square", "Reso"}; return w[(size_t)juce::jlimit(0, 2, (int)(v * 2.99f))]; }
    if (machine == 14 && i == 5) return v > .5f ? "On" : "Off";
    if (machine == 14 && i == 2) { float o = (v - .5f) * 8.f; return (o >= 0 ? "+" : "") + juce::String(o, 1); }
    if ((machine == 16 || machine == 19 || machine == 21) && i == 0) return vowelName(v);
    if ((machine == 19 && i == 1) || (machine == 16 && i == 5)) return bip(v);
    return pct(v);
}

juce::String formatMaster(int i, float v) {
    switch (i) {
        case 0: return pick(echoDivs(), v);
        case 1: return juce::String(juce::roundToInt(v * 110)) + "%";
        case 13: return pick(echoModels(), v);
        case 32: return v < .03f ? juce::String("Mono") : v > .97f ? juce::String("Ping-pong") : pct(v) + "%";
        case 9: return pct(v) + "%";
        case 10: return juce::String(juce::roundToInt(30.0 * std::pow(800.0 / 30.0, (double)v))) + "ms";
        case 11: { int k = juce::roundToInt(v * 8.f); return k == 0 ? juce::String("Self") : "T" + juce::String(k); }
        case 12: return v <= 0.001f ? juce::String("Off") : pct(v) + "%";
        default: return pct(v);
    }
}

std::vector<std::pair<juce::String, std::vector<int>>> sections(int machine) {
    using V = std::vector<std::pair<juce::String, std::vector<int>>>;
    if (machine == COMPLEX) return V{{"Oscillators", {1, 2, 3, 6, 36, 37}}, {"Modulation", {7, 8}}, {"Timbre (folder)", {4, 5}}, {"Low-pass gate", {9, 10, 11}},
        {"Envelope 1 / loops", {24, 25, 26, 27, 28}}, {"E1 routes", {29, 30, 31}}, {"Envelope 2 / LPG", {32, 33, 34, 35}}, {"Voice", {38, 39}}};
    if (machine == SLOPES) return V{{"Slope A / oscillator", {1, 2, 3, 4}}, {"Slope B / modulator", {7, 8, 9, 24, 25}}, {"Waveshaper", {5, 6, 11}},
        {"Resonant comb", {10, 26, 27}}, {"Slope C / VCA", {28, 29, 30, 31}}, {"C routes", {32, 33, 34}}, {"Voice", {35, 36, 37, 38, 39}}};
    if (machine == PLAITS) return V{{"Macro oscillator", {1, 2, 3, 4, 5}}, {"Low-pass gate", {24, 6, 7}}, {"Envelope > (attenuverters)", {8, 9, 10}},
        {"Output", {11, 26, 31}}, {"Voice", {25, 27, 28, 29, 30}}};
    if (machine == SERGE) return V{{"Oscillators", {1, 2, 3, 9, 10, 37}}, {"Wave multiplier", {4, 5, 33}}, {"VCFQ filter", {6, 7, 8, 32}},
        {"Slope 1", {24, 25, 26, 27, 34}}, {"Slope 2 / VCA", {28, 29, 30, 31, 35}}, {"Voice", {36, 38, 39, 11}}};
    const auto &m = machines()[(size_t)juce::jlimit(0, machineCount() - 1, machine)];
    std::vector<int> all;
    for (int i = 0; i < (int)m.params.size(); ++i) all.push_back(i);
    for (int i = 0; i < (int)m.params2.size(); ++i) all.push_back(24 + i);
    const std::regex env("(atk|attack|dec|decay|sus|sustain|rel|release|swptime|nzdecay|idxdec|dcw dec|fenvdec|gate|choke)", std::regex::icase);
    const std::regex filt("(cutoff|reso|filt|keytrk|fenv|^q$|lpg|tone|damp|bright|filter|vel>filt|dcw$|dcw env)", std::regex::icase);
    const std::regex chr("(drive|gain|vibrato|unison|velsens|vel>amp|glide|spread|width)", std::regex::icase);
    std::vector<int> envL, filtL, chrL, src;
    for (int i : all) {
        const std::string n = paramName(machine, i).toStdString();
        if (n.empty()) continue;
        const juce::String jn(n);
        if ((std::regex_search(n, env) && !jn.contains("Env")) || jn.endsWith("Dec") || jn.endsWith("Sus")) envL.push_back(i);
        else if (std::regex_search(n, filt)) filtL.push_back(i);
        else if (std::regex_search(n, chr)) chrL.push_back(i);
        else src.push_back(i);
    }
    V out;
    const char *srcTitle = m.kind == Kind::DRUM ? "Body" : m.kind == Kind::SLICER ? "Sample" : m.kind == Kind::GRAIN ? "Grains" : "Oscillators";
    if (!src.empty()) out.push_back({srcTitle, src});
    if (!filtL.empty()) out.push_back({"Filter / tone", filtL});
    if (!envL.empty()) out.push_back({"Envelopes", envL});
    if (!chrL.empty()) out.push_back({"Character", chrL});
    return out;
}

// ---------------------------------------------------------------- presets for the patch engines
static float cr(int k) { return (k + .5f) / 13.f; }
static float lr(int k) { return (k + .5f) / 9.f; }
static float slr(int k) { return (k + .5f) / 11.f; }
static float cbr(int k) { return (k + .5f) / 6.f; }

static Preset cx(float shape, float timbre, float symm, int ratio, float fm, float am, float tone, float res, float drive,
                 std::array<float, 7> e1, int e1ratio, std::array<float, 4> e2, float spread = .5f, float fine = .5f) {
    return Preset{{1, .5f}, {2, .5f}, {3, shape}, {4, timbre}, {5, symm}, {6, cr(ratio)}, {7, fm}, {8, am}, {9, tone}, {10, res}, {11, drive},
        {24, e1[0]}, {25, e1[1]}, {26, e1[2]}, {27, e1[3]}, {28, lr(e1ratio)}, {29, e1[4]}, {30, e1[5]}, {31, e1[6]},
        {32, e2[0]}, {33, e2[1]}, {34, e2[2]}, {35, e2[3]}, {36, fine}, {37, 0.f}, {38, spread}, {39, .5f}};
}
static Preset sl(float skew, float curve, float shape, float edge, int bRatio, float bSpeed, float bSkew, float ring, float drive,
                 int comb, float tone, std::array<float, 4> c, std::array<float, 3> cmod, float glide = 0, float sub = 0, float spread = .5f, float vel = .5f) {
    return Preset{{1, .5f}, {2, .5f}, {3, skew}, {4, curve}, {5, shape}, {6, edge}, {7, slr(bRatio)}, {8, bSpeed}, {9, bSkew}, {10, ring}, {11, drive},
        {24, .5f}, {25, .5f}, {26, cbr(comb)}, {27, tone}, {28, c[0]}, {29, c[1]}, {30, c[2]}, {31, c[3]},
        {32, cmod[0]}, {33, cmod[1]}, {34, cmod[2]}, {35, glide}, {36, 0.f}, {37, sub}, {38, spread}, {39, vel}};
}

const std::vector<Preset> &presets(int m) {
    static const std::vector<Preset> serge = {
        {{1, .5f}, {3, .7f}, {4, .35f}, {5, .5f}, {6, .55f}, {7, .3f}, {8, 0}, {9, .15f}, {10, .4f}, {11, .1f}, {24, .05f}, {25, .45f}, {26, .5f}, {27, 0}, {28, .05f}, {29, .5f}, {30, .5f}, {31, 0}, {32, .75f}, {33, .65f}, {34, .5f}, {35, 1}, {36, 0}, {37, 0}, {38, .5f}, {39, .5f}},
        {{1, .5f}, {3, .1f}, {4, .2f}, {5, .5f}, {6, .7f}, {7, .55f}, {8, 0}, {9, .4f}, {10, .35f}, {11, .25f}, {24, .02f}, {25, .3f}, {26, .3f}, {27, 0}, {28, .01f}, {29, .38f}, {30, .3f}, {31, 0}, {32, .6f}, {33, .5f}, {34, .5f}, {35, 0}, {36, 0}, {37, 0}, {38, .4f}, {39, .8f}},
        {{1, .5f}, {3, .5f}, {4, .45f}, {5, .6f}, {6, .45f}, {7, .45f}, {8, 0}, {9, .1f}, {10, .55f}, {11, .2f}, {24, .75f}, {25, .8f}, {26, .5f}, {27, 1}, {28, .7f}, {29, .75f}, {30, .5f}, {31, 0}, {32, .65f}, {33, .8f}, {34, .5f}, {35, 1}, {36, .3f}, {37, 0}, {38, .8f}, {39, .2f}},
        {{1, .5f}, {3, 0}, {4, .05f}, {5, .5f}, {6, .9f}, {7, .1f}, {8, 0}, {9, .55f}, {10, .55f}, {11, 0}, {24, .02f}, {25, .55f}, {26, .3f}, {27, 0}, {28, .02f}, {29, .7f}, {30, .3f}, {31, 0}, {32, .5f}, {33, .5f}, {34, .5f}, {35, 0}, {36, 0}, {37, 0}, {38, .6f}, {39, .6f}},
        {{1, .5f}, {3, .4f}, {4, .25f}, {5, .55f}, {6, .65f}, {7, .3f}, {8, 0}, {9, .3f}, {10, .2f}, {11, .2f}, {24, .01f}, {25, .3f}, {26, .25f}, {27, 0}, {28, .01f}, {29, .45f}, {30, .35f}, {31, 0}, {32, .6f}, {33, .95f}, {34, .5f}, {35, 0}, {36, 0}, {37, 0}, {38, .5f}, {39, .7f}},
        {{1, .5f}, {3, .6f}, {4, .15f}, {5, .5f}, {6, .5f}, {7, .5f}, {8, 1.f / 3.f + .05f}, {9, .85f}, {10, .8f}, {11, .15f}, {24, .02f}, {25, .5f}, {26, .5f}, {27, 0}, {28, .02f}, {29, .55f}, {30, .4f}, {31, 0}, {32, .7f}, {33, .5f}, {34, .5f}, {35, 0}, {36, 0}, {37, 0}, {38, .5f}, {39, .5f}},
        {{1, .5f}, {3, .9f}, {4, .1f}, {5, .5f}, {6, .3f}, {7, .35f}, {8, 0}, {9, .1f}, {10, .3f}, {11, .35f}, {24, .01f}, {25, .35f}, {26, .3f}, {27, 0}, {28, .02f}, {29, .45f}, {30, .5f}, {31, 0}, {32, .8f}, {33, .55f}, {34, .5f}, {35, 1}, {36, .15f}, {37, 0}, {38, .2f}, {39, .5f}},
        {{1, .5f}, {3, .5f}, {4, 0}, {5, .5f}, {6, .6f}, {7, .75f}, {8, 1.f / 3.f + .05f}, {9, .15f}, {10, 0}, {11, .3f}, {24, .01f}, {25, .25f}, {26, .2f}, {27, 0}, {28, .01f}, {29, .3f}, {30, .25f}, {31, 0}, {32, .8f}, {33, .5f}, {34, .5f}, {35, 0}, {36, 0}, {37, .9f}, {38, .5f}, {39, .7f}},
    };
    static const std::vector<Preset> complex = {
        cx(0, .05f, .5f, 2, .05f, 0, .7f, .1f, 0, {.2f, .5f, .5f, 0, .6f, .7f, .5f}, 2, {.05f, .5f, .5f, .5f}),
        cx(0, .15f, .5f, 5, .35f, 0, .75f, .3f, 0, {.02f, .25f, .4f, 0, .8f, .7f, .5f}, 2, {.01f, .3f, 0, .6f}),
        cx(.3f, .6f, .65f, 3, .4f, .2f, .8f, .2f, .3f, {.7f, .75f, .5f, .5f, .75f, .85f, .5f}, 2, {.4f, .7f, .5f, .5f}),
        cx(0, 0, .5f, 7, .55f, 0, .9f, 0, 0, {.01f, .55f, .3f, 0, .9f, .5f, .5f}, 2, {.01f, .7f, 0, .5f}),
        cx(0, .3f, .5f, 2, .2f, 0, .8f, .25f, 0, {.3f, .5f, .5f, 1, .5f, .9f, .5f}, 3, {.02f, .5f, .5f, .6f}),
        cx(.6f, .45f, .6f, 1, .5f, .3f, .6f, .45f, .4f, {.3f, .5f, .5f, 1, .75f, .7f, .5f}, 1, {.02f, .45f, .5f, .5f}),
        cx(0, 0, .5f, 4, .15f, 0, .6f, .1f, 0, {.8f, .8f, .5f, .5f, .65f, .5f, .5f}, 2, {.6f, .7f, .5f, .65f}, .8f, .55f),
        cx(.2f, .35f, .5f, 9, .4f, 0, .85f, .5f, 0, {.01f, .15f, .2f, 0, 1, .8f, .75f}, 2, {.01f, .25f, 0, .5f}),
    };
    static const std::vector<Preset> slopes = {
        sl(.5f, .5f, 0, 0, 2, 0, .5f, 0, 0, 1, .8f, {.03f, .5f, .5f, .5f}, {.5f, .5f, .5f}),
        sl(.15f, .6f, .2f, .1f, 2, .1f, .6f, 0, .2f, 1, .75f, {.02f, .5f, .5f, .5f}, {.7f, .5f, .6f}, .2f),
        sl(.5f, .5f, .15f, 0, 4, .55f, .5f, 0, 0, 1, .85f, {.02f, .55f, .5f, .5f}, {.6f, .8f, .6f}),
        sl(.5f, .5f, .55f, 0, 2, .1f, .5f, 0, .15f, 1, .8f, {.05f, .5f, .5f, .5f}, {.8f, .5f, .55f}),
        sl(.3f, .7f, .2f, 0, 5, .2f, .5f, .75f, 0, 1, .7f, {.01f, .6f, .3f, 0}, {.7f, .7f, .7f}, 0, 0, .5f, .7f),
        sl(.08f, .7f, .7f, .6f, 3, .4f, .7f, .2f, .5f, 1, .9f, {.01f, .45f, .5f, .5f}, {.6f, .6f, .5f}),
        sl(.5f, .5f, .1f, 0, 0, .25f, .5f, 0, 0, 1, .6f, {.7f, .75f, .5f, 1}, {.8f, .7f, .7f}, 0, 0, .8f),
        sl(.2f, .6f, .35f, .3f, 1, .35f, .5f, .1f, .4f, 1, .55f, {.01f, .4f, .5f, .5f}, {.65f, .5f, .65f}, 0, .6f),
    };
    return m == COMPLEX ? complex : (m == SLOPES ? slopes : serge);
}

} // namespace defs
