// TinyStudio plugin - pages: SEQ, SOUND, MOD/ARP, SAMPLE, MIX, FX, LFO, SONG
#include "PluginEditor.h"

using namespace defs;

namespace {

juce::String patName(int p) { return juce::String::charToString((juce::juce_wchar)('A' + p)); }

/** a label line */
void drawHint(juce::Graphics &g, juce::Rectangle<int> r, const juce::String &s, juce::Colour c = theme::sub, float size = 12.f) {
    g.setColour(c); g.setFont(theme::font(size)); g.drawFittedText(s, r, juce::Justification::centredLeft, 2);
}

std::unique_ptr<Btn> btn(juce::String text, std::function<void()> click, juce::String tip = {}) {
    auto b = std::make_unique<Btn>(text, std::move(click));
    if (tip.isNotEmpty()) b->setTooltip(tip);
    return b;
}

// ======================================================================== SEQ
struct Clip { Step steps[kMaxSteps]; int len = 16; bool full = false; };
Clip gClip;

class StepGrid : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit StepGrid(UiState &u) : ui(u) {
        setTooltip("Click: step on/off (drag to paint).  Shift-drag up/down on a step: its chance.  "
                   "Right-click (or Alt-click): edit the step and p-lock knobs.");
    }
    int len() { return juce::jlimit(1, kMaxSteps, (int)ui.eng().patterns[ui.editPattern()].length[ui.track]); }
    int cols() const { return 16; }
    float cellW() const { return (float)getWidth() / 16.f; }
    float cellH() const { return juce::jlimit(34.f, 60.f, cellW() * .78f); }
    int heightFor(int w) { float cw = (float)w / 16.f; float ch = juce::jlimit(34.f, 60.f, cw * .78f); int rows = (len() + 15) / 16; return (int)(rows * ch) + 2; }
    juce::Rectangle<float> cell(int i) const { int c = i % 16, r = i / 16; return {c * cellW(), r * cellH(), cellW(), cellH()}; }
    int hit(juce::Point<int> p) { int c = (int)(p.x / cellW()), r = (int)(p.y / cellH()); int i = r * 16 + c; return (c >= 0 && c < 16 && i >= 0 && i < len()) ? i : -1; }

    void paint(juce::Graphics &g) override {
        auto &e = ui.eng();
        const Pattern &P = e.patterns[ui.editPattern()];
        const int n = len(), t = ui.track;
        const juce::Colour tc = theme::track(t);
        const bool playingHere = e.playing.load() && e.curPattern.load() == ui.editPattern();
        const int cur = playingHere ? e.tracks[t].curStep.load() : -1;
        const bool slicer = ui.machine() == 9;
        for (int i = 0; i < n; ++i) {
            auto r = cell(i).reduced(2.f);
            const Step &s = P.steps[t][i];
            bool locks = false; for (float l : s.lock) locks |= l >= 0.f;
            const bool lockOnly = (s.lflags & 2) != 0;
            const bool beat = (i % 4) == 0;
            g.setColour(beat ? theme::panel3 : theme::panel2); g.fillRoundedRectangle(r, 4.f);
            if (s.on && !lockOnly) {
                const float v = .45f + .55f * (s.vel / 127.f);
                if (s.prob >= 100) { g.setColour(tc.withMultipliedBrightness(v)); g.fillRoundedRectangle(r, 4.f); }
                else {
                    g.setColour(tc.withAlpha(.22f)); g.fillRoundedRectangle(r, 4.f);
                    auto fr = r.withTrimmedTop(r.getHeight() * (1.f - s.prob / 100.f));
                    g.setColour(tc.withMultipliedBrightness(v).withAlpha(.9f)); g.fillRoundedRectangle(fr, 4.f);
                    g.setColour(theme::text); g.setFont(theme::font(11.f, true));
                    g.drawText(juce::String((int)s.prob) + "%", r.withTrimmedTop(r.getHeight() * .45f), juce::Justification::centred);
                }
            }
            if (lockOnly) {
                g.setColour(theme::lock); g.drawRoundedRectangle(r.reduced(1.f), 4.f, 1.5f);
                g.setFont(theme::font(10.f, true)); g.drawText("LOCK", r, juce::Justification::centred);
            }
            g.setFont(theme::font(10.f));
            if (s.cond) { g.setColour(s.on ? juce::Colours::black : theme::sub); g.drawText(conditions()[s.cond], r.reduced(3.f, 1.f), juce::Justification::topLeft); }
            else if (!s.on) { g.setColour(theme::dim); g.drawText(juce::String(i + 1), r.reduced(3.f, 1.f), juce::Justification::topLeft); }
            if (s.on && slicer) { g.setColour(juce::Colours::black); g.drawText("S" + juce::String(s.note % 64 + 1), r.reduced(3.f, 1.f), juce::Justification::topRight); }
            if (s.ratchet > 1) {
                g.setColour(s.on ? juce::Colours::black : theme::sub);
                for (int k = 0; k < s.ratchet; ++k) g.fillRect(r.getRight() - 5.f - k * 4.f, r.getBottom() - 7.f, 2.f, 4.f);
            }
            if (locks) {
                const bool chance = s.lprob < 100 || s.lcond != 0;
                g.setColour(theme::lock); g.fillEllipse(r.getX() + 4.f, r.getBottom() - 10.f, 7.f, 7.f);
                if (chance) { g.setColour(theme::orange.darker(.4f)); g.fillEllipse(r.getX() + 6.f, r.getBottom() - 8.f, 3.f, 3.f); }
            }
            if (s.micro != 0) {
                g.setColour(s.on ? juce::Colours::black : theme::sub);
                float x = r.getCentreX() + s.micro / 12.f * r.getWidth() * .4f;
                g.fillRect(x - 1.f, r.getBottom() - 4.f, 2.f, 3.f);
            }
            if (i == cur) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(r, 4.f, 2.f); }
            if (i == ui.step) { g.setColour(theme::lock); g.drawRoundedRectangle(r.expanded(1.f), 5.f, 3.f); }
        }
    }
    Step &stepAt(int i) { return ui.eng().patterns[ui.editPattern()].steps[ui.track][i]; }
    void mouseDown(const juce::MouseEvent &ev) override {
        const int i = hit(ev.getPosition()); if (i < 0) return;
        mode = 0;
        if (ev.mods.isPopupMenu() || ev.mods.isAltDown()) { ui.step = ui.step == i ? -1 : i; if (onSelect) onSelect(); repaint(); return; }
        Step &s = stepAt(i);
        if (ev.mods.isShiftDown()) {   // chance drag
            if (!s.on) { s.on = 1; prepNote(i, s); }
            mode = 2; dragStep = i; startProb = s.prob; repaint(); return;
        }
        paintOn = !s.on; mode = 1;
        apply(i);
    }
    void mouseDrag(const juce::MouseEvent &ev) override {
        if (mode == 2) {
            Step &s = stepAt(dragStep);
            s.prob = (uint8_t)juce::jlimit(1, 100, startProb - ev.getDistanceFromDragStartY() / 2);
            repaint(); return;
        }
        if (mode == 1) { const int i = hit(ev.getPosition()); if (i >= 0) apply(i); }
    }
    void mouseUp(const juce::MouseEvent &) override { mode = 0; }
    void apply(int i) {
        Step &s = stepAt(i);
        if ((s.on != 0) == paintOn) return;
        s.on = paintOn ? 1 : 0;
        if (paintOn) prepNote(i, s);
        repaint();
    }
    void prepNote(int i, Step &s) {
        if (ui.machine() == 9) s.note = (uint8_t)(i % juce::jmax(1, (int)ui.proc.extras[ui.track].slices.size()));
    }
    std::function<void()> onSelect;
private:
    UiState &ui;
    int mode = 0, dragStep = -1, startProb = 100;
    bool paintOn = true;
};

class Overview : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit Overview(UiState &u) : ui(u) { setTooltip("All tracks. Click a step to switch it on/off, click a track name to select it."); }
    std::function<void()> onTrack;
    static constexpr int labelW = 70;
    int shown() { int m = 16; auto &P = ui.eng().patterns[ui.editPattern()]; for (int t = 0; t < kTracks; ++t) m = juce::jmax(m, (int)P.length[t]); return juce::jmin(m, 64); }
    void paint(juce::Graphics &g) override {
        auto &e = ui.eng(); const Pattern &P = e.patterns[ui.editPattern()];
        const int n = shown(); const float rh = (float)getHeight() / kTracks, cw = (float)(getWidth() - labelW) / n;
        const bool here = e.playing.load() && e.curPattern.load() == ui.editPattern();
        for (int t = 0; t < kTracks; ++t) {
            const float y = t * rh;
            g.setColour(t == ui.track ? theme::panel3 : theme::panel); g.fillRect(0.f, y + 1.f, (float)getWidth(), rh - 2.f);
            g.setColour(theme::track(t)); g.setFont(theme::font(11.f, t == ui.track));
            g.drawText(juce::String(t + 1) + " " + machines()[(size_t)ui.proc.extras[t].machine].shortName, 6, (int)y, labelW - 8, (int)rh, juce::Justification::centredLeft);
            const int len = juce::jlimit(1, kMaxSteps, (int)P.length[t]);
            const int cur = here ? e.tracks[t].curStep.load() : -1;
            for (int i = 0; i < n; ++i) {
                juce::Rectangle<float> r(labelW + i * cw + 1.f, y + 3.f, cw - 2.f, rh - 6.f);
                if (i >= len) { g.setColour(theme::bg); g.fillRect(r); continue; }
                const Step &s = P.steps[t][i];
                g.setColour(s.on ? theme::track(t).withAlpha(s.prob < 100 ? .25f + .6f * s.prob / 100.f : 1.f) : ((i % 4) == 0 ? theme::panel3 : theme::panel2));
                g.fillRect(r);
                if (i == cur) { g.setColour(juce::Colours::white); g.drawRect(r, 1.5f); }
            }
        }
    }
    void mouseDown(const juce::MouseEvent &ev) override {
        const float rh = (float)getHeight() / kTracks;
        const int t = juce::jlimit(0, kTracks - 1, (int)(ev.y / rh));
        if (ev.x < labelW) { ui.selectTrack(t); if (onTrack) onTrack(); return; }
        const int n = shown(); const float cw = (float)(getWidth() - labelW) / n;
        const int i = (int)((ev.x - labelW) / cw);
        auto &P = ui.eng().patterns[ui.editPattern()];
        if (i < 0 || i >= P.length[t]) return;
        Step &s = P.steps[t][i];
        s.on = s.on ? 0 : 1;
        if (s.on && ui.proc.extras[t].machine == 9) s.note = (uint8_t)(i % juce::jmax(1, (int)ui.proc.extras[t].slices.size()));
        repaint();
    }
private:
    UiState &ui;
};

class SeqPage : public Page {
public:
    explicit SeqPage(UiState &u) : Page(u), grid(u), overview(u) {
        addAndMakeVisible(grid); addAndMakeVisible(overview);
        grid.onSelect = [this] { repaint(); };
        overview.onTrack = [this] { if (auto *ed = findParentComponentOfClass<TinyStudioEditor>()) ed->refreshAll(); };
        auto P = [this]() -> Pattern & { return ui.eng().patterns[ui.editPattern()]; };
        // ---- tools
        auto *len = tool(std::make_unique<NumBox>());
        len->label = "Length"; len->lo = 1; len->hi = kMaxSteps; len->def = 16; len->pixelsPerStep = 4;
        len->get = [this, P] { return (int)P().length[ui.track]; };
        len->set = [this, P](int v) { P().length[ui.track] = (uint8_t)v; if (ui.step >= v) ui.step = -1; };
        len->setTooltip("Steps in this track's pattern (1-128). Tracks can have different lengths for polymeters.");
        auto *res = tool(std::make_unique<Choice>());
        res->label = "Step size";
        res->text = [this, P] { return resNames()[(size_t)juce::jlimit(0, 2, (int)P().res[ui.track])]; };
        res->build = [this, P](juce::PopupMenu &m) { for (int i = 0; i < 3; ++i) m.addItem(resNames()[(size_t)i], true, P().res[ui.track] == i, [this, P, i] { P().res[ui.track] = (uint8_t)i; }); };
        tool(btn("CLEAR", [this, P] { for (auto &s : P().steps[ui.track]) s = Step(); ui.step = -1; }, "Clear every step of this track (in this pattern)."));
        tool(btn("<", [this, P] { rotate(P(), -1); }, "Shift the steps one to the left."));
        tool(btn(">", [this, P] { rotate(P(), 1); }, "Shift the steps one to the right."));
        tool(btn("COPY", [this, P] { std::copy(std::begin(P().steps[ui.track]), std::end(P().steps[ui.track]), gClip.steps); gClip.len = P().length[ui.track]; gClip.full = true; }, "Copy this track's steps."));
        tool(btn("PASTE", [this, P] { if (!gClip.full) return; std::copy(std::begin(gClip.steps), std::end(gClip.steps), P().steps[ui.track]); P().length[ui.track] = (uint8_t)gClip.len; }, "Paste onto this track."));
        auto *hits = tool(std::make_unique<NumBox>());
        hits->label = "Hits"; hits->lo = 0; hits->hi = kMaxSteps; hits->def = 5;
        hits->get = [this] { return eHits; }; hits->set = [this](int v) { eHits = v; };
        auto *rot = tool(std::make_unique<NumBox>());
        rot->label = "Rotate"; rot->lo = 0; rot->hi = kMaxSteps - 1; rot->def = 0;
        rot->get = [this] { return eRot; }; rot->set = [this](int v) { eRot = v; };
        tool(btn("EUCLID", [this, P] {
            auto &p = P(); const int n = juce::jlimit(1, kMaxSteps, (int)p.length[ui.track]); const int k = juce::jmin(eHits, n);
            for (int i = 0; i < n; ++i) {
                const bool on = k > 0 && (((i + eRot) % n) * k) % n < k;
                Step &s = p.steps[ui.track][i]; s.on = on ? 1 : 0;
                if (on && ui.machine() == 9) s.note = (uint8_t)(i % juce::jmax(1, (int)ui.proc.extras[ui.track].slices.size()));
            }
        }, "Spread 'Hits' steps as evenly as possible over the track's length (Euclidean rhythm), turned by 'Rotate'. Keeps each step's chance and locks."));
        auto *ch = tool(std::make_unique<NumBox>());
        ch->label = "Chance"; ch->lo = 1; ch->hi = 100; ch->def = 50; ch->pixelsPerStep = 2;
        ch->get = [this] { return chance; }; ch->set = [this](int v) { chance = v; };
        ch->fmt = [](int v) { return juce::String(v) + "%"; };
        tool(btn("SET ALL", [this, P] { for (int i = 0; i < kMaxSteps; ++i) { auto &s = P().steps[ui.track][i]; if (s.on) s.prob = (uint8_t)chance; } },
            "Give every step that's on this chance."));
        tool(btn("SCATTER", [this, P] {
            auto &r = juce::Random::getSystemRandom();
            for (int i = 0; i < kMaxSteps; ++i) { auto &s = P().steps[ui.track][i]; if (s.on && s.prob < 100) s.prob = (uint8_t)juce::jlimit(5, 99, chance + r.nextInt({-30, 31})); }
            for (int i = 0; i < P().length[ui.track]; ++i) { auto &s = P().steps[ui.track][i]; if (s.on && s.prob >= 100 && (i % 4) != 0 && r.nextFloat() < .5f) s.prob = (uint8_t)juce::jlimit(5, 99, chance + r.nextInt({-30, 31})); }
        }, "Loosen the groove: off-beat steps get chances around 'Chance' (downbeats stay solid)."));
        tool(btn("GHOSTS", [this, P] {
            auto &r = juce::Random::getSystemRandom(); auto &p = P();
            for (int i = 0; i < p.length[ui.track]; ++i) {
                auto &s = p.steps[ui.track][i];
                if (!s.on && r.nextFloat() < .4f) { s.on = 1; s.prob = (uint8_t)juce::jlimit(5, 60, chance / 2 + r.nextInt({-10, 11})); s.vel = (uint8_t)r.nextInt({40, 80}); if (ui.machine() == 9) s.note = (uint8_t)(i % juce::jmax(1, (int)ui.proc.extras[ui.track].slices.size())); }
            }
        }, "Sprinkle quiet, low-chance ghost notes into empty steps."));
        tool(btn("SOLID", [this, P] { for (auto &s : P().steps[ui.track]) s.prob = 100; }, "Back to 100% on every step."));
        {
            auto k = std::make_unique<Knob>();
            auto prm = [this] { return ui.proc.params.getParameter("tdens" + juce::String(ui.track + 1)); };
            k->name = [] { return juce::String("Trk density"); };
            k->get = [prm] { return prm()->getValue(); };
            k->set = [prm](float v) { prm()->setValueNotifyingHost(v); };
            k->fmt = [prm](float v) { return prm()->getText(v, 20); };
            k->def = [] { return .5f; };
            k->gestureBegin = [prm] { prm()->beginChangeGesture(); };
            k->gestureEnd = [prm] { prm()->endChangeGesture(); };
            k->bipolar = true; k->colour = theme::lock;
            k->setTooltip("This track's chance density (adds to the global Density). Automatable in Reaper as 'Density T1-8'.");
            tool(std::move(k));
        }

        // ---- step editor
        auto nb = [this](juce::String label, int lo, int hi, int def, std::function<int(Step &)> g, std::function<void(Step &, int)> s, std::function<juce::String(int)> f = nullptr) {
            auto b = std::make_unique<NumBox>();
            b->label = label; b->lo = lo; b->hi = hi; b->def = def; b->fmt = f;
            b->get = [this, g] { auto *st = ui.editStep(); return st ? g(*st) : 0; };
            b->set = [this, s](int v) { if (auto *st = ui.editStep()) s(*st, v); };
            return ed(std::move(b));
        };
        nb("Velocity", 1, 127, 100, [](Step &s) { return (int)s.vel; }, [](Step &s, int v) { s.vel = (uint8_t)v; });
        nb("Chance", 0, 100, 100, [](Step &s) { return (int)s.prob; }, [](Step &s, int v) { s.prob = (uint8_t)v; }, [](int v) { return juce::String(v) + "%"; })->pixelsPerStep = 2;
        auto *cond = ed(std::make_unique<Choice>());
        cond->label = "Condition";
        cond->text = [this] { auto *s = ui.editStep(); return s ? conditions()[s->cond] : juce::String("-"); };
        cond->build = [this](juce::PopupMenu &m) { condMenu(m, false); };
        cond->setTooltip("FILL: only while FILL is held.  PRE: only if this track's last roll passed.  NEI: if the previous track's last roll passed.  1ST: first pass only.  A:B: on the A-th of every B passes.");
        nb("Ratchet", 1, 8, 1, [](Step &s) { return (int)s.ratchet; }, [](Step &s, int v) { s.ratchet = (uint8_t)v; }, [](int v) { return v == 1 ? juce::String("-") : "x" + juce::String(v); })->pixelsPerStep = 10;
        nb("Micro", -12, 12, 0, [](Step &s) { return (int)s.micro; }, [](Step &s, int v) { s.micro = (int8_t)v; }, [](int v) { return v == 0 ? juce::String("0") : (v > 0 ? "+" : "") + juce::String(v) + "/24"; });
        nb("Note", 0, 127, 60, [](Step &s) { return (int)s.note; }, [](Step &s, int v) { s.note = (uint8_t)v; },
           [this](int v) { return ui.machine() == 9 ? "S" + juce::String(v % 64 + 1) : noteName(v); })->pixelsPerStep = 4;
        nb("Length", 1, 64, 4, [](Step &s) { return juce::roundToInt(s.len * 4.f); }, [](Step &s, int v) { s.len = v / 4.f; },
           [](int v) { return juce::String(v / 4.f, v % 4 ? 2 : 0) + " st"; })->pixelsPerStep = 4;
        nb("Vel +/-", 0, 127, 0, [](Step &s) { return (int)s.vrand; }, [](Step &s, int v) { s.vrand = (uint8_t)v; }, [](int v) { return v == 0 ? juce::String("-") : "+/-" + juce::String(v); })
            ->setTooltip("Random velocity on every hit: up to this much louder or softer.");
        nb("Note +/-", 0, 24, 0, [](Step &s) { return (int)s.nrand; }, [](Step &s, int v) { s.nrand = (uint8_t)v; }, [](int v) { return v == 0 ? juce::String("-") : "+/-" + juce::String(v); })
            ->setTooltip("Random pitch on every hit: up to this many semitones up or down. On the slicer it picks a nearby slice instead.");
        auto *chord = ed(std::make_unique<Choice>());
        chord->label = "Chord";
        chord->text = [this] { auto *s = ui.editStep(); return s ? chords()[s->chord] : juce::String("-"); };
        chord->build = [this](juce::PopupMenu &m) { for (int i = 0; i < (int)chords().size(); ++i) m.addItem(chords()[(size_t)i], true, ui.editStep() && ui.editStep()->chord == i, [this, i] { if (auto *s = ui.editStep()) s->chord = (uint8_t)i; }); };
        nb("Lock %", 0, 100, 100, [](Step &s) { return (int)s.lprob; }, [](Step &s, int v) { s.lprob = (uint8_t)v; }, [](int v) { return juce::String(v) + "%"; })->colour = theme::orange;
        auto *lcond = ed(std::make_unique<Choice>());
        lcond->label = "Lock cond";
        lcond->text = [this] { auto *s = ui.editStep(); return s ? conditions()[s->lcond] : juce::String("-"); };
        lcond->build = [this](juce::PopupMenu &m) { condMenu(m, true); };
        lcond->setTooltip("Condition for the step's p-locks (separate from the note's own).");
        auto *each = ed(std::make_unique<Btn>());
        each->text = [] { return juce::String("EACH LOCK ROLLS"); }; each->colour = theme::orange; each->fontSize = 11.f;
        each->isOn = [this] { auto *s = ui.editStep(); return s && (s->lflags & 1); };
        each->onClick = [this] { if (auto *s = ui.editStep()) s->lflags ^= 1; };
        each->setTooltip("Off: all the step's locks apply together (or not at all). On: every locked knob rolls 'Lock %' on its own.");
        auto *only = ed(std::make_unique<Btn>());
        only->text = [] { return juce::String("LOCK ONLY"); }; only->colour = theme::lock; only->fontSize = 11.f;
        only->isOn = [this] { auto *s = ui.editStep(); return s && (s->lflags & 2); };
        only->onClick = [this] { if (auto *s = ui.editStep()) { s->lflags ^= 2; if (s->lflags & 2) s->on = 1; } };
        only->setTooltip("The step changes the sound (its locks) without playing a note. The change lasts until the next normal step.");
        ed(btn("CLEAR LOCKS", [this] { if (auto *s = ui.editStep()) for (float &l : s->lock) l = -1.f; }, "Remove every p-lock from this step."))->fontSize = 11.f;
        ed(btn("DONE", [this] { ui.step = -1; }, "Stop editing this step (Esc)."))->fontSize = 11.f;
    }
    template <typename T> T *tool(std::unique_ptr<T> c) { auto *p = c.get(); addAndMakeVisible(*p); tools.push_back(std::move(c)); return p; }
    template <typename T> T *ed(std::unique_ptr<T> c) { auto *p = c.get(); addAndMakeVisible(*p); editors.push_back(std::move(c)); return p; }
    void rotate(Pattern &p, int dir) {
        const int n = juce::jlimit(1, kMaxSteps, (int)p.length[ui.track]);
        Step *s = p.steps[ui.track];
        if (dir > 0) std::rotate(s, s + n - 1, s + n); else std::rotate(s, s + 1, s + n);
    }
    void condMenu(juce::PopupMenu &m, bool lock) {
        auto *s = ui.editStep(); if (!s) return;
        const int cur = lock ? s->lcond : s->cond;
        for (int i = 0; i < kCondFixed; ++i) m.addItem(conditions()[(size_t)i], true, cur == i, [this, i, lock] { if (auto *st = ui.editStep()) (lock ? st->lcond : st->cond) = (uint8_t)i; });
        juce::PopupMenu ab;
        for (int i = kCondFixed; i < kCondCount; ++i) ab.addItem(conditions()[(size_t)i], true, cur == i, [this, i, lock] { if (auto *st = ui.editStep()) (lock ? st->lcond : st->cond) = (uint8_t)i; });
        m.addSubMenu("A:B (every Nth pass)", ab);
    }
    int contentHeight(int w) override { return 60 + grid.heightFor(w - 16) + 8 + layoutEditors(w - 16, 0, 0, false) + 12 + 8 * 26 + 30; }
    /** step editor controls, wrapping onto more rows when narrow; returns the panel height */
    int layoutEditors(int width, int x0, int y0, bool apply) {
        int x = 6, y = 26;
        for (auto &c : editors) {
            const bool box = dynamic_cast<NumBox *>(c.get()) != nullptr, choice = dynamic_cast<Choice *>(c.get()) != nullptr;
            const int w = box ? 60 : choice ? 78 : 86;
            if (x + w > width - 6) { x = 6; y += 52; }
            if (apply) {
                juce::Rectangle<int> b(x0 + x, y0 + y, w, 46);
                c->setBounds((box || choice) ? b.reduced(3, 0) : b.withTrimmedTop(16).reduced(3, 0));
            }
            x += w;
        }
        return y + 46 + 10;
    }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 6);
        auto tr = r.removeFromTop(52);
        const int widths[] = {62, 78, 60, 32, 32, 56, 60, 54, 58, 66, 58, 68, 74, 72, 60, 70};
        for (size_t k = 0; k < tools.size(); ++k) {
            if (k == 7 || k == 10) tr.removeFromLeft(14);
            auto *c = tools[k].get();
            auto b = tr.removeFromLeft(widths[k]).reduced(2, 0);
            const bool boxed = dynamic_cast<NumBox *>(c) || dynamic_cast<Choice *>(c);
            if (dynamic_cast<Knob *>(c)) c->setBounds(b.withY(b.getY() - 6).withHeight(60));
            else c->setBounds(boxed ? b.withTrimmedBottom(4) : b.withTrimmedTop(14).withTrimmedBottom(4));
        }
        r.removeFromTop(6);
        grid.setBounds(r.removeFromTop(grid.heightFor(r.getWidth())));
        r.removeFromTop(8);
        const int eh = layoutEditors(r.getWidth(), r.getX(), r.getY(), true);
        editArea = r.removeFromTop(eh);
        r.removeFromTop(12);
        overview.setBounds(r.removeFromTop(8 * 26));
    }
    void paint(juce::Graphics &g) override {
        g.fillAll(theme::bg);
        g.setColour(theme::panel); g.fillRoundedRectangle(editArea.toFloat(), 6.f);
        auto hr = editArea.reduced(10, 4).withHeight(20);
        if (ui.step >= 0)
            drawHint(g, hr, "STEP " + juce::String(ui.step + 1) + "  -  P-LOCK MODE: knobs on SOUND, MOD and MIX now write locks for this step (yellow). Right-click a knob to clear its lock.", theme::lock, 12.5f);
        else
            drawHint(g, hr, "Right-click (or Alt-click) a step to edit it: chance, conditions, ratchets, micro-timing, notes and p-locks.  Shift-drag a step to set its chance.");
    }
    void tick() override {
        const bool en = ui.step >= 0;
        for (auto &c : editors) c->setEnabled(en);
        if (ui.step >= ui.eng().patterns[ui.editPattern()].length[ui.track]) ui.step = -1;
        repaint(); grid.repaint(); overview.repaint();
        for (auto &c : tools) c->repaint();
        for (auto &c : editors) c->repaint();
    }
private:
    StepGrid grid; Overview overview;
    std::vector<std::unique_ptr<juce::Component>> tools, editors;
    juce::Rectangle<int> editArea;
    int eHits = 5, eRot = 0, chance = 50;
};

// ======================================================================== SOUND
void enginePicker(UiState &ui, juce::PopupMenu &m, std::function<void()> after) {
    for (auto &grp : machineGroups()) {
        juce::PopupMenu sub;
        for (int id : grp.second) sub.addItem(machines()[(size_t)id].name, true, ui.machine() == id, [&ui, id, after] { ui.proc.setMachine(ui.track, id); if (after) after(); });
        m.addSubMenu(grp.first, sub);
    }
}

void insertPicker(int cur, juce::PopupMenu &m, std::function<void(int)> pick) {
    m.addItem("Off", true, cur == 0, [pick] { pick(0); });
    for (auto &grp : insertGroups()) {
        juce::PopupMenu sub;
        for (int id : grp.second) sub.addItem(inserts()[(size_t)id].name, true, cur == id, [pick, id] { pick(id); });
        m.addSubMenu(grp.first, sub);
    }
}

class SoundPage : public Page {
public:
    explicit SoundPage(UiState &u) : Page(u) { rebuild(); }
    juce::String signature() {
        auto &x = ui.proc.extras[ui.track];
        return juce::String(ui.track) + "/" + juce::String(x.machine) + "/" + juce::String(x.insType[0]) + "/" + juce::String(x.insType[1]);
    }
    void rebuild() {
        sig = signature();
        groups.clear(); header.clear();
        const int m = ui.machine();
        auto eng = std::make_unique<Choice>();
        eng->label = "Engine (track " + juce::String(ui.track + 1) + ")";
        eng->text = [this] { return machines()[(size_t)ui.machine()].name; };
        eng->build = [this](juce::PopupMenu &menu) { enginePicker(ui, menu, nullptr); };
        eng->colour = theme::track(ui.track);
        addHeader(std::move(eng), 170);
        if (isPatchEngine(m)) {
            for (int k = 0; k < 8; ++k) {
                auto b = std::make_unique<Btn>();
                b->text = [this, k] { return patchNames(ui.machine())[(size_t)k]; };
                b->isOn = [this, k] {
                    float v = ui.proc.getParam(ui.track, 0);
                    if (auto *s = ui.editStep()) if (s->lock[0] >= 0) v = s->lock[0];
                    return sergePatch(v) == k;
                };
                b->colour = theme::track(ui.track); b->fontSize = 11.5f;
                b->onClick = [this, k] {
                    if (auto *s = ui.editStep()) {   // in p-lock mode a patch locks only that step's wiring
                        s->lock[0] = (k + .5f) / 8.f;
                        for (auto &kv : presets(ui.machine())[(size_t)k]) s->lock[kv.first] = kv.second;
                    } else ui.proc.applyPatch(ui.track, k);
                };
                b->setTooltip("Load this patch (sets every knob to its starting value). With a step selected, it p-locks the patch on that step.");
                addHeader(std::move(b), 82);
            }
        }
        if (m == PLAITS) {
            auto c = std::make_unique<Choice>();
            c->label = "Model (p-lockable)";
            c->text = [this] { float v = ui.proc.getParam(ui.track, 0); if (auto *s = ui.editStep()) if (s->lock[0] >= 0) v = s->lock[0]; return plaitsModels()[(size_t)plaitsModel(v)][0]; };
            c->build = [this](juce::PopupMenu &menu) {
                for (int k = 0; k < 24; ++k) menu.addItem(juce::String(k + 1) + "  " + plaitsModels()[(size_t)k][0], [this, k] {
                    const float v = (k + .5f) / 24.f;
                    if (auto *s = ui.editStep()) s->lock[0] = v; else ui.proc.setParam(ui.track, 0, v);
                });
            };
            addHeader(std::move(c), 170);
        }
        for (int s = 0; s < 2; ++s) {
            auto c = std::make_unique<Choice>();
            c->label = s == 0 ? "Insert A" : "Insert B";
            c->text = [this, s] { return inserts()[(size_t)ui.proc.extras[ui.track].insType[s]].name; };
            c->build = [this, s](juce::PopupMenu &menu) { insertPicker(ui.proc.extras[ui.track].insType[s], menu, [this, s](int id) { ui.proc.setInsert(ui.track, s, id); }); };
            c->colour = theme::orange;
            addHeader(std::move(c), 130);
        }
        if (usesSample(m)) {
            auto b = btn("SAMPLE PAGE", [this] { if (auto *ed = findParentComponentOfClass<TinyStudioEditor>()) ed->showPage(3); }, "Load a sample and set slices.");
            addHeader(std::move(b), 110);
        }
        for (auto &sec : sections(m)) {
            auto g = std::make_unique<Group>(); g->title = sec.first; g->accent = theme::track(ui.track);
            for (int i : sec.second) g->add(trackKnob(ui, i));
            addGroup(std::move(g));
        }
        {
            auto g = std::make_unique<Group>(); g->title = "Track"; g->accent = theme::sub;
            for (int i = 12; i < 16; ++i) g->add(trackKnob(ui, i));
            addGroup(std::move(g));
        }
        for (int s = 0; s < 2; ++s) {
            const int ty = ui.proc.extras[ui.track].insType[s];
            if (ty <= 0) continue;
            auto g = std::make_unique<Group>(); g->title = juce::String(s == 0 ? "Insert A: " : "Insert B: ") + inserts()[(size_t)ty].name; g->accent = theme::orange;
            for (int c = 0; c < (int)inserts()[(size_t)ty].params.size(); ++c) { auto k = trackKnob(ui, insIndex(s, c)); k->colour = theme::orange; g->add(std::move(k)); }
            auto mix = trackKnob(ui, insIndex(s, 6)); mix->colour = theme::orange; g->add(std::move(mix));
            addGroup(std::move(g));
        }
        resized();
    }
    void addHeader(std::unique_ptr<juce::Component> c, int w) { addAndMakeVisible(*c); c->getProperties().set("w", w); header.push_back(std::move(c)); }
    void addGroup(std::unique_ptr<Group> g) { addAndMakeVisible(*g); groups.push_back(std::move(g)); }
    int contentHeight(int w) override {
        std::vector<Group *> gs; for (auto &g : groups) gs.push_back(g.get());
        juce::Component dummy;   // measure without moving
        int x = 8, y = 0, rowH = 0; const int maxW = w - 16;
        for (auto *g : gs) { int gw = juce::jmin(g->preferredWidth(maxW), maxW); if (x > 8 && x + gw > maxW + 8) { x = 8; y += rowH + 8; rowH = 0; } rowH = juce::jmax(rowH, g->preferredHeight(gw)); x += gw + 8; }
        return headerH + 30 + y + rowH + 20;
    }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 6);
        // header wraps if needed
        int x = r.getX(), y = r.getY(); headerH = 50;
        for (auto &c : header) {
            int w = (int)c->getProperties()["w"];
            if (x + w > r.getRight()) { x = r.getX(); y += 50; headerH += 50; }
            const bool boxed = dynamic_cast<Choice *>(c.get()) != nullptr;
            c->setBounds(boxed ? juce::Rectangle<int>(x, y, w - 6, 44) : juce::Rectangle<int>(x, y + 14, w - 6, 30));
            x += w;
        }
        bannerArea = juce::Rectangle<int>(r.getX(), r.getY() + headerH, r.getWidth(), 24);
        std::vector<Group *> gs; for (auto &g : groups) gs.push_back(g.get());
        flowLayout(gs, r.withTrimmedTop(headerH + 30));
    }
    void paint(juce::Graphics &g) override {
        g.fillAll(theme::bg);
        if (ui.step >= 0) drawHint(g, bannerArea, "P-LOCK: step " + juce::String(ui.step + 1) + " of track " + juce::String(ui.track + 1) + " - turning a knob locks it on that step.  Esc or DONE (SEQ page) to leave.", theme::lock, 12.5f);
        else if (ui.proc.extras[ui.track].machine == PLAITS && (plaitsModel(ui.proc.getParam(ui.track, 0)) >= 19 || (plaitsModel(ui.proc.getParam(ui.track, 0)) >= 2 && plaitsModel(ui.proc.getParam(ui.track, 0)) <= 4) || plaitsModel(ui.proc.getParam(ui.track, 0)) == 7))
            drawHint(g, bannerArea, "This Plaits model makes its own envelope: Decay / Colour / Mode have no effect.");
        else drawHint(g, bannerArea, "Knobs: drag up/down, Shift for fine, double-click to reset. The thin outer arc shows LFO / mod matrix movement.");
    }
    void tick() override {
        if (signature() != sig) { rebuild(); if (auto *p = getParentComponent()) p->resized(); }
        repaint();
        for (auto &c : header) c->repaint();
        for (auto &gp : groups) for (auto &it : gp->items) it->repaint();
    }
private:
    juce::String sig;
    std::vector<std::unique_ptr<juce::Component>> header;
    std::vector<std::unique_ptr<Group>> groups;
    int headerH = 50;
    juce::Rectangle<int> bannerArea;
};

// ======================================================================== MOD / ARP
void destPicker(UiState &ui, int cur, juce::PopupMenu &m, std::function<void(int)> pick) {
    m.addItem("- none -", true, cur < 0, [pick] { pick(-1); });
    auto add = [&](juce::PopupMenu &sub, int i) { auto n = ui.proc.paramName(ui.track, i); if (n.isNotEmpty()) sub.addItem(n, true, cur == i, [pick, i] { pick(i); }); };
    juce::PopupMenu snd, mix, ins;
    for (int i = 0; i < 12; ++i) add(snd, i);
    for (int i = 24; i < 40; ++i) add(snd, i);
    for (int i = 12; i < 16; ++i) add(mix, i);
    for (int i = 16; i < 24; ++i) add(ins, i);
    for (int i = 40; i < 48; ++i) add(ins, i);
    m.addSubMenu("Sound", snd); m.addSubMenu("Mix", mix); m.addSubMenu("Inserts", ins, ins.getNumItems() > 0);
}

class ModPage : public Page {
public:
    explicit ModPage(UiState &u) : Page(u) { rebuild(); }
    void rebuild() {
        sig = ui.track; items.clear(); groups.clear();
        auto src = std::make_unique<Group>(); src->title = "Mod sources (per track)"; src->accent = theme::track(ui.track);
        for (int i = 48; i < 52; ++i) src->add(trackKnob(ui, i));
        addAndMakeVisible(*src); groups.push_back(std::move(src));
        for (int k = 0; k < kModSlots; ++k) {
            auto s = std::make_unique<Choice>();
            s->text = [this, k] { return modSources()[(size_t)juce::jlimit(0, MS_COUNT - 1, ui.eng().tracks[ui.track].modSrc[k])]; };
            s->build = [this, k](juce::PopupMenu &m) {
                for (int i = 0; i < (int)modSources().size(); ++i) m.addItem(modSources()[(size_t)i], true, ui.eng().tracks[ui.track].modSrc[k] == i, [this, k, i] { ui.eng().tracks[ui.track].modSrc[k] = i; });
            };
            auto d = std::make_unique<Choice>();
            d->text = [this, k] { int dst = ui.eng().tracks[ui.track].modDst[k]; if (dst < 0) return juce::String("- none -"); auto n = ui.proc.paramName(ui.track, dst); return n.isEmpty() ? juce::String("(unused)") : n; };
            d->build = [this, k](juce::PopupMenu &m) {
                destPicker(ui, ui.eng().tracks[ui.track].modDst[k], m, [this, k](int i) { auto &tr = ui.eng().tracks[ui.track]; int s = tr.modSrc[k]; tr.modSrc[k] = 0; tr.modDst[k] = i; tr.modSrc[k] = s; });
            };
            auto a = trackKnob(ui, TP_MOD_AMT0 + k);
            a->name = [k] { return "Amount " + juce::String(k + 1); };
            addAndMakeVisible(*s); addAndMakeVisible(*d); addAndMakeVisible(*a);
            items.push_back(std::move(s)); items.push_back(std::move(d)); items.push_back(std::move(a));
        }
        // ---- arp
        auto &cfg = ui.eng().tracks[ui.track].arpCfg;
        arpItems.clear();
        auto on = std::make_unique<Btn>(); on->text = [] { return juce::String("ARP ON"); }; on->isOn = [&cfg] { return cfg.on.load() != 0; };
        on->onClick = [&cfg] { cfg.on.store(cfg.on.load() ? 0 : 1); }; on->colour = theme::green;
        on->setTooltip("Steps (and live MIDI notes) feed the arpeggiator. A step's chord or held notes are its notes.");
        auto mode = std::make_unique<Choice>(); mode->label = "Mode";
        mode->text = [&cfg] { return arpModes()[(size_t)juce::jlimit(0, arp::MODE_COUNT - 1, cfg.mode.load())]; };
        mode->build = [&cfg](juce::PopupMenu &m) { for (int i = 0; i < arp::MODE_COUNT; ++i) m.addItem(arpModes()[(size_t)i], true, cfg.mode.load() == i, [&cfg, i] { cfg.mode.store(i); }); };
        auto rate = std::make_unique<Choice>(); rate->label = "Rate";
        rate->text = [&cfg] { return arpRates()[(size_t)juce::jlimit(0, arp::kRateCount - 1, cfg.rate.load())]; };
        rate->build = [&cfg](juce::PopupMenu &m) { for (int i = 0; i < arp::kRateCount && i < (int)arpRates().size(); ++i) m.addItem(arpRates()[(size_t)i], true, cfg.rate.load() == i, [&cfg, i] { cfg.rate.store(i); }); };
        auto num = [&](juce::String l, std::atomic<int> &a, int lo, int hi, int def, std::function<juce::String(int)> f) {
            auto b = std::make_unique<NumBox>(); b->label = l; b->lo = lo; b->hi = hi; b->def = def; b->fmt = f;
            std::atomic<int> *p = &a; b->get = [p] { return p->load(); }; b->set = [p](int v) { p->store(v); };
            return b;
        };
        auto hold = std::make_unique<Btn>(); hold->text = [] { return juce::String("HOLD"); }; hold->isOn = [&cfg] { return cfg.hold.load() != 0; };
        hold->onClick = [&cfg] { cfg.hold.store(cfg.hold.load() ? 0 : 1); }; hold->colour = theme::lock;
        hold->setTooltip("Keep arpeggiating until the next step / new notes.");
        arpItems.push_back(std::move(on)); arpItems.push_back(std::move(mode)); arpItems.push_back(std::move(rate));
        arpItems.push_back(num("Octaves", cfg.oct, 1, 4, 1, nullptr));
        arpItems.push_back(num("Gate", cfg.gate, 5, 100, 50, [](int v) { return juce::String(v) + "%"; }));
        arpItems.push_back(num("Ramp", cfg.ramp, 0, 100, 50, [](int v) { return juce::String(v) + "%"; }));
        arpItems.push_back(num("Repeats", cfg.reps, 1, 8, 1, nullptr));
        arpItems.push_back(std::move(hold));
        for (auto &c : arpItems) addAndMakeVisible(*c);
        resized();
    }
    int contentHeight(int) override { return 130 + 30 + kModSlots * 76 / 2 + 220; }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 6);
        if (!groups.empty()) groups[0]->setBounds(r.removeFromTop(108).withWidth(4 * 64 + 12));
        r.removeFromTop(10);
        matrixArea = r.removeFromTop(30 + (kModSlots / 2) * 80);
        auto mr = matrixArea.withTrimmedTop(26);
        const int colW = juce::jmin(520, mr.getWidth() / 2);
        for (int k = 0; k < kModSlots; ++k) {
            auto cell = juce::Rectangle<int>(mr.getX() + (k % 2) * colW, mr.getY() + (k / 2) * 80, colW - 12, 78);
            auto c = cell.reduced(6, 0);
            c.removeFromLeft(24);
            items[(size_t)k * 3]->setBounds(c.removeFromLeft(130).withSizeKeepingCentre(130, 30)); c.removeFromLeft(6);
            items[(size_t)k * 3 + 2]->setBounds(c.removeFromRight(64));
            items[(size_t)k * 3 + 1]->setBounds(c.withSizeKeepingCentre(c.getWidth() - 6, 30));
        }
        r.removeFromTop(14);
        arpArea = r.removeFromTop(90);
        auto ar = arpArea.reduced(8, 0).withTrimmedTop(26);
        const int ws[] = {84, 120, 110, 70, 70, 70, 70, 70};
        for (size_t i = 0; i < arpItems.size(); ++i) {
            auto b = ar.removeFromLeft(ws[i]).reduced(3, 0);
            const bool boxed = dynamic_cast<Btn *>(arpItems[i].get()) == nullptr;
            arpItems[i]->setBounds(boxed ? b.withHeight(46) : b.withTrimmedTop(14).withHeight(32));
        }
    }
    void paint(juce::Graphics &g) override {
        g.fillAll(theme::bg);
        g.setColour(theme::panel); g.fillRoundedRectangle(matrixArea.toFloat(), 6.f); g.fillRoundedRectangle(arpArea.toFloat(), 6.f);
        g.setColour(theme::track(ui.track)); g.setFont(theme::font(12.f, true));
        g.drawText("MOD MATRIX - TRACK " + juce::String(ui.track + 1) + "  (amounts are p-lockable and can be LFO'd)", matrixArea.reduced(9, 4).withHeight(18), juce::Justification::centredLeft);
        g.drawText("ARPEGGIATOR", arpArea.reduced(9, 4).withHeight(18), juce::Justification::centredLeft);
        const int colW = juce::jmin(520, (matrixArea.getWidth() - 0) / 2);
        g.setColour(theme::sub); g.setFont(theme::font(12.f, true));
        for (int k = 0; k < kModSlots; ++k) g.drawText(juce::String(k + 1), matrixArea.getX() + (k % 2) * colW + 6, matrixArea.getY() + 26 + (k / 2) * 80, 20, 78, juce::Justification::centred);
    }
    void tick() override {
        if (sig != ui.track) rebuild();
        repaint();
        for (auto &c : items) c->repaint();
        for (auto &c : arpItems) c->repaint();
        for (auto &gp : groups) for (auto &it : gp->items) it->repaint();
    }
private:
    int sig = -1;
    std::vector<std::unique_ptr<juce::Component>> items, arpItems;
    std::vector<std::unique_ptr<Group>> groups;
    juce::Rectangle<int> matrixArea, arpArea;
};

// ======================================================================== SAMPLE
class Wave : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit Wave(UiState &u) : ui(u) {}
    void paint(juce::Graphics &g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(theme::well); g.fillRoundedRectangle(r, 6.f);
        auto &x = ui.proc.extras[ui.track];
        auto p = x.preview;
        if (!p) {
            g.setColour(theme::sub); g.setFont(theme::font(15.f));
            g.drawText(x.samplePath.isNotEmpty() ? "Missing: " + x.samplePath : juce::String("Drop an audio file here, or click LOAD SAMPLE"), getLocalBounds(), juce::Justification::centred);
            return;
        }
        const int n = p->getNumSamples(); const int w = getWidth();
        const float mid = r.getCentreY(), hh = r.getHeight() * .45f;
        const int m = ui.machine();
        const juce::Colour tc = theme::track(ui.track);
        // slices
        if (m == 9) {
            const auto &sl = x.slices;
            for (size_t i = 0; i < sl.size(); ++i) {
                const float x0 = (float)sl[i] / n * w, x1 = (i + 1 < sl.size() ? (float)sl[i + 1] / n : 1.f) * w;
                g.setColour((i % 2) ? theme::panel : theme::panel2); g.fillRect(x0, 0.f, x1 - x0, r.getHeight());
            }
        } else if (m == 20) {
            const float s = ui.proc.getParam(ui.track, 1), l = ui.proc.getParam(ui.track, 2);
            const float x0 = s * w, x1 = juce::jmin(1.f, s + (1.f - s) * l) * w;
            g.setColour(theme::panel2); g.fillRect(x0, 0.f, x1 - x0, r.getHeight());
        }
        g.setColour(tc.withAlpha(.85f));
        const float *L = p->getReadPointer(0), *R = p->getReadPointer(1);
        for (int px = 0; px < w; ++px) {
            const int a = (int)((long long)px * n / w), b = juce::jmax(a + 1, (int)((long long)(px + 1) * n / w));
            float pk = 0; const int stride = juce::jmax(1, (b - a) / 64);
            for (int i = a; i < b && i < n; i += stride) pk = juce::jmax(pk, std::abs(L[i]), std::abs(R[i]));
            g.drawVerticalLine(px, mid - pk * hh, mid + pk * hh);
        }
        if (m == 9) {
            g.setFont(theme::font(10.f, true));
            for (size_t i = 0; i < x.slices.size(); ++i) {
                const float xx = (float)x.slices[i] / n * w;
                g.setColour(theme::lock); g.drawVerticalLine((int)xx, 0.f, r.getHeight());
                g.drawText("S" + juce::String((int)i + 1), (int)xx + 3, 2, 30, 12, juce::Justification::centredLeft);
            }
        } else if (m == 11) {
            const float pos = ui.eng().tracks[ui.track].eff[0];
            g.setColour(theme::lock); g.drawVerticalLine((int)(pos * w), 0.f, r.getHeight());
        }
    }
    int sliceAt(int px) {
        auto &x = ui.proc.extras[ui.track]; auto p = x.preview; if (!p) return -1;
        const int f = (int)((long long)px * p->getNumSamples() / juce::jmax(1, getWidth()));
        int s = 0; for (size_t i = 0; i < x.slices.size(); ++i) if (x.slices[i] <= f) s = (int)i;
        return s;
    }
    void mouseDown(const juce::MouseEvent &e) override {
        auto &x = ui.proc.extras[ui.track]; auto p = x.preview; if (!p) return;
        const int m = ui.machine();
        if (m == 9) {
            const int f = (int)((long long)e.x * p->getNumSamples() / juce::jmax(1, getWidth()));
            if (e.mods.isPopupMenu()) {   // remove the nearest marker (never the first)
                int best = -1, bd = 1 << 30;
                for (size_t i = 1; i < x.slices.size(); ++i) { int d = std::abs(x.slices[i] - f); if (d < bd) { bd = d; best = (int)i; } }
                const int tol = p->getNumSamples() / juce::jmax(1, getWidth()) * 8;
                if (best > 0 && bd < tol) { auto s = x.slices; s.erase(s.begin() + best); ui.proc.setSlices(ui.track, s); }
            } else if (e.mods.isShiftDown()) {
                auto s = x.slices; s.push_back(f); ui.proc.setSlices(ui.track, s);
            } else {
                const int si = sliceAt(e.x);
                ui.eng().post({C_NOTE_ON, ui.track, si, 0.9f, nullptr}); held = si;
            }
        } else {
            ui.eng().post({C_NOTE_ON, ui.track, 60, 0.9f, nullptr}); held = 60;
        }
        repaint();
    }
    void mouseUp(const juce::MouseEvent &) override { if (held >= 0) ui.eng().post({C_NOTE_OFF, ui.track, held, 0, nullptr}); held = -1; }
private:
    UiState &ui;
    int held = -1;
};

class SamplePage : public Page {
public:
    explicit SamplePage(UiState &u) : Page(u), wave(u) {
        addAndMakeVisible(wave);
        wave.setTooltip("Click to audition (slicer: the slice under the mouse).  Shift-click: add a slice.  Right-click a marker: remove it.");
        add(btn("LOAD SAMPLE", [this] { choose(); }, "Load a WAV / AIFF / FLAC / MP3 / OGG file into this track."));
        add(btn("<", [this] { browse(-1); }, "Previous sample in the same folder."))->fontSize = 16.f;
        add(btn(">", [this] { browse(1); }, "Next sample in the same folder."))->fontSize = 16.f;
        {
            auto b = std::make_unique<Btn>();
            b->text = [] { return juce::String("AUDITION"); };
            b->isOn = [this] { return ui.proc.auditionOnBrowse; };
            b->onClick = [this] { ui.proc.auditionOnBrowse = !ui.proc.auditionOnBrowse; };
            b->colour = theme::green; b->fontSize = 11.f;
            b->setTooltip("Play each sample as you step through them with < and > (slicer: slice 1; only while stopped).");
            add(std::move(b));
        }
        add(btn("SLICER", [this] { ui.proc.setMachine(ui.track, 9); if (ui.proc.extras[ui.track].preview) ui.proc.sliceTransients(ui.track, ui.proc.extras[ui.track].sliceSens); }, "Switch this track to the slicer engine."));
        add(btn("SAMPLER", [this] { ui.proc.setMachine(ui.track, 20); }, "One-shot sampler: plays the whole sample, the step's note transposes (C4 = original)."));
        add(btn("GRANULAR", [this] { ui.proc.setMachine(ui.track, 11); }, "Granular engine."));
        auto *n = add(std::make_unique<NumBox>());
        n->label = "Slices"; n->lo = 1; n->hi = 64; n->def = 16; n->pixelsPerStep = 5;
        n->get = [this] { return even; }; n->set = [this](int v) { even = v; };
        add(btn("EVEN", [this] { ui.proc.sliceEven(ui.track, even); }, "Cut the sample into equal slices."));
        auto k = std::make_unique<Knob>();
        k->name = [] { return juce::String("Sensitivity"); };
        k->get = [this] { return ui.proc.extras[ui.track].sliceSens; };
        k->set = [this](float v) { ui.proc.extras[ui.track].sliceSens = v; };
        k->fmt = [](float v) { return juce::String(juce::roundToInt(v * 100)); };
        k->def = [] { return .6f; };
        k->colour = theme::lock;
        add(std::move(k));
        add(btn("DETECT", [this] { ui.proc.sliceTransients(ui.track, ui.proc.extras[ui.track].sliceSens); }, "Find the hits (transients) and slice there. Higher sensitivity = more slices."));
        add(btn("SLICES > STEPS", [this] {
            auto &P = ui.eng().patterns[ui.editPattern()];
            const int n = (int)ui.proc.extras[ui.track].slices.size();
            P.length[ui.track] = (uint8_t)juce::jlimit(1, kMaxSteps, juce::jmax(16, n));
            for (int i = 0; i < kMaxSteps; ++i) { auto &s = P.steps[ui.track][i]; if (i < n) { s.on = 1; s.note = (uint8_t)i; } else s.on = 0; }
        }, "Put slice 1, 2, 3... on steps 1, 2, 3... of this track (classic 'play the loop back' start point)."));
        add(btn("SHUFFLE", [this] {
            auto &P = ui.eng().patterns[ui.editPattern()]; auto &r = juce::Random::getSystemRandom();
            const int n = juce::jmax(1, (int)ui.proc.extras[ui.track].slices.size());
            for (int i = 0; i < kMaxSteps; ++i) { auto &s = P.steps[ui.track][i]; if (s.on) s.note = (uint8_t)r.nextInt(n); }
        }, "Give every step that's on a random slice."));
    }
    template <typename T> T *add(std::unique_ptr<T> c) { auto *p = c.get(); addAndMakeVisible(*p); items.push_back(std::move(c)); return p; }
    void browse(int dir) {
        if (ui.proc.extras[ui.track].samplePath.isEmpty()) { choose(); return; }
        if (!ui.proc.browseSample(ui.track, dir))
            if (auto *ed = findParentComponentOfClass<TinyStudioEditor>()) ed->showMessage("Sample", "No other audio files found next to " + juce::File(ui.proc.extras[ui.track].samplePath).getFileName());
    }
    void choose() {
        chooser = std::make_unique<juce::FileChooser>("Load sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser &fc) {
            auto f = fc.getResult(); if (!f.existsAsFile()) return;
            if (!usesSample(ui.machine())) ui.proc.setMachine(ui.track, 9);
            if (!ui.proc.loadSample(ui.track, f))
                if (auto *ed = findParentComponentOfClass<TinyStudioEditor>()) ed->showMessage("Sample", "Couldn't read " + f.getFileName());
        });
    }
    int contentHeight(int) override { return 560; }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 6);
        auto top = r.removeFromTop(78);
        const int ws[] = {104, 38, 38, 78, 72, 76, 84, 58, 58, 66, 66, 116, 76};
        for (size_t i = 0; i < items.size(); ++i) {
            auto b = top.removeFromLeft(ws[i]).reduced(3, 0);
            if (dynamic_cast<Knob *>(items[i].get())) items[i]->setBounds(b.withHeight(76));
            else if (dynamic_cast<NumBox *>(items[i].get())) items[i]->setBounds(b.withTrimmedTop(16).withHeight(46));
            else items[i]->setBounds(b.withTrimmedTop(30).withHeight(32));
            if (i == 3 || i == 6) top.removeFromLeft(14);
        }
        infoArea = r.removeFromTop(26);
        wave.setBounds(r.removeFromTop(juce::jmax(200, juce::jmin(360, r.getHeight() - 70))));
        helpArea = r.removeFromTop(60);
    }
    void paint(juce::Graphics &g) override {
        g.fillAll(theme::bg);
        auto &x = ui.proc.extras[ui.track];
        const int m = ui.machine();
        juce::String s = "Track " + juce::String(ui.track + 1) + ": " + machines()[(size_t)m].name;
        if (x.preview) {
            s << "  -  " << juce::File(x.samplePath).getFileName() << "  (" << juce::String(x.preview->getNumSamples() / x.previewRate, 2) << " s, " << (int)x.slices.size() << " slices)";
            if (x.samplePath != siblingsFor) { siblingsFor = x.samplePath; siblings = ui.proc.sampleSiblings(ui.track); }
            const int i = siblings.indexOf(juce::File(x.samplePath));
            if (i >= 0) s << "   " << (i + 1) << " / " << siblings.size() << " in " << juce::File(x.samplePath).getParentDirectory().getFileName();
        }
        drawHint(g, infoArea, s, theme::text, 13.f);
        juce::String h = m == 9 ? "Slicer: each step plays the slice in its Note field (S1, S2 ...). MIDI in: C4 = slice 1, C#4 = slice 2 ..."
                       : m == 20 ? "Sampler: Start and Length are on the SOUND page. The step's note transposes (C4 = original pitch)."
                       : m == 11 ? "Granular: Position, Size, Density, Spray etc. are on the SOUND page (the yellow line is the live position)."
                       : "This track's engine doesn't use samples. Pick SLICER, SAMPLER or GRANULAR above (or drop a file here, which switches to the slicer).";
        drawHint(g, helpArea, h);
        g.setColour(theme::sub); g.setFont(theme::font(11.f));
    }
    void tick() override { repaint(); wave.repaint(); for (auto &c : items) c->repaint(); }
private:
    Wave wave;
    std::vector<std::unique_ptr<juce::Component>> items;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> infoArea, helpArea;
    int even = 16;
    juce::String siblingsFor;
    juce::Array<juce::File> siblings;
};

// ======================================================================== MIX
class Fader : public juce::Component {
public:
    std::function<float()> get; std::function<void(float)> set; std::function<float()> peak; juce::Colour colour;
    void paint(juce::Graphics &g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(theme::well); g.fillRoundedRectangle(r.withSizeKeepingCentre(10.f, r.getHeight()), 4.f);
        const float pk = peak ? juce::jlimit(0.f, 1.f, std::sqrt(peak())) : 0.f;
        g.setColour(colour.withAlpha(.5f)); g.fillRect(r.getCentreX() - 3.f, r.getBottom() - pk * r.getHeight(), 6.f, pk * r.getHeight());
        const float v = get ? get() : 0.f, y = r.getBottom() - v * (r.getHeight() - 14.f) - 7.f;
        g.setColour(theme::text); g.fillRoundedRectangle(r.getCentreX() - 16.f, y - 6.f, 32.f, 12.f, 3.f);
        g.setColour(colour); g.fillRect(r.getCentreX() - 12.f, y - 1.f, 24.f, 2.f);
    }
    void mouseDown(const juce::MouseEvent &) override { start = get ? get() : 0.f; }
    void mouseDrag(const juce::MouseEvent &e) override { if (set) set(juce::jlimit(0.f, 1.f, start - (float)e.getDistanceFromDragStartY() / (getHeight() * (e.mods.isShiftDown() ? 4.f : 1.f)))); repaint(); }
    void mouseDoubleClick(const juce::MouseEvent &) override { if (set) set(.75f); }
private:
    float start = 0;
};

class MixPage : public Page {
public:
    explicit MixPage(UiState &u) : Page(u) {
        for (int t = 0; t < kTracks; ++t) {
            Strip s;
            s.fader = std::make_unique<Fader>(); s.fader->colour = theme::track(t);
            s.fader->get = [this, t] { return lockedOr(t, TP_LEVEL); };
            s.fader->set = [this, t](float v) { setTrack(t, TP_LEVEL, v); };
            s.fader->peak = [this, t] { return ui.eng().tracks[t].peak.load(); };
            for (int i = 0; i < 3; ++i) {
                const int p = TP_PAN + i;
                auto k = std::make_unique<Knob>();
                k->name = [p] { return trackParamNames()[(size_t)(p - 12)]; };
                k->get = [this, t, p] { return lockedOr(t, p); };
                k->set = [this, t, p](float v) { setTrack(t, p, v); };
                k->fmt = [this, t, p](float v) { return ui.proc.formatParam(t, p, v); };
                k->def = [p] { return trackDefaults()[(size_t)(p - 12)]; };
                k->lockState = [this, t, p] { auto *s = ui.editStep(); return (s && t == ui.track) ? (s->lock[p] >= 0 ? 2 : 1) : 0; };
                k->clearLock = [this, t, p] { if (auto *s = ui.editStep(); s && t == ui.track) s->lock[p] = -1; };
                k->colour = theme::track(t); k->bipolar = p == TP_PAN;
                s.knobs.push_back(std::move(k));
            }
            s.mute = std::make_unique<Btn>(); s.mute->text = [] { return juce::String("M"); }; s.mute->colour = theme::red;
            s.mute->isOn = [this, t] { return ui.eng().tracks[t].mute.load(); }; s.mute->onClick = [this, t] { ui.proc.setMute(t, !ui.eng().tracks[t].mute.load()); };
            s.solo = std::make_unique<Btn>(); s.solo->text = [] { return juce::String("S"); }; s.solo->colour = theme::lock;
            s.solo->isOn = [this, t] { return ui.eng().tracks[t].solo.load(); }; s.solo->onClick = [this, t] { auto &a = ui.eng().tracks[t].solo; a.store(!a.load()); };
            s.out = std::make_unique<Btn>(); s.out->text = [this, t] { return ui.eng().route[t].load() ? "OWN OUT\n" + juce::String(t * 2 + 3) + "-" + juce::String(t * 2 + 4) : juce::String("MAIN\n1-2"); };
            s.out->colour = theme::teal; s.out->fontSize = 11.f;
            s.out->isOn = [this, t] { return ui.eng().route[t].load() == 1; }; s.out->onClick = [this, t] { ui.proc.setRoute(t, ui.eng().route[t].load() ? 0 : 1); };
            s.out->setTooltip("MAIN: in the main mix (pins 1-2).  OWN: out of this track's own stereo output instead (its sends still reach the main delay/reverb).");
            addAndMakeVisible(*s.fader); for (auto &k : s.knobs) addAndMakeVisible(*k);
            addAndMakeVisible(*s.mute); addAndMakeVisible(*s.solo); addAndMakeVisible(*s.out);
            strips.push_back(std::move(s));
        }
        master = std::make_unique<Group>(); master->title = "Master"; master->accent = theme::teal; master->columns = 2;
        for (int i : {MP_VOLUME, MP_DRIVE, MP_CAMT, MP_CSPEED, MP_CKEY, MP_CMIX}) master->add(masterKnob(ui, i));
        addAndMakeVisible(*master);
    }
    float lockedOr(int t, int p) { if (t == ui.track) if (auto *s = ui.editStep()) if (s->lock[p] >= 0) return s->lock[p]; return ui.proc.getParam(t, p); }
    void setTrack(int t, int p, float v) { if (t == ui.track) if (auto *s = ui.editStep()) { s->lock[p] = v; return; } ui.proc.setParam(t, p, v); }
    int contentHeight(int) override { return 560; }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 6);
        master->setBounds(r.removeFromRight(2 * 64 + 12).withHeight(22 + 3 * 76 + 6));
        r.removeFromRight(10);
        const int sw = juce::jmin(96, r.getWidth() / kTracks);
        for (int t = 0; t < kTracks; ++t) {
            auto c = r.withX(r.getX() + t * sw).withWidth(sw).reduced(4, 0);
            c.removeFromTop(24);
            auto &s = strips[(size_t)t];
            for (auto &k : s.knobs) k->setBounds(c.removeFromTop(70).reduced(4, 0));
            auto ms = c.removeFromTop(28); s.mute->setBounds(ms.removeFromLeft(ms.getWidth() / 2).reduced(2, 0)); s.solo->setBounds(ms.reduced(2, 0));
            c.removeFromTop(4);
            s.out->setBounds(c.removeFromTop(36).reduced(2, 0));
            c.removeFromTop(6);
            s.fader->setBounds(c.removeFromTop(juce::jmin(200, c.getHeight() - 10)));
        }
        stripW = sw;
    }
    void paint(juce::Graphics &g) override {
        g.fillAll(theme::bg);
        auto r = getLocalBounds().reduced(8, 6);
        for (int t = 0; t < kTracks; ++t) {
            auto c = juce::Rectangle<int>(r.getX() + t * stripW, r.getY(), stripW, r.getHeight()).reduced(2, 0);
            g.setColour(t == ui.track ? theme::panel3 : theme::panel); g.fillRoundedRectangle(c.toFloat().withHeight(530.f), 6.f);
            g.setColour(theme::track(t)); g.setFont(theme::font(12.f, true));
            g.drawText(juce::String(t + 1) + " " + machines()[(size_t)ui.proc.extras[t].machine].shortName, c.withHeight(22), juce::Justification::centred);
        }
    }
    void tick() override {
        repaint();
        for (auto &s : strips) { s.fader->repaint(); for (auto &k : s.knobs) k->repaint(); s.mute->repaint(); s.solo->repaint(); s.out->repaint(); }
        for (auto &k : master->items) k->repaint();
    }
private:
    struct Strip { std::unique_ptr<Fader> fader; std::vector<std::unique_ptr<Knob>> knobs; std::unique_ptr<Btn> mute, solo, out; };
    std::vector<Strip> strips;
    std::unique_ptr<Group> master;
    int stripW = 90;
};

// ======================================================================== FX
class XYPad : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit XYPad(UiState &u) : ui(u) { setTooltip("Performance filter: hold the mouse down to play it. Left half = low-pass, right half = high-pass, up = resonance."); }
    void paint(juce::Graphics &g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(theme::well); g.fillRoundedRectangle(r, 6.f);
        g.setColour(theme::panel3); g.drawVerticalLine(getWidth() / 2, 0.f, r.getHeight());
        g.setColour(theme::sub); g.setFont(theme::font(11.f));
        g.drawText("LP", 6, getHeight() - 18, 30, 14, juce::Justification::left); g.drawText("HP", getWidth() - 36, getHeight() - 18, 30, 14, juce::Justification::right);
        const float x = ui.eng().fxX.load(), y = ui.eng().fxY.load();
        const bool on = ui.eng().fxOn[FX_FILTER].load();
        g.setColour(on ? theme::lock : theme::dim); g.fillEllipse(x * r.getWidth() - 9.f, (1.f - y) * r.getHeight() - 9.f, 18.f, 18.f);
    }
    void mouseDown(const juce::MouseEvent &e) override { ui.eng().fxOn[FX_FILTER].store(true); mouseDrag(e); }
    void mouseDrag(const juce::MouseEvent &e) override {
        ui.eng().fxX.store(juce::jlimit(0.f, 1.f, (float)e.x / getWidth())); ui.eng().fxY.store(juce::jlimit(0.f, 1.f, 1.f - (float)e.y / getHeight()));
    }
    void mouseUp(const juce::MouseEvent &) override { ui.eng().fxOn[FX_FILTER].store(false); }
private:
    UiState &ui;
};

class FxPage : public Page {
public:
    explicit FxPage(UiState &u) : Page(u), xy(u) {
        addAndMakeVisible(xy);
        for (auto &fx : fxLib()) {
            if (fx.first == FX_FILTER) continue;
            auto b = std::make_unique<Btn>();
            const int id = fx.first;
            b->text = [fx] { return fx.second.replace(" ", "\n"); };
            b->colour = juce::Colour(fxColour(id)); b->fontSize = 11.f;
            b->isOn = [this, id] { return ui.eng().fxOn[id].load(); };
            b->onPress = [this, id](bool d) { if (!latched[id]) ui.eng().fxOn[id].store(d); };
            b->onRightClick = [this, id] { latched[id] = !latched[id]; ui.eng().fxOn[id].store(latched[id]); };
            b->setTooltip("Hold to play the effect on the main mix. Right-click to latch it on/off.");
            addAndMakeVisible(*b); pads.push_back(std::move(b));
        }
        rebuild();
    }
    void rebuild() {
        for (int s = 0; s < 4; ++s) sig[s] = ui.proc.mfxType[s];
        groups.clear(); choices.clear();
        auto d = std::make_unique<Group>(); d->title = "Send delay"; d->accent = theme::teal;
        for (int i : {MP_DTIME, MP_DFB, MP_DTONE, MP_DMODEL, MP_DWOW, MP_DAGE, MP_DSPREAD, MP_DDRIVE, MP_DLEVEL}) d->add(masterKnob(ui, i));
        addAndMakeVisible(*d); groups.push_back(std::move(d));
        auto v = std::make_unique<Group>(); v->title = "Send reverb"; v->accent = theme::teal;
        for (int i : {MP_RSIZE, MP_RDAMP, MP_RLEVEL}) v->add(masterKnob(ui, i));
        addAndMakeVisible(*v); groups.push_back(std::move(v));
        for (int s = 0; s < 4; ++s) {
            auto c = std::make_unique<Choice>();
            c->label = "Master FX " + juce::String(s + 1);
            c->text = [this, s] { return inserts()[(size_t)ui.proc.mfxType[s]].name; };
            c->build = [this, s](juce::PopupMenu &m) { insertPicker(ui.proc.mfxType[s], m, [this, s](int id) { ui.proc.setMasterFx(s, id); }); };
            c->colour = theme::orange;
            addAndMakeVisible(*c); choices.push_back(std::move(c));
            const int ty = ui.proc.mfxType[s];
            if (ty <= 0) continue;
            auto g = std::make_unique<Group>(); g->title = "FX " + juce::String(s + 1) + ": " + inserts()[(size_t)ty].name; g->accent = theme::orange;
            for (int k = 0; k < (int)inserts()[(size_t)ty].params.size(); ++k) { auto kn = masterKnob(ui, insIndex(s, k)); kn->colour = theme::orange; g->add(std::move(kn)); }
            auto mix = masterKnob(ui, insIndex(s, 6)); mix->colour = theme::orange; g->add(std::move(mix));
            addAndMakeVisible(*g); groups.push_back(std::move(g));
        }
        resized();
    }
    int contentHeight(int w) override { (void)w; return groupsBottom + 30 + 260; }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 6);
        auto cr = r.removeFromTop(48);
        for (auto &c : choices) c->setBounds(cr.removeFromLeft(170).reduced(3, 0).withHeight(44));
        r.removeFromTop(6);
        std::vector<Group *> gs; for (auto &g : groups) gs.push_back(g.get());
        const int h = flowLayout(gs, r);
        groupsBottom = r.getY() + h;
        auto pr = juce::Rectangle<int>(r.getX(), groupsBottom + 30, r.getWidth(), 230);
        padArea = pr.withTrimmedTop(-22);
        xy.setBounds(pr.removeFromRight(260));
        pr.removeFromRight(10);
        const int cols = 12, pw = pr.getWidth() / cols, ph = 72;
        for (size_t i = 0; i < pads.size(); ++i) pads[i]->setBounds(pr.getX() + (int)(i % cols) * pw, pr.getY() + (int)(i / cols) * (ph + 4), pw - 4, ph);
    }
    void paint(juce::Graphics &g) override {
        g.fillAll(theme::bg);
        drawHint(g, padArea.withHeight(20), "PERFORMANCE FX (main mix) - hold a pad, right-click to latch", theme::sub, 12.f);
    }
    void tick() override {
        bool changed = false; for (int s = 0; s < 4; ++s) changed |= sig[s] != ui.proc.mfxType[s];
        if (changed) rebuild();
        repaint(); xy.repaint();
        for (auto &p : pads) p->repaint();
        for (auto &c : choices) c->repaint();
        for (auto &gp : groups) for (auto &it : gp->items) it->repaint();
    }
private:
    XYPad xy;
    std::vector<std::unique_ptr<Btn>> pads;
    std::vector<std::unique_ptr<Group>> groups;
    std::vector<std::unique_ptr<Choice>> choices;
    int sig[4] = {-1, -1, -1, -1};
    bool latched[32] = {};
    int groupsBottom = 300;
    juce::Rectangle<int> padArea;
};

// ======================================================================== LFO
class LfoPage : public Page {
public:
    explicit LfoPage(UiState &u) : Page(u) {
        for (int k = 0; k < kLfos; ++k) {
            Col c;
            Lfo *L = &ui.eng().lfos[k];
            c.wave = std::make_unique<Choice>(); c.wave->label = "Wave";
            c.wave->text = [L] { return lfoWaves()[(size_t)juce::jlimit(0, 6, L->wave)]; };
            c.wave->build = [L](juce::PopupMenu &m) { for (int i = 0; i < 7; ++i) m.addItem(lfoWaves()[(size_t)i], true, L->wave == i, [L, i] { L->wave = i; }); };
            c.rate = std::make_unique<Knob>();
            c.rate->name = [] { return juce::String("Rate"); };
            c.rate->get = [L] { return L->rate; }; c.rate->set = [L](float v) { L->rate = v; };
            c.rate->fmt = [L](float v) { return lfoRate(L->sync, v); }; c.rate->def = [] { return .4f; };
            c.rate->colour = theme::track(k + 4);
            c.sync = std::make_unique<Btn>(); c.sync->text = [] { return juce::String("SYNC"); }; c.sync->isOn = [L] { return L->sync; }; c.sync->onClick = [L] { L->sync = !L->sync; };
            c.sync->colour = theme::green; c.sync->setTooltip("Synced to the song position (follows Reaper), or free-running in Hz.");
            c.retrig = std::make_unique<Btn>(); c.retrig->text = [] { return juce::String("RETRIG"); }; c.retrig->isOn = [L] { return L->retrig; }; c.retrig->onClick = [L] { L->retrig = !L->retrig; };
            c.retrig->colour = theme::orange; c.retrig->setTooltip("Free mode only: restart on each hit of the first destination's track.");
            for (int d = 0; d < 3; ++d) {
                auto ch = std::make_unique<Choice>(); ch->label = "Destination " + juce::String(d + 1);
                ch->text = [this, L, d] { return ui.proc.destName(L->dest[d]); };
                ch->build = [this, L, d](juce::PopupMenu &m) { lfoDestMenu(m, L, d); };
                auto dk = std::make_unique<Knob>();
                dk->name = [] { return juce::String("Depth"); };
                dk->get = [L, d] { return (L->depth[d] + 1.f) * .5f; }; dk->set = [L, d](float v) { L->depth[d] = v * 2.f - 1.f; };
                dk->fmt = [](float v) { return bip(v); }; dk->def = [] { return .5f; }; dk->bipolar = true; dk->colour = theme::track(k + 4);
                c.dest.push_back(std::move(ch)); c.depth.push_back(std::move(dk));
            }
            addAndMakeVisible(*c.wave); addAndMakeVisible(*c.rate); addAndMakeVisible(*c.sync); addAndMakeVisible(*c.retrig);
            for (auto &x : c.dest) addAndMakeVisible(*x);
            for (auto &x : c.depth) addAndMakeVisible(*x);
            cols.push_back(std::move(c));
        }
    }
    void lfoDestMenu(juce::PopupMenu &m, Lfo *L, int d) {
        const int cur = L->dest[d];
        auto set = [L, d](int v) { L->depth[d] = L->depth[d]; L->dest[d] = v; };
        m.addItem("- none -", true, cur < 0, [set] { set(-1); });
        for (int t = 0; t < kTracks; ++t) {
            juce::PopupMenu sub;
            for (int i = 0; i < kTrackParams; ++i) {
                auto n = ui.proc.paramName(t, i); if (n.isEmpty() || (i >= 48 && i < 52)) continue;
                const int dest = t * DEST_STRIDE + i;
                sub.addItem(n, true, cur == dest, [set, dest] { set(dest); });
            }
            m.addSubMenu("Track " + juce::String(t + 1) + " (" + machines()[(size_t)ui.proc.extras[t].machine].shortName + ")", sub);
        }
        juce::PopupMenu ms;
        for (int i = 0; i < kMasterParams; ++i) { auto n = ui.proc.masterParamName(i); if (n.isEmpty()) continue; const int dest = 1000 + i; ms.addItem(n, true, cur == dest, [set, dest] { set(dest); }); }
        m.addSubMenu("Master", ms);
    }
    int contentHeight(int) override { return 520; }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 6);
        const int cw = juce::jmin(280, r.getWidth() / kLfos);
        for (int k = 0; k < kLfos; ++k) {
            auto c = juce::Rectangle<int>(r.getX() + k * cw, r.getY(), cw - 10, r.getHeight()).reduced(8, 0);
            c.removeFromTop(64);
            auto &col = cols[(size_t)k];
            auto row = c.removeFromTop(76);
            col.rate->setBounds(row.removeFromLeft(70));
            col.wave->setBounds(row.removeFromTop(44).reduced(2, 0));
            row.removeFromTop(4);
            col.sync->setBounds(row.removeFromLeft(row.getWidth() / 2).reduced(2, 0)); col.retrig->setBounds(row.reduced(2, 0));
            c.removeFromTop(10);
            for (int d = 0; d < 3; ++d) {
                auto dr = c.removeFromTop(80);
                col.depth[(size_t)d]->setBounds(dr.removeFromRight(64));
                col.dest[(size_t)d]->setBounds(dr.withSizeKeepingCentre(dr.getWidth() - 4, 44));
            }
        }
        colW = cw;
    }
    void paint(juce::Graphics &g) override {
        g.fillAll(theme::bg);
        auto r = getLocalBounds().reduced(8, 6);
        for (int k = 0; k < kLfos; ++k) {
            auto c = juce::Rectangle<int>(r.getX() + k * colW, r.getY(), colW - 10, 420);
            g.setColour(theme::panel); g.fillRoundedRectangle(c.toFloat(), 6.f);
            g.setColour(theme::track(k + 4)); g.setFont(theme::font(13.f, true));
            g.drawText("LFO " + juce::String(k + 1), c.reduced(10, 6).withHeight(18), juce::Justification::centredLeft);
            const float v = ui.eng().lfoVal[k].load();
            auto bar = c.reduced(10, 0).withY(c.getY() + 30).withHeight(16);
            g.setColour(theme::well); g.fillRoundedRectangle(bar.toFloat(), 3.f);
            g.setColour(theme::track(k + 4)); const float cx = bar.getCentreX() + v * bar.getWidth() * .5f;
            g.fillRect(juce::jmin((float)bar.getCentreX(), cx), (float)bar.getY() + 3.f, std::abs(cx - bar.getCentreX()), 10.f);
        }
    }
    void tick() override {
        repaint();
        for (auto &c : cols) { c.wave->repaint(); c.rate->repaint(); c.sync->repaint(); c.retrig->repaint(); for (auto &x : c.dest) x->repaint(); for (auto &x : c.depth) x->repaint(); }
    }
private:
    struct Col { std::unique_ptr<Choice> wave; std::unique_ptr<Knob> rate; std::unique_ptr<Btn> sync, retrig; std::vector<std::unique_ptr<Choice>> dest; std::vector<std::unique_ptr<Knob>> depth; };
    std::vector<Col> cols;
    int colW = 260;
};

// ======================================================================== SONG
class SongPage : public Page {
public:
    explicit SongPage(UiState &u) : Page(u) {
        add(std::make_unique<Btn>())->text = [] { return juce::String("SONG MODE"); };
        auto *mode = (Btn *)items.back().get();
        mode->isOn = [this] { return ui.eng().songMode.load(); }; mode->colour = theme::green;
        mode->onClick = [this] { auto &e = ui.eng(); e.songMode.store(!e.songMode.load() && e.songLen.load() > 0); };
        mode->setTooltip("Play the rows below in order instead of the selected pattern. With HOST SYNC, row 1 starts at Reaper's project start (bar 1).");
        add(std::make_unique<Btn>())->text = [] { return juce::String("LOOP"); };
        auto *loop = (Btn *)items.back().get();
        loop->isOn = [this] { return ui.eng().songLoop.load(); }; loop->colour = theme::lock;
        loop->onClick = [this] { auto &e = ui.eng(); e.songLoop.store(!e.songLoop.load()); };
        loop->setTooltip("At the end of the song: go back to row 1 (on) or stop (off).");
        add(btn("+ ADD ROW", [this] {
            auto &e = ui.eng(); int n = e.songLen.load(); if (n >= Engine::kSongRows) return;
            e.songPat[n] = (uint8_t)ui.editPattern(); e.songRep[n] = 1; e.songLen.store(n + 1);
        }, "Add a row with the selected pattern."));
        add(btn("CLEAR", [this] { auto &e = ui.eng(); e.songMode.store(false); e.songLen.store(0); }, "Remove every row."));
        for (int r = 0; r < Engine::kSongRows; ++r) {
            Row row;
            row.pat = std::make_unique<Choice>();
            row.pat->text = [this, r] { return "Pattern " + patName(ui.eng().songPat[r]); };
            row.pat->build = [this, r](juce::PopupMenu &m) { for (int p = 0; p < kPatterns; ++p) m.addItem("Pattern " + patName(p), true, ui.eng().songPat[r] == p, [this, r, p] { ui.eng().songPat[r] = (uint8_t)p; }); };
            row.rep = std::make_unique<NumBox>(); row.rep->lo = 1; row.rep->hi = 64; row.rep->def = 1;
            row.rep->get = [this, r] { return (int)ui.eng().songRep[r]; }; row.rep->set = [this, r](int v) { ui.eng().songRep[r] = (uint8_t)v; };
            row.rep->fmt = [](int v) { return "x" + juce::String(v); };
            row.rep->highlighted = [this, r] { return ui.eng().songMode.load() && ui.eng().playing.load() && ui.eng().songRow.load() == r; };
            row.del = std::make_unique<Btn>("X", [this, r] {
                auto &e = ui.eng(); int n = e.songLen.load(); if (r >= n) return;
                for (int i = r; i < n - 1; ++i) { e.songPat[i] = e.songPat[i + 1]; e.songRep[i] = e.songRep[i + 1]; }
                e.songLen.store(n - 1); if (n - 1 == 0) e.songMode.store(false);
            });
            addChildComponent(*row.pat); addChildComponent(*row.rep); addChildComponent(*row.del);
            rows.push_back(std::move(row));
        }
    }
    template <typename T> T *add(std::unique_ptr<T> c) { auto *p = c.get(); addAndMakeVisible(*p); items.push_back(std::move(c)); return p; }
    int contentHeight(int) override { return 110 + juce::jmax(4, ui.eng().songLen.load()) * 40 + 40; }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 6);
        auto top = r.removeFromTop(36);
        for (auto &c : items) c->setBounds(top.removeFromLeft(110).reduced(3, 2));
        r.removeFromTop(50);
        listArea = r;
        const int n = ui.eng().songLen.load();
        for (int i = 0; i < Engine::kSongRows; ++i) {
            auto &row = rows[(size_t)i];
            const bool vis = i < n;
            row.pat->setVisible(vis); row.rep->setVisible(vis); row.del->setVisible(vis);
            if (!vis) continue;
            auto rr = r.removeFromTop(40).reduced(0, 3).withTrimmedLeft(50);
            row.pat->setBounds(rr.removeFromLeft(150)); rr.removeFromLeft(8);
            row.rep->setBounds(rr.removeFromLeft(70)); rr.removeFromLeft(8);
            row.del->setBounds(rr.removeFromLeft(34));
        }
        shownRows = n;
    }
    void paint(juce::Graphics &g) override {
        g.fillAll(theme::bg);
        auto &e = ui.eng();
        drawHint(g, getLocalBounds().reduced(12, 0).withTrimmedTop(46).withHeight(40),
                 "Each row plays a pattern N times (a pattern's length = its longest track). With HOST SYNC on, the song is laid out from bar 1 of your Reaper project, "
                 "so jumping around in Reaper lands on the right row. You can also automate the 'Pattern' parameter in Reaper instead of using song mode.");
        double bars = 0;
        for (int i = 0; i < e.songLen.load(); ++i) {
            const Pattern &P = e.patterns[e.songPat[i]];
            int ml = 1; for (int t = 0; t < kTracks; ++t) { int m = 1 << juce::jlimit(0, 2, (int)P.res[t]); ml = juce::jmax(ml, ((int)P.length[t] + m - 1) / m); }
            const int y = listArea.getY() + i * 40;
            const bool cur = e.songMode.load() && e.playing.load() && e.songRow.load() == i;
            g.setColour(cur ? theme::accent : theme::panel); g.fillRoundedRectangle((float)listArea.getX(), (float)y + 2.f, 470.f, 36.f, 5.f);
            g.setColour(theme::text); g.setFont(theme::font(13.f, true));
            g.drawText(juce::String(i + 1), listArea.getX() + 8, y, 36, 40, juce::Justification::centredLeft);
            g.setColour(theme::sub); g.setFont(theme::font(12.f));
            g.drawText("bar " + juce::String(bars + 1, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".") + "  (" + juce::String(ml * e.songRep[i] / 16.0, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".") + " bars)",
                       listArea.getX() + 330, y, 140, 40, juce::Justification::centredLeft);
            bars += ml * e.songRep[i] / 16.0;
        }
        if (e.songLen.load() == 0) drawHint(g, listArea.withHeight(30), "No rows yet: pick a pattern (A-H at the top) and press + ADD ROW.");
    }
    void tick() override {
        if (shownRows != ui.eng().songLen.load()) { resized(); if (auto *p = getParentComponent()) p->resized(); }
        repaint();
        for (auto &c : items) c->repaint();
        for (int i = 0; i < shownRows; ++i) { rows[(size_t)i].pat->repaint(); rows[(size_t)i].rep->repaint(); }
    }
private:
    struct Row { std::unique_ptr<Choice> pat; std::unique_ptr<NumBox> rep; std::unique_ptr<Btn> del; };
    std::vector<std::unique_ptr<juce::Component>> items;
    std::vector<Row> rows;
    juce::Rectangle<int> listArea;
    int shownRows = -1;
};

} // namespace

std::unique_ptr<Page> makeSeqPage(UiState &u) { return std::make_unique<SeqPage>(u); }
std::unique_ptr<Page> makeSoundPage(UiState &u) { return std::make_unique<SoundPage>(u); }
std::unique_ptr<Page> makeModPage(UiState &u) { return std::make_unique<ModPage>(u); }
std::unique_ptr<Page> makeSamplePage(UiState &u) { return std::make_unique<SamplePage>(u); }
std::unique_ptr<Page> makeMixPage(UiState &u) { return std::make_unique<MixPage>(u); }
std::unique_ptr<Page> makeFxPage(UiState &u) { return std::make_unique<FxPage>(u); }
std::unique_ptr<Page> makeLfoPage(UiState &u) { return std::make_unique<LfoPage>(u); }
std::unique_ptr<Page> makeSongPage(UiState &u) { return std::make_unique<SongPage>(u); }
