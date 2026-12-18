// TinyStudio - insert / master / send effect slots: any Airwindows effect (MIT) with up to 8 parameters.
// Each slot has 8 controls, all p-lockable / modulatable: track params 16+s*4+c (c 0..3) and 40+s*4+(c-4) (c 4..7).
// The same layout is used for the master FX chain in the master params.
#pragma once
#include "dsp.h"
#include "awfx/awfx.h"
#include <atomic>

constexpr int kInsertControls = 8;

// samples per 1/16 step, updated by the engine every block (kept for tempo-aware code)
inline std::atomic<float> g_insertSps{6000.f};

struct Insert {
    awfx::Slot slot;
    void prepare(float s) { slot.setSampleRate(s); }
    /** UI thread: load an Airwindows effect (0 = off). Effects with more than 8 parameters are refused. */
    void setType(int t) { slot.setType(awfx::numParams(t) <= kInsertControls ? t : 0); }
    int type() const { return slot.type(); }
    /** block processing: p = the slot's first 4 controls, px = controls 5-8 */
    void process(float *L, float *R, int n, const float *p, const float *px) {
        if (!slot.type()) return;
        const float c[kInsertControls] = {p[0], p[1], p[2], p[3], px[0], px[1], px[2], px[3]};
        slot.process(L, R, n, c);
    }
    /** one sample at a time (master chain); runs 16 samples late */
    void tick(float &L, float &R, const float *p, const float *px) {
        if (!slot.type()) return;
        const float c[kInsertControls] = {p[0], p[1], p[2], p[3], px[0], px[1], px[2], px[3]};
        slot.tick(L, R, c);
    }
};

// The two send effects (from each track's Dly / Rev send) use these master params for their 8 controls.
constexpr int kSendParams[2][kInsertControls] = {{0, 1, 2, 13, 14, 15, 32, 33}, {4, 5, 34, 35, 36, 37, 38, 39}};
