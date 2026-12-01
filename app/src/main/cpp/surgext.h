// TinyStudio - Surge XT engine (interface)
// The real Surge XT synthesizer (GPL-3, https://surge-synthesizer.github.io) wrapped as a TinyStudio machine.
// The implementation lives in surgext.cpp, the only file that sees Surge's headers. It is only built
// when the Surge source is present (scripts/fetch-surge.sh), which defines TS_WITH_SURGE.
//
// Track params (all p-lockable; all are offsets, 0.5 = exactly as the patch has it):
//   0-7   Macro 1-8
//   8 Cutoff  9 Reso  10 Attack  11 Release            (filter 1 / amp envelope, both scenes)
//   24 Decay  25 Sustain  26 Env>Filt  27 F Decay  28 Pitch  29 Volume  30 Width
//   31-39, 60-63: "deep slots" - any Surge parameter can be assigned to one (absolute value),
//                 which makes it p-lockable and reachable by LFOs / the mod matrix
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
float surgeGetParam(Machine *m, int id);
constexpr int kSurgeSlots = 13;
inline int surgeSlotParam(int k) { return k < 9 ? 31 + k : 60 + (k - 9); }   // track param index of deep slot k
void surgeSetSlot(Machine *m, int k, int paramId);  // -1 = free
void surgeSetFxMode(Machine *m, int mode);

// Surge's own modulation routings (LFOs, envelopes, macros... -> parameters). Depths are "knob" values
// 0..1 with 0.5 = none. A routing can also live in a deep slot: its id is surgeModId(...).
std::vector<std::string> surgeMods(Machine *m);      // "ptag\tsource\tsourceScene\tindex\tknob\tsourceName\ttargetName\ttargetScene"
std::vector<std::string> surgeModSources(Machine *m);   // "source\tname" in Surge's display order
std::vector<std::string> surgeModTargets(Machine *m, int source, int scene);   // "ptag\tgroup\tname"
void surgeSetMod(Machine *m, int ptag, int source, int sourceScene, int index, float knob);
void surgeClearMod(Machine *m, int ptag, int source, int sourceScene, int index);
inline int surgeModId(int ptag, int source, int sourceScene, int index) { return 1000000 + ((ptag * 64 + source) * 4 + sourceScene) * 8 + index; }          // -1 = as the patch has it, 0 all FX, 1 no sends, 2 scene FX only, 3 no FX
#endif
