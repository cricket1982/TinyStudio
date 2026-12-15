// TinyStudio - deeper effects: multi-type distortion, character (dub / tape / space / BBD) echo,
// spring reverb and a multimode filter. Used by the insert slots (inserts.h) and, for the echo,
// by the master send delay. Controls are 0..1; c[0..5] map to an insert slot's six knobs.
#pragma once
#include "dsp.h"
#include <vector>
#include <cstring>

namespace fx {

inline float ftanh(float x) { return softclip(x); }

// RBJ biquad, transposed direct form II
struct BQ {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void setLP(float fc, float q, float sr) {
        float w = kTwoPi * clampf(fc, 10.f, sr * .49f) / sr, cw = std::cos(w), al = std::sin(w) / (2.f * q), a0 = 1.f + al;
        b0 = (1.f - cw) * .5f / a0; b1 = (1.f - cw) / a0; b2 = b0; a1 = -2.f * cw / a0; a2 = (1.f - al) / a0;
    }
    inline float tick(float x) { float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
};

// 2x oversampler: 4th-order Butterworth low-pass on the way up and the way down
struct Over2 {
    BQ up[2], dn[2];
    void prepare(float sr) {
        const float fs2 = sr * 2.f, fc = sr * .45f;
        up[0].setLP(fc, .5412f, fs2); up[1].setLP(fc, 1.3066f, fs2);
        dn[0] = up[0]; dn[1] = up[1];
    }
    template <class F> inline float run(float x, F f) {
        float a = up[1].tick(up[0].tick(x * 2.f)), b = up[1].tick(up[0].tick(0.f));
        dn[1].tick(dn[0].tick(f(a)));
        return dn[1].tick(dn[0].tick(f(b)));
    }
    void reset() { for (auto &q : up) q.reset(); for (auto &q : dn) q.reset(); }
};

// ============================================================== Distortion
// c0 type  c1 drive  c2 tone  c3 bias / character  c4 tight (pre low-cut)  c5 output
struct Distortion {
    enum { SOFT, TUBE, OVERDRIVE, DIST, FUZZ, RECTIFY, FOLD, HARMONIC, TRANSFORMER, DESTROY, COUNT };
    float sr = 48000.f;
    int type = 0; float g = 1.f, bias = 0.f, comp = 1.f, out = 1.f, starve = 0.f, rect = 0.f, crushStep = 1.f;
    Over2 osL, osR; SVF preL, preR, postL, postR; OnePole dcL, dcR, lowL, lowR, envF;
    float env = 0.f, shL = 0.f, shR = 0.f, shPh = 0.f;
    float last[6] = {-1, -1, -1, -1, -1, -1};

    void prepare(float s) { sr = s; osL.prepare(s); osR.prepare(s); reset(); }
    void reset() { osL.reset(); osR.reset(); preL.reset(); preR.reset(); postL.reset(); postR.reset();
        dcL.z = dcR.z = lowL.z = lowR.z = 0; env = shL = shR = shPh = 0; for (float &x : last) x = -1; }

    inline float shape(float x) const {
        switch (type) {
            case SOFT: return ftanh(x);
            case TUBE: return x >= 0.f ? ftanh(x) : ftanh(x * .45f) * 1.35f;                 // lopsided: even harmonics
            case OVERDRIVE: { float a = std::fabs(x); return (x >= 0 ? 1.f : -1.f) * (1.f - std::exp(-a)) * 1.1f; }   // diode pair
            case DIST: { float y = clampf(x, -1.f, 1.f); return 1.5f * y - .5f * y * y * y; }   // op-amp into hard knee
            case FUZZ: return x > 0.f ? 1.f - std::exp(-2.2f * x) : -(1.f - std::exp(.9f * x)) * .75f;
            case RECTIFY: { float s = ftanh(x); return lerpf(std::max(0.f, s), std::fabs(s), rect) * 1.4f; }
            case FOLD: return std::sin(x * kPi * .5f);
            case HARMONIC: { float s = ftanh(x); return .55f * s + .45f * (4.f * s * s * s - 3.f * s); }
            case TRANSFORMER: return ftanh(x + .15f * x * x);
            default: return clampf(x, -1.f, 1.f);
        }
    }
    void set(const float *c) {
        bool chg = false; for (int i = 0; i < 6; ++i) if (c[i] != last[i]) { chg = true; last[i] = c[i]; }
        if (!chg) return;
        type = std::clamp((int)(c[0] * ((float)COUNT - .01f)), 0, COUNT - 1);
        float db = c[1] * 48.f;
        if (type == FOLD) db = c[1] * 22.f;          // folds multiply fast; keep it musical
        g = std::pow(10.f, db / 20.f);
        bias = (c[2 + 1] - .5f) * 2.f;               // c3
        starve = std::max(0.f, -bias);               // fuzz: turning bias down starves the transistor
        rect = (bias + 1.f) * .5f;                   // rectify: half-wave .. full-wave
        crushStep = 1.f + std::max(0.f, bias) * 24.f; // destroy: sample-and-hold amount
        // pre low-cut ("tight"); overdrive keeps its mid hump with a higher floor
        float tight = expo(c[4], 20.f, 900.f);
        if (type == OVERDRIVE) tight = std::max(tight, 320.f);
        preL.set(tight, .6f, sr); preR.set(tight, .6f, sr);
        float tone = expo(c[2], 900.f, 18000.f);
        if (type == FUZZ || type == DIST) tone *= .8f;
        postL.set(tone, .75f, sr); postR.set(tone, .75f, sr);
        dcL.setLP(12.f, sr); dcR.a = dcL.a;
        lowL.setLP(140.f, sr); lowR.a = lowL.a;
        envF.setLP(30.f, sr);
        // loudness compensation: measured gain of the shaper at a typical level
        const float probe = .25f;
        float y = std::fabs(shape(probe * g + (type == RECTIFY || type == DESTROY ? 0.f : bias * .5f)) - shape(type == RECTIFY || type == DESTROY ? 0.f : bias * .5f));
        comp = clampf(probe / std::max(1e-3f, y), .08f, 2.f);
        if (type == RECTIFY) comp = clampf(2.2f * probe / std::max(1e-3f, std::fabs(shape(probe * g))), .08f, 3.f);
        out = std::pow(10.f, (c[5] * 36.f - 12.f) / 20.f);   // -12..+24 dB (1/3 = unity)
    }
    inline float chan(float x, SVF &pre, SVF &post, Over2 &os, OnePole &dc, OnePole &low, float &sh) {
        x = pre.hp(x);
        const float b = (type == RECTIFY || type == DESTROY) ? 0.f : bias * .5f;
        float y;
        if (type == DESTROY) {
            float v = clampf(x * g, -1.f, 1.f);
            v = std::round(v * 7.f) / 7.f;                       // 4-bit
            if (shPh <= 0.f) sh = v;
            y = sh;
        } else if (type == TRANSFORMER) {
            float lo = low.lp(x);
            y = os.run(x * g + lo * g * .6f, [&](float v) { return shape(v + b) - shape(b); });
        } else {
            y = os.run(x * g, [&](float v) { return shape(v + b) - shape(b); });
        }
        if (type == FUZZ && starve > 0.f) {
            // starved fuzz: quiet passages sputter out
            float gate = clampf((env - starve * .12f) / (starve * .12f + 1e-4f), 0.f, 1.f);
            y *= gate;
        }
        y = post.lp(y);
        y = dc.hp(y);
        return y * comp * out;
    }
    inline void tick(float &l, float &r) {
        env = envF.lp(std::max(std::fabs(l), std::fabs(r)));
        if (type == DESTROY) { shPh -= 1.f; }
        float yl = chan(l, preL, postL, osL, dcL, lowL, shL), yr = chan(r, preR, postR, osR, dcR, lowR, shR);
        if (type == DESTROY && shPh <= 0.f) shPh += crushStep;
        l = yl; r = yr;
    }
};

// ============================================================== Character echo
// models: tape, space echo (2 / 3 heads), BBD, digital, cassette
struct Echo {
    enum { TAPE, SPACE2, SPACE3, BBD, DIGITAL, CASSETTE, MODELS };
    static constexpr int N = 1 << 18;          // 5.4 s at 48 kHz
    static constexpr int kDivs = 14;
    // time divisions in 1/16 steps: 1/32 1/16T 1/16 1/8T 1/16. 1/8 1/4T 1/8. 1/4 1/2T 1/4. 1/2 1/2. 1/1
    static constexpr float kSteps[kDivs] = {.5f, 2.f / 3.f, 1.f, 4.f / 3.f, 1.5f, 2.f, 8.f / 3.f, 3.f, 4.f, 16.f / 3.f, 6.f, 8.f, 12.f, 16.f};
    struct P { int model = 0; float time = .5f, fb = .45f, tone = .5f, wow = .3f, age = .3f, spread = .5f, drive = .2f; };

    std::vector<float> bl, br;
    float sr = 48000.f; int w = 0;
    float len = 12000.f, target = 12000.f, glide = .0001f;
    float wowPh = 0, flPh = 0, drift = 0, driftT = 0, dropG = 1.f, dropT = 1.f;
    SVF lpL, lpR; OnePole hpL, hpR, hissF, driftF;
    Rng rng{777};
    P p; int ctr = 0; float fbG = 0, satG = 1, hiss = 0, inG = 1, inNorm = 1, nHeads = 1;
    float heads[3] = {1, 0, 0};

    bool ready() const { return !bl.empty(); }
    void allocate(float s) { sr = s; if (bl.empty()) { bl.assign(N, 0.f); br.assign(N, 0.f); } reset(); }
    void reset() {
        if (!bl.empty()) { std::fill(bl.begin(), bl.end(), 0.f); std::fill(br.begin(), br.end(), 0.f); }
        lpL.reset(); lpR.reset(); hpL.z = hpR.z = hissF.z = driftF.z = 0;
        wowPh = flPh = drift = driftT = 0; dropG = dropT = 1.f; ctr = 0; len = target;
    }
    static const char *const *names();
    inline float rd(const std::vector<float> &b, float d) const {
        float rp = (float)w - d; while (rp < 0) rp += N;
        int i0 = (int)rp & (N - 1); float f = rp - std::floor(rp); int i1 = (i0 + 1) & (N - 1);
        return b[i0] + (b[i1] - b[i0]) * f;
    }
    /** call once per block */
    void set(const P &np, float sps) {
        p = np;
        const int m = std::clamp(p.model, 0, MODELS - 1);
        const int di = std::clamp((int)(p.time * (kDivs - .01f)), 0, kDivs - 1);
        target = clampf(kSteps[di] * sps, 32.f, (float)N - 64.f);
        glide = m == DIGITAL ? .002f : m == BBD ? .0004f : .00009f;   // tape speed changes bend the pitch
        nHeads = m == SPACE3 ? 3 : m == SPACE2 ? 2 : 1;
        if (m == SPACE3) { heads[0] = 1.f / 3.f; heads[1] = 2.f / 3.f; heads[2] = 1.f; }
        else if (m == SPACE2) { heads[0] = .5f; heads[1] = 1.f; }
        else heads[0] = 1.f;
        fbG = p.fb * (m == DIGITAL ? 1.02f : 1.1f) / std::sqrt(nHeads);              // past ~0.9 it runs away into self-oscillation (saturation holds it)
        // loop filter: tone sweeps a dub band-pass (dark + full .. thin + bright); age dulls it
        const float secs = target / sr;
        float lp = expo(p.tone, 700.f, 14000.f) * (1.f - p.age * .55f);
        float hp = expo(p.tone, 35.f, 500.f);
        if (m == BBD) lp = std::min(lp, clampf(9000.f * std::sqrt(.08f / std::max(.01f, secs)), 1400.f, 9000.f));
        if (m == CASSETTE) lp = std::min(lp, 5200.f);
        if (m == DIGITAL) hp = std::min(hp, 60.f);
        lpL.set(lp, m == SPACE2 || m == SPACE3 ? .9f : .62f, sr); lpR.set(lp, m == SPACE2 || m == SPACE3 ? .9f : .62f, sr);
        hpL.setLP(hp, sr); hpR.a = hpL.a;
        satG = m == DIGITAL ? 1.f : 1.f + p.age * 2.5f + (m == CASSETTE ? 1.f : 0.f);
        hiss = m == DIGITAL ? 0.f : m == BBD ? .0004f + p.age * .0015f : .0006f + p.age * .004f;
        hissF.setLP(m == CASSETTE ? 4000.f : 7000.f, sr); driftF.setLP(.7f, sr);
        inG = 1.f + p.drive * 4.f; inNorm = 1.f / std::sqrt(inG);
    }
    /** stereo in -> stereo wet out */
    inline void tick(float inL, float inR, float &oL, float &oR) {
        const int m = p.model;
        len += (target - len) * glide;
        // wow + flutter + slow drift
        const float wr = m == CASSETTE ? .45f : m == BBD ? .3f : .55f;
        wowPh += wr / sr; if (wowPh >= 1.f) wowPh -= 1.f;
        flPh += 6.8f / sr; if (flPh >= 1.f) flPh -= 1.f;
        if (--ctr <= 0) { ctr = 512; driftT = rng.next(); if (m == CASSETTE && p.age > .25f && rng.uni() < p.age * .05f) dropT = .35f + rng.uni() * .4f; else dropT = 1.f; }
        drift = driftF.lp(driftT);
        dropG += (dropT - dropG) * .0015f;
        const float wowD = m == DIGITAL ? p.wow * .0012f : m == CASSETTE ? p.wow * .007f : p.wow * .004f;
        const float flD = m == DIGITAL || m == BBD ? 0.f : p.wow * (.0005f + p.age * .0008f);
        const float mod = wowD * fsin2pi(wowPh) + wowD * .5f * drift + flD * fsin2pi(flPh);
        const float d = len * (1.f + mod);
        float hl = 0, hr = 0;
        for (int k = 0; k < (int)nHeads; ++k) { float dd = std::max(8.f, d * heads[k]); hl += rd(bl, dd); hr += rd(br, dd * (1.f + .0007f * k)); }
        if (nHeads > 1) { hl *= .75f; hr *= .75f; }
        // loop: filter, saturate, feed back (spread crosses the channels: 0 = mono echoes, 1 = ping-pong)
        float fl = lpL.lp(hpL.hp(hl)), fr = lpR.lp(hpR.hp(hr));
        if (m != DIGITAL) { fl = ftanh(fl * satG) / satG; fr = ftanh(fr * satG) / satG; }
        else { fl = std::fabs(fl) > .9f ? ftanh(fl) : fl; fr = std::fabs(fr) > .9f ? ftanh(fr) : fr; }
        const float n = hiss > 0.f ? hissF.lp(rng.next()) * hiss : 0.f;
        float xL = ftanh(inL * inG) * inNorm, xR = ftanh(inR * inG) * inNorm;
        const float s = p.spread;
        const float mono = (xL + xR) * .5f;
        const float inWL = lerpf(xL, mono, s), inWR = lerpf(xR, 0.f, s);
        bl[w] = inWL + lerpf(fl, fr, s) * fbG + n;
        br[w] = inWR + lerpf(fr, fl, s) * fbG + n;
        w = (w + 1) & (N - 1);
        oL = hl * dropG; oR = hr * dropG;
    }
};
inline const char *const *Echo::names() {
    static const char *const n[MODELS] = {"Tape", "Space 2-head", "Space 3-head", "BBD", "Digital", "Cassette"};
    return n;
}

// ============================================================== Spring reverb
// c0 decay  c1 tone  c2 drip (chirp)  c3 tension (spring length)  c4 low cut  c5 drive
struct Spring {
    static constexpr int kAP = 14, kK = 3, kD = 8192;
    struct Tank {
        float ap[kAP][kK] = {}; int api = 0;
        std::vector<float> d; int w = 0;
        SVF lp; OnePole hp; float fb = 0;
        void prepare() { d.assign(kD, 0.f); }
        void clear() { std::memset(ap, 0, sizeof(ap)); std::fill(d.begin(), d.end(), 0.f); w = 0; lp.reset(); hp.z = 0; fb = 0; }
    };
    Tank t[4];   // two springs per side
    float sr = 48000.f, a = .65f, decay = .8f, len[4] = {}, gain = .7f, drv = 1.f;
    OnePole inHpL, inHpR;
    float last[6] = {-1, -1, -1, -1, -1, -1};
    float lfo = 0;

    void prepare(float s) { sr = s; for (auto &k : t) k.prepare(); reset(); }
    void reset() { for (auto &k : t) k.clear(); inHpL.z = inHpR.z = 0; for (float &x : last) x = -1; }
    void set(const float *c) {
        bool chg = false; for (int i = 0; i < 6; ++i) if (c[i] != last[i]) { chg = true; last[i] = c[i]; }
        if (!chg) return;
        decay = .55f + c[0] * .42f;
        a = .45f + c[2] * .35f;
        const float base = (.022f + c[3] * .05f) * sr;
        const float r[4] = {1.f, 1.137f, .947f, 1.211f};
        for (int i = 0; i < 4; ++i) {
            len[i] = std::min((float)kD - 8.f, base * r[i]);
            t[i].lp.set(expo(c[1], 1500.f, 7500.f), .7f, sr);
            t[i].hp.setLP(expo(c[4], 60.f, 600.f), sr);
        }
        inHpL.setLP(expo(c[4], 60.f, 600.f), sr); inHpR.a = inHpL.a;
        drv = 1.f + c[5] * 6.f;
        gain = .9f / std::sqrt(drv);
    }
    inline float tank(Tank &k, float x, float ln) {
        // dispersion: stretched allpasses (z^-3) make the low-frequency "chirp"
        float v = x + k.fb * decay;
        for (int s = 0; s < kAP; ++s) {
            float zd = k.ap[s][k.api];          // value from kK samples ago
            float y = -a * v + zd;
            k.ap[s][k.api] = v + a * y;
            v = y;
        }
        k.api = (k.api + 1) % kK;
        k.d[k.w] = v;
        float rp = (float)k.w - ln; if (rp < 0) rp += kD;
        int i0 = (int)rp; float f = rp - i0; int i1 = (i0 + 1) % kD;
        float o = k.d[i0] + (k.d[i1] - k.d[i0]) * f;
        k.w = (k.w + 1) % kD;
        o = k.lp.lp(k.hp.hp(o));
        k.fb = ftanh(o);
        return o;
    }
    inline void tick(float inL, float inR, float &oL, float &oR) {
        lfo += .7f / sr; if (lfo >= 1.f) lfo -= 1.f;
        const float m = 1.f + .002f * fsin2pi(lfo);
        float xl = ftanh(inHpL.hp(inL) * drv) * .5f, xr = ftanh(inHpR.hp(inR) * drv) * .5f;
        oL = (tank(t[0], xl, len[0] * m) + tank(t[1], xl, len[1])) * gain;
        oR = (tank(t[2], xr, len[2]) + tank(t[3], xr, len[3] * m)) * gain;
    }
};

// ============================================================== Multimode filter
// c0 type  c1 cutoff  c2 resonance  c3 drive  c4 envelope amount (bipolar)  c5 envelope speed
struct MultiFilter {
    enum { LADDER, LP12, BP, HP12, HP24, NOTCH, PEAK, COMBP, COMBN, VOWEL, COUNT };
    static constexpr int kCB = 4096;
    float sr = 48000.f;
    int type = 0; float cut = .5f, res = .3f, drive = 1.f, envAmt = 0, rel = .999f, atk = .5f;
    float env = 0;
    // ladder state
    float lad[2][4] = {}, ladOut[2] = {};
    SVF a[2], b[2], f1[2], f2[2], f3[2];
    std::vector<float> cb[2]; int cw = 0;
    int ctr = 0; float curFc = 1000.f, ladG = .1f;
    float vw[3] = {1, 1, 1};

    void prepare(float s) { sr = s; cb[0].assign(kCB, 0.f); cb[1].assign(kCB, 0.f); reset(); }
    void reset() { std::memset(lad, 0, sizeof(lad)); ladOut[0] = ladOut[1] = 0; env = 0; ctr = 0;
        for (int i = 0; i < 2; ++i) { a[i].reset(); b[i].reset(); f1[i].reset(); f2[i].reset(); f3[i].reset(); std::fill(cb[i].begin(), cb[i].end(), 0.f); } }
    void set(const float *c) {
        type = std::clamp((int)(c[0] * ((float)COUNT - .01f)), 0, COUNT - 1);
        cut = c[1]; res = c[2]; drive = 1.f + c[3] * c[3] * 12.f; envAmt = (c[4] - .5f) * 2.f;
        rel = std::exp(-1.f / (expo(c[5], .02f, .9f) * sr));
        atk = 1.f - std::exp(-1.f / (.002f * sr));
    }
    static void vowelAt(float x, float &F1, float &F2, float &F3) {
        // A E I O U
        static const float V[5][3] = {{800, 1150, 2900}, {400, 1600, 2700}, {350, 2300, 3000}, {450, 800, 2830}, {325, 700, 2530}};
        x = clampf(x, 0.f, 1.f) * 4.f; int i = std::min(3, (int)x); float f = x - i;
        F1 = lerpf(V[i][0], V[i + 1][0], f); F2 = lerpf(V[i][1], V[i + 1][1], f); F3 = lerpf(V[i][2], V[i + 1][2], f);
    }
    inline void update(float e) {
        float c = cut + envAmt * e * .6f;      // up to ~6 octaves of envelope sweep
        float fc = expo(c, 25.f, 18000.f);
        curFc = fc;
        float q = .5f + res * res * 24.f;
        switch (type) {
            case LADDER: ladG = 1.f - std::exp(-kTwoPi * std::min(fc, sr * .45f) / sr); break;
            case LP12: case BP: case HP12: case NOTCH: case PEAK: for (auto &s : a) s.set(fc, q, sr); break;
            case HP24: for (int i = 0; i < 2; ++i) { a[i].set(fc, .54f + res * 4.f, sr); b[i].set(fc, 1.31f + res * 12.f, sr); } break;
            case VOWEL: { float F1, F2, F3; vowelAt(clampf(c, 0.f, 1.f), F1, F2, F3); float vq = 4.f + res * 22.f;
                for (int i = 0; i < 2; ++i) { f1[i].set(F1, vq, sr); f2[i].set(F2, vq, sr); f3[i].set(F3, vq, sr); } break; }
            default: break;
        }
    }
    inline float chan(int ch, float x) {
        float in = ftanh(x * drive) / std::sqrt(drive);
        switch (type) {
            case LADDER: {
                const float k = res * 4.1f;
                float u = ftanh(in * (1.f + k * .6f) - k * ladOut[ch]);
                float *s = lad[ch];
                s[0] += ladG * (u - s[0]); s[1] += ladG * (s[0] - s[1]); s[2] += ladG * (s[1] - s[2]); s[3] += ladG * (s[2] - s[3]);
                ladOut[ch] = s[3];
                return s[3];
            }
            case LP12: { float l, bb, h; a[ch].proc(in, l, bb, h); return l; }
            case BP: { float l, bb, h; a[ch].proc(in, l, bb, h); return bb * (1.f + res); }
            case HP12: { float l, bb, h; a[ch].proc(in, l, bb, h); return h; }
            case HP24: return b[ch].hp(a[ch].hp(in));
            case NOTCH: { float l, bb, h; a[ch].proc(in, l, bb, h); return l + h; }
            case PEAK: { float l, bb, h; a[ch].proc(in, l, bb, h); return (in + bb * (1.f + res * 3.f)) * .6f; }
            case COMBP: case COMBN: {
                float d = clampf(sr / curFc, 2.f, (float)kCB - 4.f);
                float rp = (float)cw - d; if (rp < 0) rp += kCB;
                int i0 = (int)rp; float f = rp - i0; int i1 = (i0 + 1) % kCB;
                float o = cb[ch][i0] + (cb[ch][i1] - cb[ch][i0]) * f;
                float fb = (type == COMBP ? 1.f : -1.f) * res * .97f;
                cb[ch][cw] = ftanh(in + o * fb);
                return (in + o) * .6f;
            }
            case VOWEL: return (f1[ch].bp(in) + f2[ch].bp(in) * .7f + f3[ch].bp(in) * .45f);
            default: return in;
        }
    }
    inline void tick(float &l, float &r) {
        float lvl = std::max(std::fabs(l), std::fabs(r));
        env = lvl > env ? env + (lvl - env) * atk : env * rel;
        if (--ctr <= 0) { ctr = 4; update(clampf(env * 2.f, 0.f, 1.f)); }
        float ol = chan(0, l), orr = chan(1, r);
        if (type == COMBP || type == COMBN) cw = (cw + 1) % kCB;
        l = ol; r = orr;
    }
};

}  // namespace fx
