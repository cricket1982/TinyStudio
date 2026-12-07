// TinyStudio - Plaits glue. The only file that sees Plaits / stmlib headers.
// Plaits renders at a fixed 48 kHz in 12-sample blocks; at other device rates the pitch is
// corrected (envelope times then run a few percent off, which is inaudible in practice).
#include "plaitsx.h"
#include "plaits/dsp/voice.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace {

constexpr int kNV = 4;
constexpr int kBS = (int)plaits::kBlockSize;   // 12

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }

struct PV {
    std::unique_ptr<plaits::Voice> v;
    std::unique_ptr<char[]> ram;
    int note = -1;
    bool active = false, gate = false;
    float vel = 1.f, gateLeft = -1.f, pitch = 60.f, target = 60.f, pan = .5f;
    int trigBlocks = 0;      // 0 = low; 3 = one low block (re-arm), then two high blocks
    int age = 0, quiet = 0, sinceTrig = 0;
};

class Plaits : public Machine {
    PV v[kNV];
    int vc = 0;
    float lastPitch = -1.f;
    float buf[2][kBS] = {};
    int pos = kBS;           // read position in buf; kBS = empty
    plaits::Voice::Frame fr[kBS];

    void startNote(int note, float vel, float gate, int nVoices) {
        PV *nv = nullptr;
        for (int i = 0; i < nVoices; ++i) if (!v[i].active) { nv = &v[i]; break; }
        if (!nv) { nv = &v[0]; for (int i = 0; i < nVoices; ++i) if (v[i].age > nv->age) nv = &v[i]; }
        if (!nv->active) nv->pitch = lastPitch < 0 ? (float)note : lastPitch;
        nv->note = note; nv->target = (float)note; nv->vel = vel; nv->gateLeft = gate;
        nv->gate = true; nv->active = true; nv->age = 0; nv->quiet = 0; nv->sinceTrig = 0;
        nv->trigBlocks = 3;
        nv->pan = (vc++ & 1) ? 0.f : 1.f;
        lastPitch = (float)note;
    }

    void renderBlock(const float *p) {
        const int model = std::clamp((int)(p[0] * (kPlaitsModels - .01f)), 0, kPlaitsModels - 1);
        const float tune = (p[1] - .5f) * 48.f + (p[2] - .5f) * 2.f + 12.f * std::log2(48000.f / sr);
        const float vTimbre = (p[27] - .5f) * 2.f, vLevel = p[28];
        const bool gateMode = p[24] >= .5f;
        const float glide = p[25] < .01f ? 1.f : 1.f - std::exp(-1.f / (std::max(.0005f, p[25] * p[25] * 1.5f) * sr / kBS));
        const float auxMix = p[11], width = p[26], spread = p[30];
        const float level = p[31] * 2.f;
        const int nVoices = std::clamp(1 + (int)(p[29] * 3.99f), 1, kNV);

        float out[2][kBS] = {};
        for (int i = 0; i < kNV; ++i) {
            PV &x = v[i];
            if (!x.active) continue;
            if (i >= nVoices) { x.active = false; continue; }
            x.pitch += (x.target - x.pitch) * glide;

            plaits::Patch pa{};
            pa.note = x.pitch + tune;
            pa.harmonics = p[3];
            pa.timbre = clampf(p[4] + vTimbre * (x.vel - .5f), 0.f, 1.f);
            pa.morph = p[5];
            pa.decay = p[6];
            pa.lpg_colour = p[7];
            pa.timbre_modulation_amount = (p[8] - .5f) * 2.f;
            pa.morph_modulation_amount = (p[9] - .5f) * 2.f;
            pa.frequency_modulation_amount = (p[10] - .5f) * 2.f;
            pa.engine = model;
            // Chiptune: when triggered, Plaits uses the TIMBRE attenuverter as its envelope shape
            // (0 = notes ring forever). Drive it from DECAY instead so sequenced notes end.
            if (model == 7) pa.timbre_modulation_amount = .12f + (1.f - p[6]) * .7f;

            plaits::Modulations m{};
            m.trigger_patched = true;
            // TRIG works as a gate (the 6-op FM, string machine and chiptune models hold notes while
            // it's high); one low block first so a retrigger always makes a fresh rising edge
            m.trigger = x.trigBlocks == 3 ? 0.f : ((x.trigBlocks > 0 || x.gate) ? 1.f : 0.f);
            if (x.trigBlocks > 0) --x.trigBlocks;
            m.level_patched = gateMode;
            m.level = x.gate ? 1.f : 0.f;

            x.v->Render(pa, m, fr, kBS);

            const float g = level * (1.f - vLevel + vLevel * x.vel) / 32768.f;
            const float pl = .5f + (x.pan - .5f) * spread;   // voice position
            float peak = 0.f;
            for (int k = 0; k < kBS; ++k) {
                const float o = fr[k].out * g, a = fr[k].aux * g;
                // aux mix fades OUT -> AUX; width pulls OUT to the left and AUX to the right
                const float mono = o * (1.f - auxMix) + a * auxMix;
                const float l = mono * (1.f - width) + o * width;
                const float r = mono * (1.f - width) + a * width;
                out[0][k] += l * std::sqrt(1.f - pl) * 1.414f;
                out[1][k] += r * std::sqrt(pl) * 1.414f;
                peak = std::max(peak, std::fabs(o) + std::fabs(a));
            }
            ++x.age; ++x.sinceTrig;
            if (x.gateLeft >= 0.f) { x.gateLeft -= kBS; if (x.gateLeft <= 0.f) { x.gate = false; x.gateLeft = -1.f; } }
            // retire a voice after ~0.25 s of silence once its gate has closed
            if (!x.gate && x.sinceTrig > 40 && peak < 1e-4f) { if (++x.quiet > (int)(sr * .25f / kBS)) x.active = false; }
            else x.quiet = 0;
        }
        std::copy(out[0], out[0] + kBS, buf[0]);
        std::copy(out[1], out[1] + kBS, buf[1]);
        pos = 0;
    }

public:
    Plaits() {
        for (auto &x : v) {
            x.v.reset(new plaits::Voice());
            x.ram.reset(new char[16384]);
            stmlib::BufferAllocator alloc(x.ram.get(), 16384);
            x.v->Init(&alloc);
        }
    }
    void allOff() override { for (auto &x : v) { x.gate = false; x.gateLeft = -1.f; } }
    void trigger(const TrigParams &t) override {
        static constexpr int kChords[9][4] = {
            {0, -99, -99, -99}, {0, 4, 7, -99}, {0, 3, 7, -99}, {0, 4, 7, 11}, {0, 3, 7, 10},
            {0, 5, 7, -99}, {0, 7, -99, -99}, {0, 12, -99, -99}, {0, 4, 7, 10}};
        const int nVoices = std::clamp(1 + (int)(t.p[29] * 3.99f), 1, kNV);
        const int c = std::clamp(t.chord, 0, 8);
        for (int k = 0; k < 4; ++k) { int iv = kChords[c][k]; if (iv >= -12) startNote(std::clamp(t.note + iv, 0, 127), t.vel, t.gateSamples, nVoices); }
        for (int k = 1; k < t.nnotes; ++k) if (t.notes[k] >= 0) startNote(std::clamp(t.notes[k], 0, 127), t.vel, t.gateSamples, nVoices);
    }
    void noteOff(int note) override { for (auto &x : v) if (x.note == note && x.gateLeft < 0.f) x.gate = false; }

    void render(float *l, float *r, int n, const float *p) override {
        bool any = pos < kBS;
        for (auto &x : v) any |= x.active;
        if (!any) return;
        for (int i = 0; i < n; ++i) {
            if (pos >= kBS) renderBlock(p);
            l[i] += buf[0][pos];
            r[i] += buf[1][pos];
            ++pos;
        }
    }
};

}  // namespace

Machine *makePlaits() { return new Plaits(); }
