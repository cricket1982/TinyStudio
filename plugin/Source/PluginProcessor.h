// TinyStudio plugin - audio processor: hosts the TinyStudio engine, follows the DAW's transport,
// main mix + 8 separate track outputs, MIDI in (play tracks) and MIDI out (what the sequencer plays).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "engine.h"
#include "Defs.h"
#include <memory>

/** Things the plugin keeps that the engine doesn't (or that have to be known before the audio thread runs). */
struct TrackExtras {
    int machine = 0;
    int insType[2] = {0, 0};
    juce::String samplePath;          // absolute path of the loaded sample ("" = none)
    std::vector<int> slices{0};
    float sliceSens = .6f;
    std::shared_ptr<juce::AudioBuffer<float>> preview;   // the loaded sample, for the waveform view (message thread only)
    double previewRate = 48000;
};

class TinyStudioProcessor : public juce::AudioProcessor {
public:
    TinyStudioProcessor();
    ~TinyStudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "TinyStudio"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    // ---------------------------------------------------------------- model helpers (message thread)
    Engine &engine() { return *eng; }
    TrackExtras extras[kTracks];
    int mfxType[4] = {0, 0, 0, 0};
    int sendType[2] = {0, 0};      // Airwindows effect on send A / send B
    juce::AudioProcessorValueTreeState params;

    void setMachine(int t, int machine, bool applyDefaults = true);
    void applyPatch(int t, int k);
    void setInsert(int t, int slot, int type, bool applyDefaults = true);
    void setMasterFx(int slot, int type, bool applyDefaults = true);
    void setSendFx(int slot, int type, bool applyDefaults = true);
    void defaultSends();
    static int fxByName(const juce::var &v);
    void setParam(int t, int i, float v) { eng->setParam(t, i, v); }
    float getParam(int t, int i) const { return eng->tracks[t].base[i]; }
    juce::String paramName(int t, int i) const;
    float paramDefault(int t, int i) const;
    juce::String formatParam(int t, int i, float v) const;
    juce::String masterParamName(int i) const;
    float masterParamDefault(int i) const;
    juce::String formatMasterParam(int i, float v) const;
    juce::String destName(int d) const;

    bool loadSample(int t, const juce::File &f, bool autoSlice = true);
    /** the audio files in the same folder as track t's sample, in name order */
    juce::Array<juce::File> sampleSiblings(int t) const;
    /** load the previous (-1) or next (+1) audio file from the same folder; wraps around */
    bool browseSample(int t, int dir);
    bool auditionOnBrowse = true;
    void setSlices(int t, std::vector<int> s);
    void sliceEven(int t, int count);
    void sliceTransients(int t, float sensitivity);

    void selectPattern(int p);
    void setMute(int t, bool m);
    void setRoute(int t, int r) { eng->route[t].store(r); }
    void initProject();
    /** start over: your saved default if there is one, otherwise the starter beat */
    void newProject();
    static juce::File defaultFile();
    static bool hasDefault();
    bool saveAsDefault();
    static bool clearDefault();
    juce::var toJson() const;
    void fromJson(const juce::var &v);
    bool importProjectFile(const juce::File &f, juce::String &err);
    bool exportProjectFile(const juce::File &f);

    // free-running mode (when not following the host) / transport for the UI
    std::atomic<bool> followHost{true};
    std::atomic<bool> midiOut{false};
    void freePlay(bool on);
    std::atomic<bool> hostPlaying{false};
    std::atomic<double> hostBpm{120.0};
    std::atomic<double> hostPpq{0.0};
    std::atomic<int> uiStepTrack{0};      // selected track (saved with the project, used by MIDI channels 9-16)
    juce::String projectName{"untitled"};

private:
    static BusesProperties makeBuses() {
        auto b = BusesProperties().withOutput("Main", juce::AudioChannelSet::stereo(), true);
        for (int t = 0; t < kTracks; ++t) b = b.withOutput("Track " + juce::String(t + 1), juce::AudioChannelSet::stereo(), true);
        return b;
    }
    std::unique_ptr<Engine> eng;
    juce::AudioFormatManager formats;
    juce::AudioBuffer<float> mainBuf;     // interleaved main mix from the engine
    std::vector<float> interleaved;
    juce::MidiBuffer midiOutBuf;
    struct PendingOff { int track, note; long long due; };
    std::vector<PendingOff> pendingOffs;
    long long blockStartFrame = 0;
    int hookBase = 0;
    int lastPatternParam = -1;
    double currentRate = 48000;
    static void trigHookStatic(void *user, int track, int frame, const TrigParams &tp, bool noteOff);
    void onTrig(int track, int frame, const TrigParams &tp, bool noteOff);
    std::atomic<float> *pDensity = nullptr, *pFill = nullptr, *pPattern = nullptr, *pDice = nullptr, *pSeed = nullptr, *pSwing = nullptr, *pBars = nullptr;
    std::atomic<float> *pMute[kTracks] = {}, *pTDens[kTracks] = {};
    bool lastMute[kTracks] = {};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TinyStudioProcessor)
};
