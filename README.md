# TinyStudio

A suite of interconnected music modules for an Android tablet. It's built around a step sequencer that sequences everything and a shared mixer. TinyStudio is TinyBox taken apart. Each module has its own page and layout, but they all share one audio engine and one parameter bus. So the sequencer can p-lock anything, and any LFO or mod-matrix slot can reach anything.

## Modules (tabs along the top)

| Module | What it does |
| --- | --- |
| **SEQ** | Sequencer hub. Step grid with p-locks, micro-timing, probability, trig conditions, ratchets, chords and per-track length and resolution. An all-tracks overview sits underneath, then a play strip (pads, keys or slices) for live recording. |
| **PLAY** | Big pads, a two-octave keyboard or 4×4 slice pads, plus an **XY pad** that plays any two parameters of the selected track. It springs back on release or stays put, and writes p-locks while a step is being edited. |
| **SOUND** | The selected track's engine, with knobs grouped into sections (sources, filter, envelopes, character, mod sources, mix, inserts). A built-in **8-slot mod matrix** sits underneath. |
| **SAMPLE** | Slicer (transient detection plus slice points you place and drag yourself), one-shot sampler (drag start/end on the waveform) and granular (drag the grain position). |
| **MIX** | Level, pan, sends A/B, mute/solo, master returns and the pumping bus compressor. |
| **LFO** | Four global LFOs (synced or free), each with three destinations. They can also be picked as mod-matrix sources. |
| **FX** | Master chain (send A, send B, four effect slots, all Airwindows) and performance FX pads with an XY filter. |
| **SONG** | Pattern chain with repeat counts. |

The top bar also holds play, tempo, swing, the 8 tracks (tap to select, hold to change engine, **M** to mute), patterns A–H, FILL and REC.

### Knobs
Drag up or down to turn a knob. For fine adjustment, slide your finger sideways away from the knob while you drag: the further away, the finer. Double-tap a knob (two quick taps) to reset it.

### P-locks everywhere
Hold a step in SEQ to edit it. A yellow frame appears, and *every* track knob in SOUND, MIX, PLAY (XY pad) and SAMPLE then writes a lock for that step. Hold a knob, or double-tap it, to clear its lock. Tap **LOCK Sx ✕** in the top bar when you're done.

### Mod matrix (per track)
There are 8 slots. Each is a source, a target (any sound, mix or insert parameter of the track) and an amount. Amounts are ordinary parameters, so they can be p-locked and even LFO'd.

Sources:
- **Mod Env**: an AD envelope restarted on every hit (attack and decay are in the *Mod sources* section)
- **Track LFO**: free-running, with 5 shapes
- **Velocity**
- **Note**: relative to C4
- **Random**: a new value on every hit
- **LFO 1–4**

## Engines
- **Serge** (new): a preset-patched slice of a Serge system with 4 voices: an NTO-style oscillator (sine → triangle → saw), a second oscillator (layer, FM or ring), the Wave Multiplier folder, the VCFQ filter (LP/BP/HP/notch) and two DUSG slope generators. Slope 1 is a modulator; Slope 2 is the VCA or low-pass gate.
  - Patches: Classic, Bongo LPG, Drone, FM Bell, Fold Pluck, Ring Metal, Sub Bass, Noise Perc. Picking a patch sets every knob to its starting values. Every knob stays live after that.
  - *Cycle* turns a slope into an LFO. *S2 Hold* keeps the VCA open while the note is held.
  - While a step is p-locked, tapping a patch locks only the wiring for that step.
- **Complex** (new): a West Coast complex oscillator. A sine/triangle/saw principal oscillator, FM'd and AM'd by a modulation oscillator, goes through a sine wavefolder ("Timbre": soft sine to harsh). Envelope 1 can loop as an LFO or at **audio rate locked to the note**, so it becomes a second modulator. Envelope 2 drives a vactrol-style low-pass gate. 8 patches: Soft Sine, Bongo, Harsh Drone, Bell, Audio Loop, Growl, Sine Pad, Chirp.
- **Slopes** (new): a voice made only of Serge slope generators. Slope A loops at the note's pitch and *is* the oscillator: Skew morphs ramp, triangle and saw, and Curve rounds it or sharpens it. Slope B loops at a ratio of the pitch and bends A's speed and skew at audio rate. After that come a Serge-style waveshaper (triangle to sine to folds), an Edge clipper, a resonant comb tuned to the note, and Slope C as the VCA (AD, hold or loop). 8 patches: Pure, Skew Lead, Time FM, Folded, Comb Pluck, Harsh Edge, Breathing, Sub Grind.
- **Surge XT** (new): the real Surge XT synth engine, built into the app, with its 641 factory patches.
  - SOUND page: browse patches by category with ◀ ▶, or pick from lists.
  - **QUICK** view: the patch's 8 macros, plus filter, amp envelope, pitch, volume and width. These are offsets from the patch's own settings ("patch" = untouched), so they work with p-locks, the mod matrix and the XY pad.
  - **DEEP** view: every Surge parameter, in panels (Osc 1, Filter 2, LFO 3, ...) grouped by oscillators, mix, filters, envelopes, LFOs, FX and global, for scene A or B.
  - **P-lock deep knobs:** hold a step in SEQ, then turn any DEEP knob. It gets one of 13 lockable slots (yellow dot) and appears in QUICK under "Surge deep", where LFOs and the mod matrix can reach it too. Hold a DEEP knob to make it lockable or free its slot. Values of slotted knobs are saved with the project; other deep edits aren't yet.
  - **MOD tab** (in DEEP): Surge's own modulation. Tap **+ ADD**, pick a source (voice and scene LFOs, envelopes, velocity, keytrack, macros, random…), then a section and a target. Each routing is a depth knob, grouped by source. Hold a knob to remove the routing or make it lockable, so modulation depths can be p-locked per step. Routings you edit are saved with the project.
  - **FX button:** tap to switch all of Surge's internal effects off and on. Hold it for the other modes (no send FX, scene FX only).
  - Formula modulation and wavetable scripts are included (plain Lua).
  - Each Surge track is a full Surge instance, so it's the heaviest engine.
- All TinyBox engines carry over: classic and unusual drums, physically modelled percussion, slicer, sampler, granular, and the poly, FM, FM4, analog, wavetable, West Coast, phase-distortion, formant and PM voice synths.

## Building
- **GitHub:** push a tag like `v0.2` (or publish a Release). The workflow fetches Surge XT, builds a signed APK and attaches it to the release. See `GITHUB_SETUP.md` for the signing secret. Without the secret, the build still works but uses a temporary key.
  - If the Surge XT part fails to compile, the workflow builds the app again **without** Surge XT, so you still get an APK. A warning appears on the run, and the errors are saved as the `surge-build-log` artifact.
- **Android Studio:** run `bash scripts/fetch-surge.sh` once (Git Bash on Windows), then open the folder and run. Without that step the app builds without Surge XT.
- 64-bit ARM only (arm64-v8a), because Surge XT doesn't build for 32-bit.

## Licence
TinyStudio is free software under the **GNU GPL v3** (see `LICENSE`), because it includes Surge XT.

Surge XT is © the Surge Synth Team and contributors (https://surge-synthesizer.github.io), GPL-3. The factory patches and wavetables are by their respective authors and are distributed with Surge XT.

The app id is `com.tinystudio.app`, so it installs next to TinyBox. It doesn't replace it.

## Lock chance & conditions (v0.6)
Each step's p-locks can have their own chance and condition, separate from the note's.
- **LOCK %** (orange knob in the step editor): how often the step's locks apply. At 0% the step always plays the track's base sound; at 50% it's locked half the time.
- **LOCK COND**: the same conditions as notes (FILL, PRE, NEI, 1ST, A:B …), applied to the locks only.
- **EACH LOCK ROLLS**: off means all locks on the step apply together or not at all; on means every locked parameter rolls its own chance.
- **LOCK ONLY**: the step applies its locks without triggering a note. The change holds until the next normal step. Shown as an outlined "LOCK" cell.
- When a roll fails, the step uses the track's base values. Steps with chance-based locks show an orange centre in the lock dot.

## Plaits (v0.7)
Mutable Instruments' Plaits macro-oscillator (MIT licence, vendored in `app/src/main/cpp/mi`), as a 4-voice engine with all 24 models.
- Pick the model at the top of the SOUND page (◀ ▶ or the list). The model can be p-locked per step.
- **Harmonics / Timbre / Morph** rename themselves to what they do on the current model.
- **Low-pass gate**: Mode *Ping* is the classic plucked LPG; *Gate* holds the sound while the note is held. Decay and Colour shape it. Drum, string, modal and 6-op FM models make their own envelopes.
- **Envelope →** knobs are Plaits' attenuverters: how much the internal decay envelope moves Timbre, Morph and pitch.
- **Output**: Aux Mix fades from OUT to the model's AUX output; Width puts OUT left and AUX right.
- **Voice**: glide, velocity to timbre and level, 1-4 voices, stereo spread, level.

## Arpeggiator (v0.8)
Every track has its own arp, on the ARP page (quick ARP / HOLD buttons on the PLAY page too; long-press ARP to jump to the page).
- **From the sequencer**: a step's note, chord type and any recorded chord notes are arpeggiated for the step's length (LEN). With HOLD it keeps going until the track's next trig.
- **From the keyboard**: the keys you hold are arpeggiated; HOLD latches them until you play a fresh set.
- **Modes**: Up, Down, Up-Down, Down-Up, Up+Down (repeats the ends), Converge, Diverge, Thumb, Pinky, As played, Random, Walk, Chord.
- **Rates**: straight 1/1–1/64, dotted, triplets, odd tuplets (5:4, 7:4, 9:8, 11:8), odd lengths (5/8, 5/16, 7/16, 5/32, 7/32), N per bar (5, 7, 9, 11, 13) and irrational (φ and √2 per beat, π per bar).
- **Octaves** 1–4, **Gate** length, **Ramp** (accelerate or slow down through each cycle, bouncing-ball style), **Repeats** per note.
- Each arp note restarts the track's mod envelope and updates the Velocity / Note / Random mod sources, and uses the step's p-locks.

Insert effects (MIX page) appear as mod-matrix and LFO targets once an effect is loaded in the slot; empty slots are listed with a hint.

## Effects revision (v0.9)
New deep effects (all six knobs + mix, all p-lockable and mod targets), in a grouped picker:
- **Distortion**: Type (Soft, Tube, Overdrive, Distortion, Fuzz, Rectify, Fold, Harmonic, Transformer, Destroy), Drive (to +48 dB), Tone, Bias (asymmetry; starves the Fuzz, half/full-wave on Rectify, crush on Destroy), Tight (pre low-cut), Output. 2x oversampled, level-compensated.
- **Dub Echo**: models Tape, Space 2-head, Space 3-head, BBD, Digital, Cassette. Synced Time (1/32 to 1/1 incl. dotted and triplets; tape models bend pitch when it changes), Feedback past 90% runs away into saturated self-oscillation, Tone sweeps a dub band-pass in the loop, Wear (wow, flutter, hiss, HF loss, dropouts), Spread (mono to ping-pong).
- **Spring**: dispersive spring tank with Decay, Tone, Drip (chirp), Tension, Low cut, Drive.
- **Multi Filter**: Ladder 24, LP12, Band, HP12, HP24, Notch, Peak, Comb +/−, Vowel; Cutoff, Reso, Drive, envelope follower amount and speed.

The master **send delay** is now the same character echo: Model, Time, Feedback, Tone, Level, Wow, Age, Spread, Drive, plus a DUB THROW button. The old Filter / Drive / Echo / Tape inserts are hidden from the picker but still load in older projects.

## Airwindows effects (v1.0)
Every insert, master FX slot and both send effects now run **Airwindows** effects by Chris Johnson (MIT): 263 of them,
picked by category (reverbs, delays, tape, saturation, filters, dynamics, lo-fi, amp sims, stereo …).
Only effects with up to 8 parameters are offered, so every parameter of every effect is p-lockable, LFO-able and a mod-matrix target.
- **Inserts:** controls 1-4 are track params 16-19 (A) / 20-23 (B), controls 5-8 are 40-43 / 44-47.
- **Sends:** track Dly sends feed **send A** (default TapeDelay2), Rev sends feed **send B** (default Galactic), each with a Return level. DUB THROW feeds the whole mix into send A; FREEZE stops new input into send B.
- **Master slots:** same 8-control layout in the master params.
- Projects saved before this keep their sounds and patterns, but their old built-in inserts and master FX start empty (the app says so when it loads one).

`app/src/main/cpp/third_party/airwindows` comes from Paul Walker's airwin2rack (MIT); `tools/gen_airwindows.py` regenerates it. `app/src/main/cpp/awfx` is the host that runs them.

## LFO fixes (v0.10)
- SYNC LFOs now run at their tempo division while the transport is stopped too (they used to fall back to an unrelated free rate, so what you heard didn't match the label).
- RETRIG now works in SYNC mode as well as FREE, and listens to the first track among the LFO's destinations (not only destination 1).
- The LFO page draws the wave with a moving playhead (recent history for S&H / random), and each destination shows a bar: the tick is where its knob is set, the bar is what it is receiving right now, and it turns red when the modulation is pushing it against the end of its range.
- Note: drum engines read their sound settings when each hit starts, so an LFO on a drum's sound knobs changes hit by hit. Level, pan, sends, inserts and the synth engines follow it continuously.
