// TinyStudio - Plaits (Mutable Instruments macro-oscillator 2, MIT licence) as a machine.
// Kept in its own translation unit (plaitsx.cpp) because stmlib's macros and Plaits' class
// names would clash with TinyStudio's own DSP.
//
// params: 0 Model 1 Tune 2 Fine 3 Harmonics 4 Timbre 5 Morph 6 Decay 7 LPG Colour
//         8 Env>Timbre 9 Env>Morph 10 Env>FM 11 Aux mix
//         24 Mode (ping / gate) 25 Glide 26 Width 27 Vel>Timbre 28 Vel>Level 29 Voices 30 Spread 31 Level
#pragma once
#include "machine_base.h"

Machine *makePlaits();
constexpr int kPlaitsModels = 24;
