// TinyStudio - Serge-style voice
// A small preset-patched slice of a Serge system, 4 voices:
//   NTO-style oscillator (sine > triangle > saw morph) + second oscillator (layer / FM / ring)
//   Wave Multiplier (triangle wavefolder with symmetry)
//   VCFQ (resonant state-variable filter: LP / BP / HP / notch, optional 2-pole cascade)
//   two Dual Universal Slope generators: rise / fall / curve / cycle (cycle = LFO)
//   Slope 2 is the VCA, or a low-pass gate in the LPG patches
// The patch (param 0) picks the wiring; every knob stays live (and p-lockable / modulatable).
//
// params: 0 Patch 1 Tune 2 Fine 3 Shape 4 Fold 5 Symm 6 Cutoff 7 Q 8 Mode 9 Ratio 10 ModAmt 11 Drive
//         24 S1 Rise 25 S1 Fall 26 S1 Curve 27 S1 Cycle 28 S2 Rise 29 S2 Fall 30 S2 Curve 31 S2 Cycle
//         32 S1>Cut 33 S1>Fold 34 S1>Pitch 35 S2 Hold 36 Glide 37 Noise 38 Spread 39 VelSens
#pragma once

struct SergeWiring {
    float lpg, fm, ring, layer, noise, sub, cascade;
};
// Classic, Bongo LPG, Drone, FM Bell, Fold Pluck, Ring Metal, Sub Bass, Noise Perc
static constexpr SergeWiring kSergeWiring[8] = {
    {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f},
    {1.f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f},
    {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f},
    {0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f},
    {.7f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f},
    {0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f},
    {0.f, 0.f, 0.f, 1.f, 0.f, 1.f, 1.f},
    {.5f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f},
};

// Serge DUSG-style slope: rises then falls; Cycle loops it; Hold keeps it up while the gate is held.
struct Slope {
    int stage = 0;        // 0 idle 1 rise 2 fall 3 hold
    float lin = 0.f;      // linear position 0..1
    inline float tick(float riseInc, float fallInc, bool cycle, bool hold, bool gate) {
        switch (stage) {
            case 1: lin += riseInc; if (lin >= 1.f) { lin = 1.f; stage = (hold && gate) ? 3 : 2; } break;
            case 2: lin -= fallInc; if (lin <= 0.f) { lin = 0.f; stage = (cycle && gate) ? 1 : 0; } break;
            case 3: if (!(hold && gate)) stage = 2; break;
            default: if (cycle && gate) stage = 1; break;
        }
        return lin;
    }
};

class Serge : public Machine {
    struct V {
        int note = -1; bool active = false, gate = false;
        float vel = 0, gateLeft = -1, pitch = 60, target = 60;
        float ph1 = 0, ph2 = 0, ph3 = 0;
        Slope s1, s2;
        SVF f1, f2;
        float pan = 0.5f;
        int age = 0;
    };
    static constexpr int NV = 4;
    V v[NV];
    Rng rng{909};
    int ctr = 0, voiceCounter = 0;

    static inline float fold(float x) {          // triangle wave multiplier
        float t = x * 0.25f + 0.25f;
        t -= std::floor(t);
        return 1.f - 4.f * std::fabs(t - 0.5f);
    }
    static inline float curve(float lin, float c) {  // c 0..1: log .. linear .. exponential
        float e = expo(c, 0.25f, 4.f);
        return std::pow(lin, e);
    }
    static constexpr float kRatios[9] = {0.5f, 1.f, 1.5f, 2.f, 3.f, 3.5f, 4.f, 5.f, 7.f};

    void startNote(int note, float vel, float gate) {
        V *nv = nullptr;
        for (auto &x : v) if (!x.active) { nv = &x; break; }
        if (!nv) { nv = &v[0]; for (auto &x : v) if (x.age > nv->age) nv = &x; }
        const bool wasActive = nv->active;
        nv->note = note; nv->vel = vel; nv->gateLeft = gate; nv->gate = true; nv->active = true; nv->age = 0;
        nv->target = (float)note;
        if (!wasActive) { nv->pitch = lastPitch < 0 ? (float)note : lastPitch; nv->f1.reset(); nv->f2.reset(); nv->ph1 = 0; nv->ph2 = 0.25f; }
        nv->s1.stage = 1; nv->s2.stage = 1;        // Serge slopes restart from where they are
        nv->pan = (voiceCounter++ & 1) ? 0.25f : 0.75f;
        lastPitch = (float)note;
    }
    float lastPitch = -1.f;
public:
    void allOff() override { for (auto &x : v) { x.gate = false; x.gateLeft = -1; } }
    void trigger(const TrigParams &t) override {
        static constexpr int kChords[9][4] = {
            {0, -99, -99, -99}, {0, 4, 7, -99}, {0, 3, 7, -99}, {0, 4, 7, 11}, {0, 3, 7, 10},
            {0, 5, 7, -99}, {0, 7, -99, -99}, {0, 12, -99, -99}, {0, 4, 7, 10}};
        int c = std::clamp(t.chord, 0, 8);
        for (int k = 0; k < 4; ++k) {
            int iv = kChords[c][k];
            if (iv < -12) continue;
            startNote(std::clamp(t.note + iv, 0, 127), t.vel, t.gateSamples);
        }
        for (int k = 1; k < t.nnotes; ++k) if (t.notes[k] >= 0) startNote(std::clamp(t.notes[k], 0, 127), t.vel, t.gateSamples);
    }
    void noteOff(int note) override {
        for (auto &x : v) if (x.note == note && x.gateLeft < 0) x.gate = false;
    }
    void render(float *l, float *r, int n, const float *p) override {
        bool any = false;
        for (auto &x : v) any |= x.active;
        if (!any) return;
        const SergeWiring &W = kSergeWiring[std::clamp((int)(p[0] * 7.99f), 0, 7)];
        const float tune = (p[1] - 0.5f) * 48.f + (p[2] - 0.5f) * 1.f;
        const float shape = p[3];
        const float foldBase = p[4], symm = (p[5] - 0.5f) * 2.f;
        const float cutBase = p[6], q = 0.5f + p[7] * p[7] * 18.f;
        const int mode = std::clamp((int)(p[8] * 3.99f), 0, 3);
        const float ratio = kRatios[std::clamp((int)(p[9] * 8.99f), 0, 8)];
        const float modAmt = p[10];
        const float drive = p[11], g = 1.f + drive * 6.f, gn = drive > 0.f ? softclip(g) : 1.f;
        const float r1 = 1.f / (expo(p[24], 0.0008f, 4.f) * sr), f1 = 1.f / (expo(p[25], 0.003f, 8.f) * sr);
        const float r2 = 1.f / (expo(p[28], 0.0008f, 4.f) * sr), f2 = 1.f / (expo(p[29], 0.003f, 8.f) * sr);
        const float c1 = p[26], c2 = p[30];
        const bool cyc1 = p[27] > 0.5f, cyc2 = p[31] > 0.5f, hold2 = p[35] > 0.5f;
        const float s1Cut = (p[32] - 0.5f) * 2.f, s1Fold = (p[33] - 0.5f) * 2.f, s1Pitch = (p[34] - 0.5f) * 2.f * 24.f;
        const float glideC = p[36] < 0.01f ? 0.f : decayCoef(expo(p[36], 0.01f, 1.5f), sr);
        const float noiseAmt = clampf(W.noise + p[37], 0.f, 1.f);
        const float spread = p[38], velSens = p[39];
        for (int i = 0; i < n; ++i) {
            const bool upd = (ctr++ & 15) == 0;
            float oL = 0.f, oR = 0.f;
            for (auto &x : v) {
                if (!x.active) continue;
                ++x.age;
                if (x.gateLeft >= 0.f) { x.gateLeft -= 1.f; if (x.gateLeft < 0.f) x.gate = false; }
                const float e1 = curve(x.s1.tick(r1, f1, cyc1, false, x.gate), c1);
                const float e2 = curve(x.s2.tick(r2, f2, cyc2, hold2, x.gate), c2);
                if (x.s2.stage == 0 && !x.gate && x.s2.lin <= 0.f) { x.active = false; continue; }
                // pitch with Serge-style slew (glide)
                x.pitch = glideC > 0.f ? x.target + (x.pitch - x.target) * glideC : x.target;
                const float semis = x.pitch + tune + s1Pitch * e1;
                const float fr = mtof(semis);
                const float dt1 = fr / sr, dt2 = fr * ratio / sr;
                // second oscillator (sine)
                x.ph2 += dt2; if (x.ph2 >= 1.f) x.ph2 -= 1.f;
                const float m = fsin2pi(x.ph2);
                // NTO core with phase modulation from the second oscillator
                x.ph1 += dt1; if (x.ph1 >= 1.f) x.ph1 -= 1.f;
                float ph = x.ph1 + W.fm * modAmt * modAmt * 1.5f * (1.f + e1 * 0.8f) * m;
                ph -= std::floor(ph);
                const float sn = fsin2pi(ph);
                const float tri = 1.f - 4.f * std::fabs(ph - 0.5f);
                const float saw = 2.f * ph - 1.f - (W.fm > 0.f ? 0.f : polyblep(ph, dt1));
                float o = shape < 0.5f ? sn + (tri - sn) * (shape * 2.f) : tri + (saw - tri) * ((shape - 0.5f) * 2.f);
                // layer: detuned second NTO saw at the ratio
                if (W.layer > 0.f) { float s2 = 2.f * x.ph2 - 1.f - polyblep(x.ph2, dt2); o += s2 * W.layer * modAmt * 0.8f; }
                if (W.ring > 0.f) o = o * (1.f - W.ring * modAmt) + o * m * W.ring * modAmt;
                if (W.sub > 0.f) { x.ph3 += dt1 * 0.5f; if (x.ph3 >= 1.f) x.ph3 -= 1.f; o += (x.ph3 < 0.5f ? 0.7f : -0.7f) * W.sub; }
                if (noiseAmt > 0.f) o = o * (1.f - noiseAmt) + rng.next() * noiseAmt * 1.2f;
                // wave multiplier
                const float fa = clampf(foldBase + s1Fold * e1, 0.f, 1.f);
                if (fa > 0.001f) o = o + (fold(o * (1.f + fa * 7.f) + symm) - o) * std::min(1.f, fa * 4.f);
                // VCFQ
                float cn = clampf(cutBase + s1Cut * e1, 0.f, 1.f);
                if (W.lpg > 0.f) cn = cn * (1.f - W.lpg) + W.lpg * cn * (0.15f + 0.85f * e2);
                if (upd) {
                    float fc = expo(cn, 30.f, 16000.f) * std::pow(2.f, (x.pitch - 60.f) / 24.f);  // half key tracking
                    x.f1.set(fc, q, sr); x.f2.set(fc, 0.6f, sr);
                }
                float lp, bp, hp;
                x.f1.proc(o * 0.5f, lp, bp, hp);
                float y = mode == 0 ? lp : mode == 1 ? bp * 1.4f : mode == 2 ? hp : (lp + hp);
                if (W.cascade > 0.f && mode == 0) y = x.f2.lp(y);
                // VCA / LPG
                const float velG = 1.f - velSens + velSens * x.vel;
                const float amp = (W.lpg > 0.f ? e2 * e2 * W.lpg + e2 * (1.f - W.lpg) : e2) * velG;
                y *= amp;
                const float pan = 0.5f + (x.pan - 0.5f) * spread;
                oL += y * (1.f - pan) * 1.4f; oR += y * pan * 1.4f;
            }
            l[i] += softclip(oL * 0.7f * g) / gn;
            r[i] += softclip(oR * 0.7f * g) / gn;
        }
    }
};
constexpr float Serge::kRatios[9];
