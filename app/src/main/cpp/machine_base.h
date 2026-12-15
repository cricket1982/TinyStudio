// TinyStudio - the machine interface shared by every engine (kept apart so the Surge XT
// glue can include it without pulling in TinyStudio's own DSP classes)
#pragma once
#include <vector>
#include <cstdint>

constexpr int kMachParams = 12;
constexpr int kTrackParams = 64; // 0-11 sound, 12-15 level/pan/delay/reverb, 16-23 inserts, 24-39 sound page 2,
                                 // 40-47 insert extras, 48-51 mod env / track LFO, 52-59 mod matrix amounts

enum MachineId {
    M_BD = 0, M_SD, M_HH, M_CP, M_FM, M_CB,
    M_PMDRUM, M_PMCYM, M_PMBAR,
    M_SLICER, M_SYNTH,
    M_GRAIN, M_FMSYN, M_STRING,
    M_CHIP, M_KSDRUM, M_VOX,
    M_WEST, M_PD, M_FORMANT,
    M_ONESHOT, M_VOICE,
    M_FM4, M_ANALOG, M_WAVETABLE,
    M_SERGE,
    M_SURGEXT,
    M_COMPLEX, M_SLOPES,
    M_PLAITS,
    M_COUNT
};

struct TrigParams {
    float p[kTrackParams];
    float vel = 1.f;       // 0..1
    int note = 60;         // root midi note (synth) / slice index (slicer)
    int notes[4] = {60, -1, -1, -1}; // all notes of the step (chords recorded from the keyboard)
    int nnotes = 1;
    int chord = 0;         // synth chord type
    float gateSamples = -1; // <0 = hold until noteOff
    float rnd = -2.f;       // the step's own "Random" mod value (-1..1); < -1.5 = roll a fresh one
};

struct Sample {
    std::vector<float> L, R;
    float sr = 48000.f;
    int frames() const { return (int)L.size(); }
};

struct SampleSlot {
    Sample *sample = nullptr;
    int sliceStart[65] = {0};
    int sliceCount = 1;
};

class Machine {
public:
    float sr = 48000.f;
    virtual ~Machine() = default;
    virtual void trigger(const TrigParams &t) = 0;
    virtual void noteOff(int /*note*/) {}
    virtual void allOff() {}
    virtual bool isSurge() const { return false; }
    // ADD stereo output into l / r. live = the track's current (possibly p-locked) params
    virtual void render(float *l, float *r, int n, const float *live) = 0;
};

