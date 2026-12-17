# TinyStudio VST3

TinyStudio as a plugin for Reaper (or any VST3 host on Windows). It's the same sound engine as the Android app, with
a desktop interface built around the sequencer: chance on every step, p-locks with their own chance, conditions,
repeatable "locked" dice, and a density control you can automate. Drums, synths, the Serge / West Coast voices,
Plaits, slicer, sampler and granular engines, per-track inserts, the send delay and reverb and master effects all
come along. Surge XT, song mode and the performance FX stay in the Android app.

## Installing

1. Copy the whole `TinyStudio.vst3` folder into `C:\Program Files\Common Files\VST3\`.
2. In Reaper: *Options > Preferences > Plug-ins > VST > Re-scan* (or just restart Reaper).
3. Insert it on a track like any instrument: *Instrument: TinyStudio (cricket1982)*.

It's 64-bit only.

## How it plays with Reaper

- **HOST SYNC** (the default): TinyStudio plays when Reaper plays. It follows Reaper's tempo, starts on the right step
  wherever you start playback, and stays in time when Reaper loops or you jump around. Pattern A bar 1 lines up with
  Reaper's bar 1.
- **FREE**: TinyStudio's own PLAY button runs it (still at Reaper's tempo). Handy for jamming without rolling the transport.
- **Patterns** A to H: click to switch. While playing, the change waits for the end of the current pattern (orange = queued).
  The **Pattern** parameter can be automated in Reaper, so you can arrange by drawing pattern changes on an automation lane.

## Tabs

- **SEQ**: the step grid and step editor. Underneath, **SOUND KNOBS** shows the selected track's knobs (so you can
  p-lock without switching tabs) and **ALL TRACKS** shows every track's steps.
- **SOUND**: engine, inserts and all the knobs. Sample engines get a sample panel here too: waveform, LOAD,
  **<** / **>** to step through the other samples in the same folder, AUDITION, and quick slicing.
- **SAMPLE**: deeper sample editing (slice markers, sensitivity, slices to steps, shuffle).
- **MOD / LFO**: the per-track mod matrix and arpeggiator, and the 4 global LFOs.
- **MIX** and **FX**: levels, sends, outputs, the send delay/reverb and the 4 master effects.

## Your own default

MENU > **Save as default for new instances** stores the current setup (patterns, sounds, samples, effects and settings).
New TinyStudio instances, and MENU > New project, then start from it. **Forget saved default** goes back to the
built-in starter beat. The file lives in `%APPDATA%\TinyStudio\default-project.tinystudio`.

## Outputs

- **Main** (pins 1-2): the full mix with the send delay, reverb, master FX chain, compressor and performance FX.
- **8 track outputs**: switch any track from **MAIN** to **OWN** (track list or MIX page). That track then leaves the
  main mix and comes out of its own stereo pair: track 1 = pins 3-4, track 2 = pins 5-6 ... track 8 = pins 17-18.
  Its delay/reverb sends still feed the main mix's effects.

In Reaper, either:
- click the plugin's **I/O** (routing) button and use *Build multichannel routing for output pins* (Reaper makes child
  tracks for you), or
- set the TinyStudio track to 18 channels and add receives on other tracks from channels 3/4, 5/6 and so on.

Then record the outputs (record mode: *output*) or render stems, and arrange the results like any audio.

## MIDI

- **MIDI in**: notes on channels 1-8 play tracks 1-8; channels 9-16 play the selected track. For the slicer, C4 = slice 1,
  C#4 = slice 2 and so on.
- **MIDI out** (MENU > MIDI out): everything the sequencer and arpeggiators play goes out as notes, channel = track number.
  Use it to drive other synths in Reaper, or record the MIDI to keep a happy accident as editable notes.

## Probability toolkit

Per step (right-click a step on the SEQ page to edit it):
- **Chance** (Shift-drag up/down on a step to set it straight from the grid).
- **Condition**: FILL / !FILL, PRE / !PRE (did this track's last roll pass?), NEI / !NEI (did the track above's?),
  1ST / !1ST, and A:B (play on the A-th of every B passes).
- **Vel +/-** and **Note +/-**: random velocity and pitch on every hit. On the slicer, Note +/- picks a nearby slice.
- **Ratchet**, **Micro** timing, **Length**, **Chord**.
- **P-locks** with their own **Lock %** and **Lock cond**, **EACH LOCK ROLLS** (every locked knob rolls separately)
  and **LOCK ONLY** (change the sound without playing a note).

Per track (SEQ toolbar): **EUCLID**, **SET ALL** (one chance for every step), **SCATTER** (loosen the off-beats),
**GHOSTS** (sprinkle quiet low-chance notes), **SOLID** (back to 100%), and **Trk density**.

Global (top bar):
- **Density**: thins out or fills in every chance step at once (100% steps never change). Automate it in Reaper to build and drop.
- **Dice LOCK**: with the dice locked, every roll depends only on where it is in the song. Loops repeat exactly, and
  rendering gives the same result as what you heard. **ROLL** picks a new seed. The repeat menu makes the same rolls come
  back every 1, 2, 4, 8 or 16 bars, or never (*Whole song*).

## Automatable parameters

Chance density, Density T1-T8, Fill, Pattern, Dice locked, Dice seed, Dice repeat, Swing, Mute T1-T8.
Everything else (patterns, sounds, p-locks, samples) is saved with the Reaper project.

## Projects and samples

- Everything is saved inside the Reaper project.
- MENU > **Import project** opens a project `.json` exported from the Android app (or from this plugin). Samples from
  the tablet don't come across: load them again on the SAMPLE page. Surge XT tracks become Poly Synth tracks.
- Samples are remembered by their file path, so keep them where they are (or load them again if you move them).

## Building it yourself

The engine is compiled straight from `../app/src/main/cpp`, so the app and the plugin share one engine.
JUCE 7.0.12 is downloaded automatically (or pass `-DJUCE_DIR=...`). It needs GCC (MinGW): Plaits uses GCC-only syntax,
so Visual Studio's compiler won't build it as-is.

**On Windows with MSYS2** (MinGW x64 shell):

```
pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja git
cd /c/dev/TinyStudio/plugin
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target TinyStudio_VST3
```

The plugin ends up in `build/TinyStudio_artefacts/Release/VST3/TinyStudio.vst3`.

**On Linux, for Windows** (what the release build uses):

```
sudo apt install mingw-w64 ninja-build libfreetype-dev libfontconfig1-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libasound2-dev
cmake -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-toolchain.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --target TinyStudio_VST3
```

**On GitHub**: the *Build VST3 (Windows)* workflow does the Linux cross-build. Run it from the Actions tab, or push a
tag like `vst-0.1` to get a zip attached to a release.

**Tests**: `cmake -B build -DTS_BUILD_TESTS=ON && cmake --build build --target TinyStudioTest`, then run
`TinyStudioTest` (it fakes Reaper's transport and checks timing, loops, outputs, MIDI, the dice and saving).

## Licence

GPL-3, like the app. Plaits is Mutable Instruments' code (MIT). JUCE is used under its GPL-3 licence.
