// TinyStudio - "Slopes": a voice built only from Serge-style slope generators (4 voices)
//   Slope A loops at the note's pitch and IS the oscillator: skew morphs saw <> triangle <> ramp,
//   curve rounds it (log ~ sine-soft) or sharpens it (exp ~ spiky).
//   Slope B loops at a ratio of the pitch and bends A's speed (audio-rate "time" FM) and skew.
//   Then a Serge-style waveshaper (triangle -> sine -> folds), an edge clipper for harshness,
//   a comb "resonant EQ" tuned to the note, and Slope C as the VCA (AD / hold / loop).
//
// params: 0 Patch 1 Tune 2 Fine 3 Skew 4 Curve 5 Shape 6 Edge 7 B Ratio 8 B>Speed 9 B>Skew 10 Ring 11 Drive
//         24 B Skew 25 B Curve 26 Comb 27 Tone 28 C Rise 29 C Fall 30 C Curve 31 C Mode
//         32 C>Shape 33 C>B 34 C>Tone 35 Glide 36 Noise 37 Sub 38 Spread 39 VelSens
#pragma once

static constexpr float kSlRatios[11] = {0.25f, 0.5f, 1.f, 1.5f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f};
static constexpr float kCombRatios[6] = {0.5f, 1.f, 1.5f, 2.f, 3.f, 4.f};

class Slopes : public Machine {
    struct V {
        int note = -1; bool active = false, gate = false;
        float vel = 0, gateLeft = -1, pitch = 60, target = 60;
        float a = 0, b = 0, ps = 0; int adir = 1, bdir = 1;
        Slope c;
        SVF f;
        std::vector<float> comb; int cw = 0;
        float pan = .5f;
        int age = 0;
    };
    static constexpr int NV = 4;
    V v[NV];
    Rng rng{777};
    int ctr = 0, vc = 0;
    float lastPitch = -1.f;
    // one step of a looping up/down slope: returns 0..1, flips direction at the ends
    static inline float stepSlope(float &pos, int &dir, float inc, float skew) {
        if (dir > 0) { pos += inc / skew; if (pos >= 1.f) { pos = 2.f - pos; dir = -1; } }
        else { pos -= inc / (1.f - skew); if (pos <= 0.f) { pos = -pos; dir = 1; } }
        return clampf(pos, 0.f, 1.f);
    }
    void startNote(int note, float vel, float gate) {
        V *nv = nullptr;
        for (auto &x : v) if (!x.active) { nv = &x; break; }
        if (!nv) { nv = &v[0]; for (auto &x : v) if (x.age > nv->age) nv = &x; }
        if (!nv->active) {
            nv->f.reset(); nv->a = 0; nv->b = 0; nv->adir = nv->bdir = 1;
            nv->pitch = lastPitch < 0 ? (float)note : lastPitch;
            if (nv->comb.empty()) nv->comb.assign(4096, 0.f); else std::fill(nv->comb.begin(), nv->comb.end(), 0.f);
        }
        nv->note = note; nv->target = (float)note; nv->vel = vel; nv->gateLeft = gate; nv->gate = true; nv->active = true; nv->age = 0;
        nv->c.stage = 1;
        nv->pan = (vc++ & 1) ? .3f : .7f;
        lastPitch = (float)note;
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
        const float tune = (p[1] - .5f) * 48.f + (p[2] - .5f);
        const float skewA = p[3], curveA = expo(p[4], .3f, 3.3f);
        const float shape = p[5], edge = p[6];
        const float bRatio = kSlRatios[std::clamp((int)(p[7] * 10.99f), 0, 10)];
        const float bSpeed = p[8] * p[8] * 3.f, bSkewAmt = (p[9] - .5f) * 2.f * .45f;
        const float ring = p[10] * .96f;
        const float drive = p[11], g = 1.f + drive * 5.f, gn = drive > 0.f ? softclip(g) : 1.f;
        const float skewB = clampf(p[24], .02f, .98f), curveB = expo(p[25], .3f, 3.3f);
        const float combR = kCombRatios[std::clamp((int)(p[26] * 5.99f), 0, 5)];
        const float tone = p[27];
        const float cr = 1.f / (expo(p[28], .0006f, 4.f) * sr), cf = 1.f / (expo(p[29], .003f, 8.f) * sr), cc = p[30];
        const int cmode = p[31] < .33f ? 0 : (p[31] < .66f ? 1 : 2);
        const float cShape = (p[32] - .5f) * 2.f, cB = (p[33] - .5f) * 2.f, cTone = (p[34] - .5f) * 2.f;
        const float glideC = p[35] < .01f ? 0.f : decayCoef(expo(p[35], .01f, 1.5f), sr);
        const float noise = p[36], sub = p[37], spread = p[38], velSens = p[39];
        for (int i = 0; i < n; ++i) {
            const bool upd = (ctr++ & 15) == 0;
            float oL = 0, oR = 0;
            for (auto &x : v) {
                if (!x.active) continue;
                ++x.age;
                if (x.gateLeft >= 0.f) { x.gateLeft -= 1.f; if (x.gateLeft < 0.f) x.gate = false; }
                const float ce = slopeCurve(x.c.tick(cr, cf, cmode == 2, cmode == 1, x.gate), cc);
                if (x.c.stage == 0 && !x.gate && x.c.lin <= 0.f) { x.active = false; continue; }
                x.pitch = glideC > 0.f ? x.target + (x.pitch - x.target) * glideC : x.target;
                const float f = mtof(x.pitch + tune);
                const float sh = clampf(shape + cShape * ce, 0.f, 1.f);
                const float depth = std::max(0.f, bSpeed + cB * ce * 2.f);
                float acc = 0.f;
                for (int os = 0; os < 2; ++os) {   // 2x oversampled
                    const float incB = 2.f * f * bRatio / (2.f * sr);   // a full up+down cycle per period
                    const float bl = slopeCurve(stepSlope(x.b, x.bdir, incB, skewB), curveB);
                    const float bb = 2.f * bl - 1.f;
                    const float speed = std::max(.05f, 1.f + depth * bb);
                    const float sk = clampf(skewA + bSkewAmt * bb, .02f, .98f);
                    const float al = slopeCurve(stepSlope(x.a, x.adir, 2.f * f * speed / (2.f * sr), sk), curveA);
                    float o = 2.f * al - 1.f;
                    if (noise > 0.f) o += rng.next() * noise * .4f;
                    // waveshaper: at Shape 0 a triangle becomes a sine; more Shape folds it over and over
                    o = fsin2pi(.25f * o * (1.f + sh * 6.f));
                    // edge: push toward a hard-clipped square for harshness
                    if (edge > 0.f) { const float hc = clampf(o * (1.f + edge * 12.f), -1.f, 1.f); o += (hc - o) * edge; }
                    acc += o;
                }
                float y = acc * .5f;
                if (sub > 0.f) { x.ps += f * .5f / sr; if (x.ps >= 1.f) x.ps -= 1.f; y += (x.ps < .5f ? .6f : -.6f) * sub; }
                // resonant comb tuned to the note
                if (ring > 0.f) {
                    const int N = (int)x.comb.size();
                    float d = clampf(sr / (f * combR), 2.f, (float)N - 2.f);
                    float rp = (float)x.cw - d; if (rp < 0.f) rp += N;
                    const int i0 = (int)rp; const float fr = rp - i0; const int i1 = (i0 + 1) % N;
                    const float dl = x.comb[i0] + (x.comb[i1] - x.comb[i0]) * fr;
                    const float w = y + dl * ring;
                    x.comb[x.cw] = softclip(w);
                    if (++x.cw >= N) x.cw = 0;
                    y = w * (1.f - ring * .5f);
                }
                if (upd) x.f.set(expo(clampf(tone + cTone * ce, 0.f, 1.f), 80.f, 18000.f), .7f, sr);
                y = x.f.lp(y);
                const float velG = 1.f - velSens + velSens * x.vel;
                y *= ce * velG;
                const float pan = .5f + (x.pan - .5f) * spread;
                oL += y * (1.f - pan) * 1.4f; oR += y * pan * 1.4f;
            }
            l[i] += softclip(oL * .8f * g) / gn;
            r[i] += softclip(oR * .8f * g) / gn;
        }
    }
};
