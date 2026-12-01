// TinyStudio - "Complex": a Buchla-style complex oscillator voice (4 voices)
//   principal oscillator (sine > triangle > saw) phase-modulated and amplitude-modulated by a
//   modulation oscillator, then a sine wavefolder (the 259 "timbre" idea: soft sine -> harsh),
//   two looping envelopes (281-style). Envelope 1 can loop at AUDIO RATE, locked to the note,
//   so it becomes a second modulator; envelope 2 drives a vactrol-ish low-pass gate.
//
// params: 0 Patch 1 Tune 2 Fine 3 Shape 4 Timbre 5 Symm 6 Ratio 7 FM 8 AM 9 Tone 10 Res 11 Drive
//         24 E1 Rise 25 E1 Fall 26 E1 Curve 27 E1 Loop (off / LFO / audio) 28 E1 Ratio 29 E1>FM
//         30 E1>Timbre 31 E1>Pitch 32 E2 Rise 33 E2 Fall 34 E2 Mode (AD / hold / loop) 35 E2>Timbre
//         36 ModFine 37 Noise 38 Spread 39 VelSens
#pragma once

inline float slopeCurve(float lin, float c) { return std::pow(lin, expo(c, 0.25f, 4.f)); }
static constexpr float kCxRatios[13] = {0.25f, 0.5f, 1.f, 1.5f, 2.f, 2.5f, 3.f, 3.5f, 4.f, 5.f, 6.f, 7.f, 8.f};
static constexpr float kLoopRatios[9] = {0.25f, 0.5f, 1.f, 1.5f, 2.f, 3.f, 4.f, 6.f, 8.f};

// Complex wiring: how much each patch leans on FM / AM / folding / LPG
struct CxWiring { float lpg; };
static constexpr CxWiring kCxWiring[8] = {{.6f}, {1.f}, {0.f}, {.3f}, {1.f}, {.2f}, {0.f}, {.8f}};

class ComplexOsc : public Machine {
    struct V {
        int note = -1; bool active = false, gate = false;
        float vel = 0, gateLeft = -1, pitch = 60;
        float pp = 0, pm = 0, ps = 0;
        Slope e1, e2;
        SVF f;
        float vact = 0, pan = .5f, prev = 0;
        int age = 0;
    };
    static constexpr int NV = 4;
    V v[NV];
    Rng rng{4242};
    int ctr = 0, vc = 0;
    void startNote(int note, float vel, float gate) {
        V *nv = nullptr;
        for (auto &x : v) if (!x.active) { nv = &x; break; }
        if (!nv) { nv = &v[0]; for (auto &x : v) if (x.age > nv->age) nv = &x; }
        if (!nv->active) { nv->f.reset(); nv->pp = 0; nv->pm = 0; nv->vact = 0; }
        nv->note = note; nv->pitch = (float)note; nv->vel = vel; nv->gateLeft = gate; nv->gate = true; nv->active = true; nv->age = 0;
        nv->e1.stage = 1; nv->e2.stage = 1;
        nv->pan = (vc++ & 1) ? .3f : .7f;
    }
public:
    void allOff() override { for (auto &x : v) { x.gate = false; x.gateLeft = -1; } }
    void trigger(const TrigParams &t) override {
        static constexpr int kChords[9][4] = {
            {0, -99, -99, -99}, {0, 4, 7, -99}, {0, 3, 7, -99}, {0, 4, 7, 11}, {0, 3, 7, 10},
            {0, 5, 7, -99}, {0, 7, -99, -99}, {0, 12, -99, -99}, {0, 4, 7, 10}};
        int c = std::clamp(t.chord, 0, 8);
        for (int k = 0; k < 4; ++k) { int iv = kChords[c][k]; if (iv >= -12) startNote(std::clamp(t.note + iv, 0, 127), t.vel, t.gateSamples); }
        for (int k = 1; k < t.nnotes; ++k) if (t.notes[k] >= 0) startNote(std::clamp(t.notes[k], 0, 127), t.vel, t.gateSamples);
    }
    void noteOff(int note) override { for (auto &x : v) if (x.note == note && x.gateLeft < 0) x.gate = false; }

    void render(float *l, float *r, int n, const float *p) override {
        bool any = false;
        for (auto &x : v) any |= x.active;
        if (!any) return;
        const CxWiring &W = kCxWiring[std::clamp((int)(p[0] * 7.99f), 0, 7)];
        const float tune = (p[1] - .5f) * 48.f + (p[2] - .5f);
        const float shape = p[3], timbreBase = p[4], symm = (p[5] - .5f) * 1.2f;
        const float ratio = kCxRatios[std::clamp((int)(p[6] * 12.99f), 0, 12)] * std::pow(2.f, (p[36] - .5f) * 0.1f);
        const float fmBase = p[7] * p[7] * 5.f, am = p[8];
        const float tone = p[9], q = .5f + p[10] * p[10] * 9.f;
        const float drive = p[11], g = 1.f + drive * 5.f, gn = drive > 0.f ? softclip(g) : 1.f;
        const float e1r = expo(p[24], .0006f, 4.f), e1f = expo(p[25], .002f, 8.f), e1c = p[26];
        const int e1loop = p[27] < .33f ? 0 : (p[27] < .66f ? 1 : 2);
        const float e1ratio = kLoopRatios[std::clamp((int)(p[28] * 8.99f), 0, 8)];
        const float e1fm = (p[29] - .5f) * 2.f * 5.f, e1tim = (p[30] - .5f) * 2.f, e1pitch = (p[31] - .5f) * 2.f * 24.f;
        const float e2r = 1.f / (expo(p[32], .0006f, 4.f) * sr), e2f = 1.f / (expo(p[33], .003f, 8.f) * sr);
        const int e2mode = p[34] < .33f ? 0 : (p[34] < .66f ? 1 : 2);
        const float e2tim = (p[35] - .5f) * 2.f, noise = p[37], spread = p[38], velSens = p[39];
        const float skew = e1r / (e1r + e1f);
        const float vacUp = 1.f - std::exp(-1.f / (.004f * sr)), vacDn = 1.f - std::exp(-1.f / (.06f * sr));
        for (int i = 0; i < n; ++i) {
            const bool upd = (ctr++ & 15) == 0;
            float oL = 0, oR = 0;
            for (auto &x : v) {
                if (!x.active) continue;
                ++x.age;
                if (x.gateLeft >= 0.f) { x.gateLeft -= 1.f; if (x.gateLeft < 0.f) x.gate = false; }
                const float semis = x.pitch + tune;
                float f0 = mtof(semis);
                // envelope 1: one-shot, LFO loop, or audio-rate loop locked to the note
                float r1, f1;
                if (e1loop == 2) { const float per = sr / (f0 * e1ratio); r1 = 1.f / std::max(1.f, skew * per); f1 = 1.f / std::max(1.f, (1.f - skew) * per); }
                else { r1 = 1.f / (e1r * sr); f1 = 1.f / (e1f * sr); }
                const float e1 = slopeCurve(x.e1.tick(r1, f1, e1loop > 0, false, e1loop == 2 ? x.active : x.gate), e1c);
                const float e2l = x.e2.tick(e2r, e2f, e2mode == 2, e2mode == 1, x.gate);
                if (x.e2.stage == 0 && !x.gate && x.vact < 1e-4f) { x.active = false; continue; }
                const float e2 = e2l * e2l;
                const float f = mtof(semis + e1pitch * e1);
                const float timbre = clampf(timbreBase + e1tim * e1 + e2tim * e2, 0.f, 1.f);
                const float idx = std::max(0.f, fmBase + e1fm * e1);
                float acc = 0.f;
                for (int os = 0; os < 2; ++os) {   // 2x oversampled core
                    x.pm += f * ratio / (2.f * sr); if (x.pm >= 1.f) x.pm -= 1.f;
                    x.pp += f / (2.f * sr); if (x.pp >= 1.f) x.pp -= 1.f;
                    const float m = fsin2pi(x.pm);
                    float ph = x.pp + idx * .16f * m; ph -= std::floor(ph);
                    const float sn = fsin2pi(ph), tri = 1.f - 4.f * std::fabs(ph - .5f), saw = 2.f * ph - 1.f;
                    float o = shape < .5f ? sn + (tri - sn) * shape * 2.f : tri + (saw - tri) * (shape - .5f) * 2.f;
                    o *= 1.f - am + am * (.5f + .5f * m);
                    if (noise > 0.f) o += rng.next() * noise * .5f;
                    if (timbre > .002f) {   // sine wavefolder: gentle sine at 0, harsh at 1
                        const float y = fsin2pi(.25f * (o * (1.f + timbre * 9.f) + symm));
                        o += (y - o) * std::min(1.f, timbre * 3.f);
                    }
                    acc += o;
                }
                float y = acc * .5f;
                // low-pass gate: envelope 2 opens the filter and the amp together (vactrol lag)
                x.vact += (e2 - x.vact) * (e2 > x.vact ? vacUp : vacDn);
                if (upd) x.f.set(expo(clampf(tone * (1.f - W.lpg + W.lpg * x.vact), 0.f, 1.f), 60.f, 18000.f), q, sr);
                y = x.f.lp(y);
                const float velG = 1.f - velSens + velSens * x.vel;
                y *= (W.lpg > 0.f ? x.vact : e2) * velG;
                const float pan = .5f + (x.pan - .5f) * spread;
                oL += y * (1.f - pan) * 1.4f; oR += y * pan * 1.4f;
            }
            l[i] += softclip(oL * .8f * g) / gn;
            r[i] += softclip(oR * .8f * g) / gn;
        }
    }
};
