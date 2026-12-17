// TinyStudio plugin - editor: top bar, track list, page tabs
#pragma once
#include "PluginProcessor.h"
#include "Widgets.h"

/** UI state shared by all pages */
struct UiState {
    TinyStudioProcessor &proc;
    int track = 0;     // selected track
    int step = -1;     // step being edited (p-lock mode) on the edit pattern, -1 = none
    explicit UiState(TinyStudioProcessor &p) : proc(p) { track = p.uiStepTrack.load(); }
    Engine &eng() { return proc.engine(); }
    int editPattern() { return juce::jlimit(0, kPatterns - 1, eng().queuedPattern.load()); }
    Step *editStep() { return step >= 0 && step < kMaxSteps ? &eng().patterns[editPattern()].steps[track][step] : nullptr; }
    void selectTrack(int t) { track = juce::jlimit(0, kTracks - 1, t); step = -1; proc.uiStepTrack.store(track); }
    int machine() const { return proc.extras[track].machine; }
};

/** a p-lock aware knob for a parameter of the selected track */
std::unique_ptr<Knob> trackKnob(UiState &ui, int param);
/** a knob for a master parameter */
std::unique_ptr<Knob> masterKnob(UiState &ui, int param);
/** a knob bound to a host (automatable) parameter */
std::unique_ptr<Knob> hostKnob(TinyStudioProcessor &p, const juce::String &id, const juce::String &label);

struct Page : juce::Component {
    UiState &ui;
    explicit Page(UiState &u) : ui(u) {}
    virtual void tick() { repaint(); }
    virtual int contentHeight(int width) { (void)width; return 600; }
    void paint(juce::Graphics &g) override { g.fillAll(theme::bg); }
};

class TopBar;
class TrackList;

class TinyStudioEditor : public juce::AudioProcessorEditor, private juce::Timer, public juce::FileDragAndDropTarget {
public:
    explicit TinyStudioEditor(TinyStudioProcessor &);
    ~TinyStudioEditor() override;
    void paint(juce::Graphics &) override;
    void resized() override;
    void showPage(int i);
    void refreshAll();
    UiState ui;
    bool isInterestedInFileDrag(const juce::StringArray &files) override;
    void filesDropped(const juce::StringArray &files, int, int) override;
    bool keyPressed(const juce::KeyPress &k) override;
    // dialogs drawn inside the plugin window (separate pop-up windows can hide behind the host's plugin window)
    void showMessage(const juce::String &title, const juce::String &text);
    void confirm(const juce::String &title, const juce::String &text, const juce::String &okLabel, std::function<void()> onOk);
    void askText(const juce::String &title, const juce::String &initial, std::function<void(juce::String)> onOk);
private:
    std::unique_ptr<juce::Component> dialog;
    void closeDialog();
    void timerCallback() override;
    TinyStudioProcessor &proc;
    std::unique_ptr<TopBar> top;
    std::unique_ptr<TrackList> tracks;
    std::vector<std::unique_ptr<Btn>> tabs;
    std::vector<std::unique_ptr<Page>> pages;
    juce::Viewport view;
    int current = 0;
    juce::TooltipWindow tips{this, 600};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TinyStudioEditor)
};

// page factories (Pages.cpp)
std::unique_ptr<Page> makeSeqPage(UiState &);
std::unique_ptr<Page> makeSoundPage(UiState &);
std::unique_ptr<Page> makeModPage(UiState &);
std::unique_ptr<Page> makeSamplePage(UiState &);
std::unique_ptr<Page> makeMixPage(UiState &);
std::unique_ptr<Page> makeFxPage(UiState &);
std::unique_ptr<Page> makeLfoPage(UiState &);
std::unique_ptr<Page> makeSongPage(UiState &);
