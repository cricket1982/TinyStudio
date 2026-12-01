// TinyStudio - Surge XT engine (interface)
// The real Surge XT synthesizer (GPL-3, https://surge-synthesizer.github.io) wrapped as a TinyStudio machine.
// The implementation lives in surgext.cpp, the only file that sees Surge's headers. It is only built
// when the Surge source is present (scripts/fetch-surge.sh), which defines TS_WITH_SURGE.
//
// Track params (all p-lockable; all are offsets, 0.5 = exactly as the patch has it):
//   0-7   Macro 1-8
//   8 Cutoff  9 Reso  10 Attack  11 Release            (filter 1 / amp envelope, both scenes)
//   24 Decay  25 Sustain  26 Env>Filt  27 F Decay  28 Pitch  29 Volume  30 Width
#pragma once
#ifdef TS_WITH_SURGE
#include "machine_base.h"
#include <string>
#include <vector>

void surgeSetPaths(const std::string &dataPath, const std::string &home);
Machine *makeSurgeXT(float sampleRate);           // nullptr until surgeSetPaths has been called
void surgeSetTempo(float bpm);                     // keeps Surge's tempo-synced LFOs / delays in time

// helpers; m must be a machine whose isSurge() is true
void surgeQueuePatch(Machine *m, int id);         // audio thread (via the engine command queue)
void surgeState(Machine *m, int out[3]);          // current patch, load counter, loading flag
std::vector<std::string> surgePatches(Machine *m);   // "category\tname\tpath" per patch id
std::vector<std::string> surgeMacroNames(Machine *m);
std::vector<std::string> surgeParams(Machine *m, int group, int scene);  // "id\tname\tvalue01\tdisplay\tbipolar"
void surgeSetParam(Machine *m, int id, float v);
#endif
