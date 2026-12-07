// TinyStudio - per-track arpeggiator.
// Fed by sequencer steps (runs for the step's length, or until the next trig with HOLD) and by the
// live keyboard (runs while keys are held, or latched with HOLD). Emits single-note triggers.
#pragma once
#include <atomic>
#include <algorithm>
#include <cmath>
#include "machine_base.h"

namespace arp {

// notes per quarter-note beat; names live in Kotlin (Defs.arpRates), same order
constexpr float kRates[] = {
    // straight 1/1 .. 1/64
    .25f, .5f, 1.f, 2.f, 4.f, 8.f, 16.f,
    // dotted 1/2. 1/4. 1/8. 1/16.
    1.f / 3.f, 2.f / 3.f, 4.f / 3.f, 8.f / 3.f,
    // triplets 1/4T 1/8T 1/16T 1/32T
    1.5f, 3.f, 6.f, 12.f,
    // odd tuplets: 5:4 eighths, 5:4 sixteenths, 7:4 eighths, 7:4 sixteenths, 9:8 sixteenths, 11:8 sixteenths
    2.5f, 5.f, 3.5f, 7.f, 4.5f, 5.5f,
    // odd lengths 5/8 5/16 7/16 5/32 7/32
    .4f, .8f, 4.f / 7.f, 1.6f, 8.f / 7.f,
    // per bar: 5 7 9 11 13
    1.25f, 1.75f, 2.25f, 2.75f, 3.25f,
    // irrational: golden ratio per beat, sqrt 2 per beat, pi per bar
    1.6180340f, 1.4142136f, 3.1415927f / 4.f,
};
constexpr int kRateCount = (int)(sizeof(kRates) / sizeof(kRates[0]));

enum Mode { UP, DOWN, UPDOWN, DOWNUP, UPDOWN_ENDS, CONVERGE, DIVERGE, THUMB, PINKY, PLAYED, RANDOM, WALK, CHORD, MODE_COUNT };

constexpr int kChordIv[9][4] = {
    {0, -99, -99, -99}, {0, 4, 7, -99}, {0, 3, 7, -99}, {0, 4, 7, 11}, {0, 3, 7, 10},
    {0, 5, 7, -99}, {0, 7, -99, -99}, {0, 12, -99, -99}, {0, 4, 7, 10}};

struct Settings {   // written by the UI thread
    std::atomic<int> on{0}, mode{0}, rate{4}, oct{1}, gate{50}, ramp{50}, reps{1}, hold{0};
};

struct State {      // audio thread only
    static constexpr int kMaxIn = 16, kMaxPool = 64, kMaxSeq = 128;
    int in[kMaxIn]; int nin = 0;           // source notes in the order they came
    int held[kMaxIn]; int nheld = 0;       // live: keys still down
    bool latchedRelease = false;           // live + hold: all keys were released, next press starts a new set
    int pool[kMaxPool]; int npool = 0;
    int seq[kMaxSeq]; int nseq = 0;
    bool running = false, live = false;
    double nextAt = 0;                     // next note, in samples from the start of the current block
    double noteTime = 0;                   // next note, in samples since the arp started
    double duration = -1;                  // how long it runs (<0 = until stopped)
    double curInterval = 0;
    int pos = 0, rep = 0, walk = 0, cyc = 0;
    int builtMode = -1, builtOct = -1;     // settings the pool was built with
    TrigParams tp;
};

/** rebuild pool + sequence after the source notes or settings change */
inline void build(State &s, const Settings &cfg) {
    int src[State::kMaxIn]; int n = std::min(s.nin, State::kMaxIn);
    std::copy(s.in, s.in + n, src);
    const int mode = std::clamp(cfg.mode.load(std::memory_order_relaxed), 0, MODE_COUNT - 1);
    if (mode != PLAYED) {
        std::sort(src, src + n);
        n = (int)(std::unique(src, src + n) - src);
    }
    const int oct = std::clamp(cfg.oct.load(std::memory_order_relaxed), 1, 4);
    s.npool = 0;
    for (int o = 0; o < oct; ++o)
        for (int k = 0; k < n && s.npool < State::kMaxPool; ++k) {
            int nn = src[k] + 12 * o;
            if (nn <= 127) s.pool[s.npool++] = nn;
        }
    s.builtMode = mode; s.builtOct = oct;
    const int N = s.npool;
    s.nseq = 0;
    auto add = [&](int i) { if (s.nseq < State::kMaxSeq) s.seq[s.nseq++] = i; };
    switch (mode) {
        case DOWN: for (int i = N - 1; i >= 0; --i) add(i); break;
        case UPDOWN: for (int i = 0; i < N; ++i) add(i); for (int i = N - 2; i >= 1; --i) add(i); break;
        case DOWNUP: for (int i = N - 1; i >= 0; --i) add(i); for (int i = 1; i <= N - 2; ++i) add(i); break;
        case UPDOWN_ENDS: for (int i = 0; i < N; ++i) add(i); for (int i = N - 1; i >= 0; --i) add(i); break;
        case CONVERGE: for (int a = 0, b = N - 1; a <= b; ++a, --b) { add(a); if (b != a) add(b); } break;
        case DIVERGE: {
            int tmp[State::kMaxPool]; int m = 0;
            for (int a = 0, b = N - 1; a <= b; ++a, --b) { tmp[m++] = a; if (b != a) tmp[m++] = b; }
            for (int i = m - 1; i >= 0; --i) add(tmp[i]);
            break;
        }
        case THUMB: if (N == 1) add(0); for (int i = 1; i < N; ++i) { add(0); add(i); } break;
        case PINKY: if (N == 1) add(0); for (int i = 0; i < N - 1; ++i) { add(i); add(N - 1); } break;
        default: for (int i = 0; i < N; ++i) add(i);   // UP, PLAYED, RANDOM/WALK/CHORD use the pool directly
    }
    if (s.pos >= s.nseq) s.pos = 0;
    if (s.walk >= N) s.walk = std::max(0, N - 1);
}

/** source notes of a trigger: root + chord type + extra recorded notes */
inline void setFromTrig(State &s, const TrigParams &tp) {
    s.nin = 0;
    const int c = std::clamp(tp.chord, 0, 8);
    for (int k = 0; k < 4; ++k) { int iv = kChordIv[c][k]; if (iv >= -12 && s.nin < State::kMaxIn) s.in[s.nin++] = std::clamp(tp.note + iv, 0, 127); }
    for (int k = 1; k < tp.nnotes && k < 4; ++k) if (tp.notes[k] >= 0 && s.nin < State::kMaxIn) s.in[s.nin++] = tp.notes[k];
}

inline double baseInterval(const Settings &cfg, float sr, float bpm) {
    const int r = std::clamp(cfg.rate.load(std::memory_order_relaxed), 0, kRateCount - 1);
    return sr * 60.0 / std::max(20.f, bpm) / kRates[r];
}

inline void start(State &s, const Settings &cfg, const TrigParams &tp, double offset, double duration, bool live, float sr, float bpm) {
    s.tp = tp; s.tp.chord = 0; s.tp.nnotes = 1;
    s.live = live; s.running = s.npool > 0; s.nextAt = offset; s.noteTime = 0; s.duration = duration;
    s.pos = 0; s.rep = 0; s.walk = 0; s.cyc = 0;
    s.curInterval = baseInterval(cfg, sr, bpm);
}

/**
 * Advance one block of n samples; calls fire(offset, note, gateSamples) for each arp note.
 * rnd() returns a uniform float in [0,1).
 */
template <class Fire, class Rnd>
inline void run(State &s, const Settings &cfg, int n, float sr, float bpm, Fire fire, Rnd rnd) {
    if (!s.running) return;
    const double base = baseInterval(cfg, sr, bpm);
    // ramp: each note's spacing is multiplied by f (accelerate < 1 < decelerate); resets every cycle
    const float rampK = (std::clamp(cfg.ramp.load(std::memory_order_relaxed), 0, 100) - 50) / 50.f;
    const double f = std::pow(2.0, rampK * .2);
    const int reps = std::clamp(cfg.reps.load(std::memory_order_relaxed), 1, 8);
    const float gate = std::clamp(cfg.gate.load(std::memory_order_relaxed), 5, 100) / 100.f;
    const int mode = std::clamp(cfg.mode.load(std::memory_order_relaxed), 0, MODE_COUNT - 1);
    if (std::fabs(rampK) < .01f) s.curInterval = base;
    while (s.nextAt < n) {
        if (s.duration >= 0 && s.noteTime >= s.duration - 1) { s.running = false; break; }
        if (s.npool == 0 || s.nseq == 0) { s.running = false; break; }
        const int off = std::max(0, (int)s.nextAt);
        const double gs = std::max(1.0, s.curInterval * gate);
        if (mode == CHORD) {
            for (int i = 0; i < s.npool && i < 8; ++i) fire(off, s.pool[i], (float)gs);
        } else {
            int idx;
            if (mode == RANDOM) idx = std::min(s.npool - 1, (int)(rnd() * s.npool));
            else if (mode == WALK) idx = s.walk;
            else idx = s.seq[s.pos % s.nseq];
            fire(off, s.pool[std::clamp(idx, 0, s.npool - 1)], (float)gs);
        }
        // advance to the next note
        if (++s.rep >= reps) {
            s.rep = 0;
            if (mode == WALK) {
                s.walk += rnd() < .5f ? -1 : 1;
                if (s.walk < 0) s.walk = std::min(1, s.npool - 1);
                if (s.walk >= s.npool) s.walk = std::max(0, s.npool - 2);
            } else if (mode != RANDOM && mode != CHORD && ++s.pos >= s.nseq) s.pos = 0;
        }
        s.nextAt += s.curInterval; s.noteTime += s.curInterval;
        // the ramp restarts each time the pattern comes round
        const int cycleLen = std::max(1, (mode == RANDOM || mode == WALK) ? s.npool : mode == CHORD ? 4 : s.nseq) * reps;
        if (++s.cyc >= cycleLen) { s.cyc = 0; s.curInterval = base; }
        else s.curInterval = std::clamp(s.curInterval * f, base / 8.0, base * 8.0);
    }
    s.nextAt -= n;
}

}  // namespace arp
