// TinyStudio plugin - editor shell
#include "PluginEditor.h"

using namespace defs;

// ---------------------------------------------------------------- in-window dialog
class Dialog : public juce::Component {
public:
    Dialog(const juce::String &t, const juce::String &msg) : title(t), text(msg) { setWantsKeyboardFocus(true); }
    std::vector<std::unique_ptr<Btn>> buttons;
    std::unique_ptr<juce::TextEditor> field;
    std::function<void()> onEnter, onEscape;
    juce::Rectangle<int> box() const {
        const int w = juce::jmin(560, getWidth() - 40);
        const int lines = juce::jmax(1, juce::Font(14.f).getStringWidth(text) / (w - 40) + 1 + text.length() / 400 + juce::StringArray::fromLines(text).size() - 1);
        const int h = 60 + (text.isEmpty() ? 0 : juce::jmin(320, lines * 19 + 10)) + (field ? 40 : 0) + 50;
        return juce::Rectangle<int>(w, h).withCentre(getLocalBounds().getCentre());
    }
    void paint(juce::Graphics &g) override {
        g.fillAll(juce::Colours::black.withAlpha(.55f));
        auto b = box();
        g.setColour(theme::panel2); g.fillRoundedRectangle(b.toFloat(), 8.f);
        g.setColour(theme::panel3); g.drawRoundedRectangle(b.toFloat(), 8.f, 1.f);
        g.setColour(theme::text); g.setFont(theme::font(16.f, true));
        g.drawText(title, b.reduced(20, 14).withHeight(24), juce::Justification::centredLeft);
        g.setColour(theme::sub); g.setFont(theme::font(14.f));
        g.drawFittedText(text, b.reduced(20, 0).withTrimmedTop(48).withTrimmedBottom(50 + (field ? 40 : 0)), juce::Justification::topLeft, 20);
    }
    void resized() override {
        auto b = box().reduced(20, 12);
        auto row = b.removeFromBottom(34);
        for (int i = (int)buttons.size() - 1; i >= 0; --i) { buttons[(size_t)i]->setBounds(row.removeFromRight(130)); row.removeFromRight(8); }
        if (field) field->setBounds(b.removeFromBottom(46).withTrimmedBottom(10));
    }
    bool keyPressed(const juce::KeyPress &k) override {
        if (k == juce::KeyPress::escapeKey && onEscape) { onEscape(); return true; }
        if (k == juce::KeyPress::returnKey && onEnter) { onEnter(); return true; }
        return false;
    }
    void mouseDown(const juce::MouseEvent &) override {}
private:
    juce::String title, text;
};

void TinyStudioEditor::closeDialog() {
    if (!dialog) return;
    auto *d = dialog.release();
    d->setVisible(false);
    removeChildComponent(d);
    juce::MessageManager::callAsync([d] { delete d; });   // we may be inside one of its buttons' callbacks
}

static std::unique_ptr<Btn> dialogBtn(const juce::String &text, bool primary, std::function<void()> f) {
    auto b = std::make_unique<Btn>(text, std::move(f));
    b->isOn = [primary] { return primary; };
    b->colour = theme::accent;
    return b;
}

void TinyStudioEditor::showMessage(const juce::String &title, const juce::String &text) {
    closeDialog();
    auto d = std::make_unique<Dialog>(title, text);
    d->buttons.push_back(dialogBtn("OK", true, [this] { closeDialog(); }));
    d->onEnter = d->onEscape = [this] { closeDialog(); };
    for (auto &b : d->buttons) d->addAndMakeVisible(*b);
    addAndMakeVisible(*d); d->setBounds(getLocalBounds()); d->grabKeyboardFocus();
    dialog = std::move(d);
}

void TinyStudioEditor::confirm(const juce::String &title, const juce::String &text, const juce::String &okLabel, std::function<void()> onOk) {
    closeDialog();
    auto d = std::make_unique<Dialog>(title, text);
    d->buttons.push_back(dialogBtn("Cancel", false, [this] { closeDialog(); }));
    d->buttons.push_back(dialogBtn(okLabel, true, [this, onOk] { closeDialog(); onOk(); }));
    d->onEscape = [this] { closeDialog(); };
    d->onEnter = [this, onOk] { closeDialog(); onOk(); };
    for (auto &b : d->buttons) d->addAndMakeVisible(*b);
    addAndMakeVisible(*d); d->setBounds(getLocalBounds()); d->grabKeyboardFocus();
    dialog = std::move(d);
}

void TinyStudioEditor::askText(const juce::String &title, const juce::String &initial, std::function<void(juce::String)> onOk) {
    closeDialog();
    auto d = std::make_unique<Dialog>(title, juce::String());
    d->field = std::make_unique<juce::TextEditor>();
    auto *fe = d->field.get();
    fe->setText(initial); fe->setFont(theme::font(15.f)); fe->selectAll();
    fe->setColour(juce::TextEditor::backgroundColourId, theme::well); fe->setColour(juce::TextEditor::textColourId, theme::text);
    fe->setColour(juce::TextEditor::outlineColourId, theme::panel3); fe->setColour(juce::TextEditor::focusedOutlineColourId, theme::accent);
    auto ok = [this, fe, onOk] { auto t = fe->getText().trim(); closeDialog(); if (t.isNotEmpty()) onOk(t); };
    fe->onReturnKey = ok;
    fe->onEscapeKey = [this] { closeDialog(); };
    d->buttons.push_back(dialogBtn("Cancel", false, [this] { closeDialog(); }));
    d->buttons.push_back(dialogBtn("OK", true, ok));
    d->addAndMakeVisible(*fe);
    for (auto &b : d->buttons) d->addAndMakeVisible(*b);
    addAndMakeVisible(*d); d->setBounds(getLocalBounds());
    fe->grabKeyboardFocus();
    dialog = std::move(d);
}

// ---------------------------------------------------------------- knob factories
std::unique_ptr<Knob> trackKnob(UiState &ui, int i) {
    auto k = std::make_unique<Knob>();
    UiState *u = &ui;
    k->name = [u, i] { return u->proc.paramName(u->track, i); };
    k->get = [u, i] { if (auto *s = u->editStep()) if (s->lock[i] >= 0.f) return s->lock[i]; return u->proc.getParam(u->track, i); };
    k->set = [u, i](float v) { if (auto *s = u->editStep()) s->lock[i] = v; else u->proc.setParam(u->track, i, v); };
    k->fmt = [u, i](float v) { return u->proc.formatParam(u->track, i, v); };
    k->def = [u, i] { return u->proc.paramDefault(u->track, i); };
    k->lockState = [u, i] { auto *s = u->editStep(); return s ? (s->lock[i] >= 0.f ? 2 : 1) : 0; };
    k->clearLock = [u, i] { if (auto *s = u->editStep()) s->lock[i] = -1.f; };
    k->modValue = [u, i] { return u->eng().tracks[u->track].eff[i]; };
    k->colour = theme::track(ui.track);
    k->bipolar = (i >= 52 && i <= 59) || i == 13;
    k->setTooltip("Drag to turn (Shift = fine). Double-click: default. With a step selected in SEQ, turning writes a p-lock (yellow); right-click clears it.");
    return k;
}

std::unique_ptr<Knob> masterKnob(UiState &ui, int i) {
    auto k = std::make_unique<Knob>();
    UiState *u = &ui;
    k->name = [u, i] { return u->proc.masterParamName(i); };
    k->get = [u, i] { return u->eng().master[i]; };
    k->set = [u, i](float v) { u->eng().master[i] = v; };
    k->fmt = [u, i](float v) { return u->proc.formatMasterParam(i, v); };
    k->def = [u, i] { return u->proc.masterParamDefault(i); };
    k->colour = theme::teal;
    return k;
}

std::unique_ptr<Knob> hostKnob(TinyStudioProcessor &p, const juce::String &id, const juce::String &label) {
    auto k = std::make_unique<Knob>();
    auto *prm = p.params.getParameter(id);
    k->name = [label] { return label; };
    k->get = [prm] { return prm->getValue(); };
    k->set = [prm](float v) { prm->setValueNotifyingHost(v); };
    k->fmt = [prm](float v) { return prm->getText(v, 32); };
    k->def = [prm] { return prm->getDefaultValue(); };
    k->gestureBegin = [prm] { prm->beginChangeGesture(); };
    k->gestureEnd = [prm] { prm->endChangeGesture(); };
    return k;
}

static void setHostParam(TinyStudioProcessor &p, const juce::String &id, float plain) {
    if (auto *prm = p.params.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}
static float hostParam(TinyStudioProcessor &p, const juce::String &id) { return p.params.getRawParameterValue(id)->load(); }

// ---------------------------------------------------------------- top bar
class TopBar : public juce::Component {
public:
    TopBar(TinyStudioEditor &ed, UiState &u) : editor(ed), ui(u), proc(u.proc) {
        auto mk = [this](std::unique_ptr<juce::Component> c) { addAndMakeVisible(*c); owned.push_back(std::move(c)); return owned.back().get(); };
        sync = (Btn *)mk(std::make_unique<Btn>());
        sync->text = [this] { return proc.followHost.load() ? juce::String("HOST SYNC") : juce::String("FREE"); };
        sync->isOn = [this] { return proc.followHost.load(); };
        sync->colour = theme::green;
        sync->onClick = [this] { proc.followHost.store(!proc.followHost.load()); if (proc.followHost.load()) proc.freePlay(false); };
        sync->setTooltip("HOST SYNC: TinyStudio plays when Reaper plays, locked to its tempo, bars and loops.\nFREE: use TinyStudio's own play button (Reaper's tempo is still used).");
        play = (Btn *)mk(std::make_unique<Btn>());
        play->text = [this] { return proc.engine().playing.load() ? juce::String("STOP") : juce::String("PLAY"); };
        play->isOn = [this] { return proc.engine().playing.load(); };
        play->colour = theme::green;
        play->onClick = [this] { if (!proc.followHost.load()) proc.freePlay(!proc.engine().playing.load()); };
        play->setTooltip("Only in FREE mode. In HOST SYNC mode, start and stop Reaper instead.");
        for (int p = 0; p < kPatterns; ++p) {
            auto *b = (Btn *)mk(std::make_unique<Btn>());
            b->text = [p] { return juce::String::charToString((juce::juce_wchar)('A' + p)); };
            b->isOn = [this, p] { return ui.editPattern() == p || proc.engine().curPattern.load() == p; };
            b->colourFn = [this, p] { return proc.engine().curPattern.load() == p ? theme::accent : theme::orange; };
            b->onClick = [this, p] { proc.selectPattern(p); ui.step = -1; };
            b->setTooltip("Pattern " + juce::String::charToString((juce::juce_wchar)('A' + p)) + ". While playing, the change happens at the end of the current pattern (orange = queued). Automatable as 'Pattern'.");
            pats.push_back(b);
        }
        fill = (Btn *)mk(std::make_unique<Btn>());
        fill->text = [] { return juce::String("FILL"); };
        fill->isOn = [this] { return hostParam(proc, "fill") > .5f; };
        fill->colour = theme::lock;
        fill->onPress = [this](bool d) { if (!latchedFill) setHostParam(proc, "fill", d ? 1.f : 0.f); };
        fill->onRightClick = [this] { latchedFill = !latchedFill; setHostParam(proc, "fill", latchedFill ? 1.f : 0.f); };
        fill->setTooltip("Hold for fill (steps with the FILL condition play). Right-click latches it.");
        swing = (Knob *)mk(hostKnob(proc, "swing", "Swing"));
        swing->colour = theme::orange;
        dice = (Btn *)mk(std::make_unique<Btn>());
        dice->text = [] { return juce::String("LOCK"); };
        dice->isOn = [this] { return hostParam(proc, "dicelock") > .5f; };
        dice->colour = theme::lock;
        dice->onClick = [this] { setHostParam(proc, "dicelock", hostParam(proc, "dicelock") > .5f ? 0.f : 1.f); };
        dice->setTooltip("Dice lock: chance steps give the same result every time that part of the song plays (loops and renders repeat exactly). Off = new rolls every pass.");
        seed = (NumBox *)mk(std::make_unique<NumBox>());
        seed->lo = 1; seed->hi = 999; seed->def = 1;
        seed->get = [this] { return (int)hostParam(proc, "seed"); };
        seed->set = [this](int v) { setHostParam(proc, "seed", (float)v); };
        seed->fmt = [](int v) { return "#" + juce::String(v); };
        seed->setTooltip("Dice seed: each number is a different, repeatable set of rolls.");
        roll = (Btn *)mk(std::make_unique<Btn>());
        roll->text = [] { return juce::String("ROLL"); };
        roll->colour = theme::lock;
        roll->onClick = [this] {
            setHostParam(proc, "seed", (float)juce::Random::getSystemRandom().nextInt({1, 1000}));
            setHostParam(proc, "dicelock", 1.f);
        };
        roll->setTooltip("New seed (and lock it): a fresh set of rolls that then repeats.");
        bars = (Choice *)mk(std::make_unique<Choice>());
        bars->text = [this] { auto *p = proc.params.getParameter("dicebars"); return p->getCurrentValueAsText(); };
        bars->build = [this](juce::PopupMenu &m) {
            static const char *n[] = {"Whole song (never repeats)", "Every bar", "Every 2 bars", "Every 4 bars", "Every 8 bars", "Every 16 bars"};
            int cur = (int)hostParam(proc, "dicebars");
            for (int i = 0; i < 6; ++i) m.addItem(n[i], true, cur == i, [this, i] { setHostParam(proc, "dicebars", (float)i); });
        };
        bars->setTooltip("With the dice locked: how often the same rolls come back around.");
        density = (Knob *)mk(hostKnob(proc, "density", "Density"));
        density->colour = theme::lock; density->bipolar = true;
        density->setTooltip("Scales every chance step at once (100% steps never change). Left thins out, right fills in. Automate it in Reaper to build and drop.");
        menu = (Btn *)mk(std::make_unique<Btn>());
        menu->text = [] { return juce::String("MENU"); };
        menu->onClick = [this] { showMenu(); };
    }

    void showMenu() {
        juce::PopupMenu m;
        m.addSectionHeader("TinyStudio  -  " + proc.projectName);
        m.addItem("MIDI out: send what the sequencer plays (channel = track)", true, proc.midiOut.load(), [this] { proc.midiOut.store(!proc.midiOut.load()); });
        m.addSeparator();
        m.addItem("Import project (.json from the app or this plugin)...", [this] {
            chooser = std::make_unique<juce::FileChooser>("Import TinyStudio project", juce::File(), "*.json");
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser &fc) {
                auto f = fc.getResult(); if (!f.existsAsFile()) return;
                juce::String err;
                if (!proc.importProjectFile(f, err)) editor.showMessage("Import", err);
                ui.selectTrack(ui.track); editor.refreshAll();
            });
        });
        m.addItem("Export project (.json)...", [this] {
            chooser = std::make_unique<juce::FileChooser>("Export TinyStudio project", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(proc.projectName + ".json"), "*.json");
            chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this](const juce::FileChooser &fc) {
                auto f = fc.getResult(); if (f == juce::File()) return;
                proc.projectName = f.getFileNameWithoutExtension();
                proc.exportProjectFile(f.withFileExtension("json"));
            });
        });
        m.addItem("Rename project...", [this] {
            editor.askText("Rename project", proc.projectName, [this](juce::String n) { proc.projectName = n; });
        });
        m.addSeparator();
        const bool hasDef = TinyStudioProcessor::hasDefault();
        m.addItem(hasDef ? "New project (from your default)..." : "New project (clear everything)...", [this, hasDef] {
            editor.confirm("New project", hasDef ? "Replace everything with your saved default project?" : "Clear every pattern, sound, sample and setting and start again from the starter beat?",
                           hasDef ? "Load default" : "Clear everything",
                           [this] { proc.newProject(); ui.selectTrack(proc.uiStepTrack.load()); editor.refreshAll(); });
        });
        m.addItem("Save as default for new instances...", [this] {
            editor.confirm("Save as default", "New TinyStudio instances (and New project) will start exactly like this: patterns, sounds, samples, effects and settings.\n\n"
                           "Saved in " + TinyStudioProcessor::defaultFile().getFullPathName(), "Save default", [this] {
                if (!proc.saveAsDefault()) editor.showMessage("Save as default", "Couldn't write " + TinyStudioProcessor::defaultFile().getFullPathName());
                else editor.showMessage("Save as default", "Saved. New instances will open with this setup.");
            });
        });
        m.addItem("Forget saved default", hasDef, false, [this] {
            editor.confirm("Forget saved default", "New instances will open with the built-in starter beat again.", "Forget it", [this] { TinyStudioProcessor::clearDefault(); });
        });
        m.addItem("Panic (all notes off)", [this] { proc.engine().post({C_PANIC, 0, 0, 0, nullptr}); });
        m.addSeparator();
        m.addItem("How the outputs work...", [this] {
            editor.showMessage("Outputs",
                "Main (pins 1-2): the full mix with the send delay, reverb and master effects.\n\n"
                "Each track can be switched from MAIN to OWN in the track list or on the MIX page. An OWN track leaves the main mix "
                "and comes out of its own stereo output (Track 1 = pins 3-4, Track 2 = pins 5-6 ... Track 8 = pins 17-18). "
                "Its delay/reverb sends still feed the main mix.\n\n"
                "In Reaper: right-click the plugin's I/O button > 'Build multichannel routing for output pins', or route pins to child tracks.");
        });
        m.addItem("MIDI in...", [this] {
            editor.showMessage("MIDI in",
                "Notes on MIDI channels 1-8 play tracks 1-8 live.\nNotes on channels 9-16 play the selected track.\n\n"
                "For the slicer, note 60 = slice 1, 61 = slice 2 and so on.");
        });
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(menu));
    }

    void paint(juce::Graphics &g) override {
        g.fillAll(theme::panel);
        g.setColour(theme::text); g.setFont(theme::font(20.f, true));
        g.drawText("TinyStudio", 12, 0, 140, getHeight(), juce::Justification::centredLeft);
        auto &e = proc.engine();
        const double bpm = proc.followHost.load() ? proc.hostBpm.load() : (double)e.bpm.load();
        g.setFont(theme::font(13.f, true)); g.setColour(theme::text);
        g.drawText(juce::String(bpm, 1) + " BPM", infoArea.withHeight(infoArea.getHeight() / 2), juce::Justification::centredLeft);
        auto ia = infoArea2;
        const double pos = e.songPosNow();
        const long long bar = (long long)std::floor(pos / 16.0) + 1, beat = (long long)std::floor(std::fmod(std::max(0.0, pos), 16.0) / 4.0) + 1;
        g.setColour(theme::sub); g.setFont(theme::font(12.f));
        juce::String st = e.playing.load() ? ("bar " + juce::String(bar) + "." + juce::String(beat)) : juce::String("stopped");
        if (e.songMode.load()) st << "  song row " << (e.songRow.load() + 1);
        g.drawText(st, ia, juce::Justification::centredLeft);
        g.setColour(theme::sub); g.setFont(theme::font(11.f, true));
        g.drawText("DICE", diceLabel, juce::Justification::centred);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(6, 10);
        r.removeFromLeft(130);
        sync->setBounds(r.removeFromLeft(86)); r.removeFromLeft(4);
        play->setBounds(r.removeFromLeft(56)); r.removeFromLeft(8);
        infoArea = r.removeFromLeft(118); infoArea2 = infoArea.withTrimmedTop(infoArea.getHeight() / 2);
        menu->setBounds(r.removeFromRight(60)); r.removeFromRight(8);
        density->setBounds(r.removeFromRight(64).expanded(0, 6)); r.removeFromRight(4);
        bars->setBounds(r.removeFromRight(100).reduced(0, 12)); r.removeFromRight(3);
        roll->setBounds(r.removeFromRight(48)); r.removeFromRight(3);
        seed->setBounds(r.removeFromRight(52).reduced(0, 10)); r.removeFromRight(3);
        dice->setBounds(r.removeFromRight(50)); r.removeFromRight(2);
        diceLabel = r.removeFromRight(34);
        r.removeFromRight(8);
        swing->setBounds(r.removeFromRight(60).expanded(0, 6)); r.removeFromRight(6);
        fill->setBounds(r.removeFromRight(50)); r.removeFromRight(8);
        const int pw = juce::jmin(34, (r.getWidth()) / 8);
        for (auto *b : pats) { b->setBounds(r.removeFromLeft(pw)); }
    }
    void tick() {
        play->setEnabled(!proc.followHost.load());
        repaint();
        for (auto &c : owned) c->repaint();
    }
private:
    TinyStudioEditor &editor;
    UiState &ui;
    TinyStudioProcessor &proc;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Btn *> pats;
    Btn *sync, *play, *fill, *dice, *roll, *menu;
    Knob *swing, *density;
    NumBox *seed; Choice *bars;
    juce::Rectangle<int> infoArea, infoArea2, diceLabel;
    bool latchedFill = false;
    std::unique_ptr<juce::FileChooser> chooser;
};

// ---------------------------------------------------------------- track list
class TrackList : public juce::Component, public juce::SettableTooltipClient {
public:
    TrackList(TinyStudioEditor &ed, UiState &u) : editor(ed), ui(u) {
        setTooltip("Click a track to select it.  M = mute (automatable), S = solo, MAIN/OWN = which output it comes out of.");
    }
    juce::Rectangle<int> row(int t) const { int h = getHeight() / kTracks; return {0, t * h, getWidth(), h}; }
    void boxes(int t, juce::Rectangle<int> &m, juce::Rectangle<int> &s, juce::Rectangle<int> &o) const {
        auto r = row(t).reduced(6, 0);
        auto b = r.withTrimmedTop(r.getHeight() - 26).withTrimmedBottom(6);
        o = b.removeFromRight(50); b.removeFromRight(4);
        s = b.removeFromRight(24); b.removeFromRight(4);
        m = b.removeFromRight(24);
    }
    void paint(juce::Graphics &g) override {
        g.fillAll(theme::panel);
        auto &e = ui.eng();
        for (int t = 0; t < kTracks; ++t) {
            auto r = row(t);
            const bool sel = t == ui.track;
            g.setColour(sel ? theme::panel3 : theme::panel); g.fillRect(r.reduced(0, 1));
            g.setColour(theme::track(t)); g.fillRect(r.getX(), r.getY() + 3, sel ? 6 : 3, r.getHeight() - 6);
            const int tc = e.tracks[t].trigCount.load();
            if (tc != lastTrig[t]) { lastTrig[t] = tc; flash[t] = 1.f; }
            if (flash[t] > 0.02f) { g.setColour(theme::track(t).withAlpha(flash[t] * .8f)); g.fillEllipse((float)r.getRight() - 16.f, (float)r.getY() + 9.f, 8.f, 8.f); }
            flash[t] *= .75f;
            const int m = ui.proc.extras[t].machine;
            g.setColour(theme::text); g.setFont(theme::font(13.f, true));
            g.drawText(juce::String(t + 1) + "  " + machines()[(size_t)m].name, r.getX() + 12, r.getY() + 4, r.getWidth() - 34, 18, juce::Justification::centredLeft);
            juce::String sub = machines()[(size_t)m].shortName;
            if (usesSample(m)) { auto p = ui.proc.extras[t].samplePath; sub = p.isEmpty() ? juce::String("no sample") : juce::File(p).getFileNameWithoutExtension(); }
            g.setColour(theme::sub); g.setFont(theme::font(11.f));
            g.drawText(sub, r.getX() + 12, r.getY() + 21, r.getWidth() - 20, 14, juce::Justification::centredLeft);
            // peak meter
            float pk = juce::jlimit(0.f, 1.f, e.tracks[t].peak.load());
            g.setColour(theme::well); g.fillRect(r.getX() + 12, r.getBottom() - 30, 60, 4);
            g.setColour(theme::track(t)); g.fillRect(r.getX() + 12, r.getBottom() - 30, juce::roundToInt(60 * std::sqrt(pk)), 4);
            juce::Rectangle<int> mb, sb, ob; boxes(t, mb, sb, ob);
            auto box = [&](juce::Rectangle<int> b, juce::String txt, bool on, juce::Colour c) {
                g.setColour(on ? c : theme::panel2); g.fillRoundedRectangle(b.toFloat(), 3.f);
                g.setColour(on ? juce::Colours::black : theme::sub); g.setFont(theme::font(11.f, true));
                g.drawText(txt, b, juce::Justification::centred);
            };
            box(mb, "M", e.tracks[t].mute.load(), theme::red);
            box(sb, "S", e.tracks[t].solo.load(), theme::lock);
            box(ob, e.route[t].load() ? "OWN " + juce::String(t + 1) : juce::String("MAIN"), e.route[t].load() == 1, theme::teal);
        }
    }
    void mouseDown(const juce::MouseEvent &ev) override {
        const int t = juce::jlimit(0, kTracks - 1, ev.y / juce::jmax(1, getHeight() / kTracks));
        juce::Rectangle<int> mb, sb, ob; boxes(t, mb, sb, ob);
        auto &e = ui.eng();
        if (mb.contains(ev.getPosition())) ui.proc.setMute(t, !e.tracks[t].mute.load());
        else if (sb.contains(ev.getPosition())) e.tracks[t].solo.store(!e.tracks[t].solo.load());
        else if (ob.contains(ev.getPosition())) ui.proc.setRoute(t, e.route[t].load() ? 0 : 1);
        else if (t != ui.track) { ui.selectTrack(t); editor.refreshAll(); }
        repaint();
    }
private:
    TinyStudioEditor &editor;
    UiState &ui;
    int lastTrig[kTracks] = {};
    float flash[kTracks] = {};
};

// ---------------------------------------------------------------- editor
static const char *kTabNames[] = {"SEQ", "SOUND", "SAMPLE", "MOD / LFO", "MIX", "FX"};

TinyStudioEditor::TinyStudioEditor(TinyStudioProcessor &p) : AudioProcessorEditor(&p), ui(p), proc(p) {
    top = std::make_unique<TopBar>(*this, ui);
    tracks = std::make_unique<TrackList>(*this, ui);
    addAndMakeVisible(*top); addAndMakeVisible(*tracks);
    pages.push_back(makeSeqPage(ui)); pages.push_back(makeSoundPage(ui)); pages.push_back(makeSamplePage(ui)); pages.push_back(makeModPage(ui));
    pages.push_back(makeMixPage(ui)); pages.push_back(makeFxPage(ui));
    for (int i = 0; i < (int)pages.size(); ++i) {
        auto b = std::make_unique<Btn>();
        b->text = [i] { return juce::String(kTabNames[i]); };
        b->isOn = [this, i] { return current == i; };
        b->colour = theme::text;
        b->onClick = [this, i] { showPage(i); };
        addAndMakeVisible(*b); tabs.push_back(std::move(b));
    }
    view.setScrollBarsShown(true, false);
    view.setScrollBarThickness(10);
    addAndMakeVisible(view);
    setResizable(true, true);
    setResizeLimits(1000, 640, 2400, 1600);
    setSize(1280, 820);
    showPage(0);
    setWantsKeyboardFocus(true);
    startTimerHz(30);
}

TinyStudioEditor::~TinyStudioEditor() { stopTimer(); view.setViewedComponent(nullptr, false); }

void TinyStudioEditor::showPage(int i) {
    current = juce::jlimit(0, (int)pages.size() - 1, i);
    view.setViewedComponent(pages[(size_t)current].get(), false);
    resized();
    for (auto &t : tabs) t->repaint();
}

void TinyStudioEditor::refreshAll() {
    for (auto &p : pages) p->tick();
    resized();
    repaint();
}

void TinyStudioEditor::paint(juce::Graphics &g) { g.fillAll(theme::bg); }

void TinyStudioEditor::resized() {
    if (dialog) dialog->setBounds(getLocalBounds());
    auto r = getLocalBounds();
    top->setBounds(r.removeFromTop(74));
    tracks->setBounds(r.removeFromLeft(210));
    auto tabRow = r.removeFromTop(34).reduced(6, 4);
    const int tw = juce::jmin(110, tabRow.getWidth() / juce::jmax(1, (int)tabs.size()));
    for (auto &t : tabs) t->setBounds(tabRow.removeFromLeft(tw).reduced(2, 0));
    view.setBounds(r);
    auto *pg = pages[(size_t)current].get();
    const int w = view.getMaximumVisibleWidth();
    pg->setSize(w, juce::jmax(view.getHeight(), pg->contentHeight(w)));
}

void TinyStudioEditor::timerCallback() {
    proc.engine().freeRetired();
    top->tick();
    tracks->repaint();
    auto *pg = pages[(size_t)current].get();
    pg->tick();
    const int w = view.getMaximumVisibleWidth();
    const int h = juce::jmax(view.getHeight(), pg->contentHeight(w));
    if (pg->getHeight() != h || pg->getWidth() != w) pg->setSize(w, h);
}

bool TinyStudioEditor::isInterestedInFileDrag(const juce::StringArray &files) {
    for (auto &f : files) if (f.endsWithIgnoreCase(".wav") || f.endsWithIgnoreCase(".aif") || f.endsWithIgnoreCase(".aiff") || f.endsWithIgnoreCase(".flac")
                               || f.endsWithIgnoreCase(".mp3") || f.endsWithIgnoreCase(".ogg") || f.endsWithIgnoreCase(".json")) return true;
    return false;
}

void TinyStudioEditor::filesDropped(const juce::StringArray &files, int, int) {
    if (files.isEmpty()) return;
    juce::File f(files[0]);
    if (f.hasFileExtension("json")) { juce::String err; if (!proc.importProjectFile(f, err)) showMessage("Import", err); refreshAll(); return; }
    if (!usesSample(ui.machine())) proc.setMachine(ui.track, 9);
    if (!proc.loadSample(ui.track, f)) showMessage("Sample", "Couldn't read " + f.getFileName());
    showPage(2);
    refreshAll();
}

bool TinyStudioEditor::keyPressed(const juce::KeyPress &k) {
    if (k == juce::KeyPress::escapeKey && ui.step >= 0) { ui.step = -1; refreshAll(); return true; }
    return false;
}

juce::AudioProcessorEditor *TinyStudioProcessor::createEditor() { return new TinyStudioEditor(*this); }
