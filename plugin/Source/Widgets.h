// TinyStudio plugin - small getter-driven widgets. Every widget reads the model when it paints,
// so the editor only has to repaint on a timer to stay in sync with the engine, the host and automation.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace theme {
inline const juce::Colour bg{0xFF121316}, panel{0xFF1D1F24}, panel2{0xFF272A31}, panel3{0xFF30343D}, dim{0xFF4A4E58},
    text{0xFFE6E6E6}, sub{0xFF9AA0AA}, lock{0xFFFFD34D}, accent{0xFF3D7BFF}, green{0xFF6FE07A}, red{0xFFFF5050},
    blue{0xFF5AA9FF}, teal{0xFF4FD6C8}, orange{0xFFFFA94D}, well{0xFF0E0F12};
inline juce::Colour track(int t) {
    static const juce::uint32 c[8] = {0xFFFF6B5A, 0xFFFFA94D, 0xFFF5E663, 0xFF6FE07A, 0xFF4FD6C8, 0xFF5AA9FF, 0xFFA884FF, 0xFFFF7AC8};
    return juce::Colour(c[t & 7]);
}
inline juce::Font font(float h, bool bold = false) { return juce::Font(h, bold ? juce::Font::bold : juce::Font::plain); }
}

/** rotary knob: drag up/down (Shift = fine), double-click = default (or clear the p-lock), right-click = clear p-lock, wheel */
struct Knob : juce::Component, juce::SettableTooltipClient {
    std::function<float()> get;
    std::function<void(float)> set;
    std::function<juce::String(float)> fmt;
    std::function<juce::String()> name;
    std::function<float()> def;
    std::function<int()> lockState;          // 0 normal, 1 a step is being edited (turning writes a lock), 2 this knob is locked on that step
    std::function<void()> clearLock;
    std::function<void()> gestureBegin, gestureEnd;
    std::function<float()> modValue;         // optional live modulated value, drawn as a thin outer arc
    juce::Colour colour = theme::blue;
    bool bipolar = false;

    Knob() { setRepaintsOnMouseActivity(false); }
    float value() const { return get ? juce::jlimit(0.f, 1.f, get()) : 0.f; }

    void paint(juce::Graphics &g) override {
        auto r = getLocalBounds().toFloat();
        const int ls = lockState ? lockState() : 0;
        const bool en = isEnabled();
        g.setColour(en ? theme::sub : theme::dim);
        g.setFont(theme::font(11.f));
        g.drawFittedText(name ? name() : juce::String(), getLocalBounds().removeFromTop(14), juce::Justification::centred, 1);
        const float sz = juce::jmin(r.getWidth() - 8.f, r.getHeight() - 32.f);
        auto kr = juce::Rectangle<float>(sz, sz).withCentre({r.getCentreX(), 15.f + sz * .5f + 1.f});
        const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
        const float v = value();
        juce::Path track; track.addCentredArc(kr.getCentreX(), kr.getCentreY(), sz * .42f, sz * .42f, 0, a0, a1, true);
        g.setColour(theme::panel3); g.strokePath(track, juce::PathStrokeType(sz * .11f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const juce::Colour c = !en ? theme::dim : (ls == 2 ? theme::lock : colour);
        const float from = bipolar ? (a0 + a1) * .5f : a0, to = a0 + (a1 - a0) * v;
        juce::Path val; val.addCentredArc(kr.getCentreX(), kr.getCentreY(), sz * .42f, sz * .42f, 0, juce::jmin(from, to), juce::jmax(from, to), true);
        g.setColour(c); g.strokePath(val, juce::PathStrokeType(sz * .11f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (modValue && en) {
            const float mv = juce::jlimit(0.f, 1.f, modValue());
            if (std::abs(mv - v) > .004f) {
                juce::Path m; m.addCentredArc(kr.getCentreX(), kr.getCentreY(), sz * .52f, sz * .52f, 0, a0 + (a1 - a0) * juce::jmin(v, mv), a0 + (a1 - a0) * juce::jmax(v, mv), true);
                g.setColour(c.withAlpha(.55f)); g.strokePath(m, juce::PathStrokeType(2.f));
            }
        }
        const float ang = a0 + (a1 - a0) * v;
        g.setColour(en ? theme::text : theme::dim);
        g.drawLine(kr.getCentreX() + std::sin(ang) * sz * .12f, kr.getCentreY() - std::cos(ang) * sz * .12f,
                   kr.getCentreX() + std::sin(ang) * sz * .32f, kr.getCentreY() - std::cos(ang) * sz * .32f, 2.f);
        if (ls == 1) { g.setColour(theme::lock.withAlpha(.5f)); g.drawEllipse(kr.reduced(-2.f), 1.f); }
        g.setColour(ls == 2 ? theme::lock : (en ? theme::text : theme::dim));
        g.setFont(theme::font(11.5f, ls == 2));
        g.drawFittedText(fmt ? fmt(v) : juce::String(juce::roundToInt(v * 100)), getLocalBounds().removeFromBottom(15), juce::Justification::centred, 1);
    }
    void mouseDown(const juce::MouseEvent &e) override {
        if (e.mods.isPopupMenu()) { if (lockState && lockState() == 2 && clearLock) clearLock(); repaint(); return; }
        start = value(); dragging = true;
        if (gestureBegin) gestureBegin();
    }
    void mouseDrag(const juce::MouseEvent &e) override {
        if (!dragging || !set) return;
        const float range = e.mods.isShiftDown() ? 1200.f : 200.f;
        set(juce::jlimit(0.f, 1.f, start - (float)e.getDistanceFromDragStartY() / range + (float)e.getDistanceFromDragStartX() / (range * 2.f)));
        repaint();
    }
    void mouseUp(const juce::MouseEvent &) override { if (dragging && gestureEnd) gestureEnd(); dragging = false; }
    void mouseDoubleClick(const juce::MouseEvent &) override {
        if (lockState && lockState() == 2 && clearLock) clearLock();
        else if (set && def) set(def());
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w) override {
        if (!set) return;
        set(juce::jlimit(0.f, 1.f, value() + (w.deltaY > 0 ? 1.f : -1.f) * (e.mods.isShiftDown() ? .002f : .01f)));
        repaint();
    }
private:
    float start = 0; bool dragging = false;
};

/** flat button: getter-driven on state, optional momentary press/release */
struct Btn : juce::Component, juce::SettableTooltipClient {
    std::function<juce::String()> text;
    std::function<bool()> isOn;
    std::function<void()> onClick, onRightClick;
    std::function<void(bool)> onPress;       // momentary: true on press, false on release
    std::function<juce::Colour()> colourFn;
    juce::Colour colour = theme::accent;
    float fontSize = 13.f;
    Btn() = default;
    Btn(juce::String t, std::function<void()> c) { text = [t] { return t; }; onClick = std::move(c); }
    void paint(juce::Graphics &g) override {
        auto r = getLocalBounds().toFloat().reduced(1.f);
        const bool on = isOn && isOn();
        const juce::Colour c = colourFn ? colourFn() : colour;
        g.setColour(!isEnabled() ? theme::panel : on ? c : (down ? theme::panel3 : theme::panel2));
        g.fillRoundedRectangle(r, 4.f);
        g.setColour(!isEnabled() ? theme::dim : on ? (c.getPerceivedBrightness() > .55f ? juce::Colours::black : juce::Colours::white) : theme::text);
        g.setFont(theme::font(fontSize, on));
        g.drawFittedText(text ? text() : juce::String(), getLocalBounds().reduced(3, 1), juce::Justification::centred, 2);
    }
    void mouseDown(const juce::MouseEvent &e) override {
        if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; }
        down = true; if (onPress) onPress(true); repaint();
    }
    void mouseUp(const juce::MouseEvent &e) override {
        if (!down) return;
        down = false;
        if (onPress) onPress(false);
        if (onClick && getLocalBounds().contains(e.getPosition())) onClick();
        repaint();
    }
private:
    bool down = false;
};

/** a box that shows a value and opens a menu */
struct Choice : juce::Component, juce::SettableTooltipClient {
    std::function<juce::String()> text;
    std::function<void(juce::PopupMenu &)> build;
    juce::String label;
    juce::Colour colour = theme::text;
    void paint(juce::Graphics &g) override {
        auto r = getLocalBounds();
        if (label.isNotEmpty()) {
            g.setColour(theme::sub); g.setFont(theme::font(11.f));
            g.drawFittedText(label, r.removeFromTop(14), juce::Justification::centredLeft, 1);
        }
        auto b = r.toFloat().reduced(1.f);
        g.setColour(isEnabled() ? theme::panel2 : theme::panel); g.fillRoundedRectangle(b, 4.f);
        g.setColour(isEnabled() ? colour : theme::dim); g.setFont(theme::font(13.f));
        g.drawFittedText(text ? text() : juce::String(), r.reduced(7, 0).withTrimmedRight(10), juce::Justification::centredLeft, 1);
        g.setColour(theme::sub);
        juce::Path p; float cx = b.getRight() - 9.f, cy = b.getCentreY();
        p.addTriangle(cx - 4.f, cy - 2.f, cx + 4.f, cy - 2.f, cx, cy + 3.f); g.fillPath(p);
    }
    void mouseDown(const juce::MouseEvent &) override {
        if (!build) return;
        juce::PopupMenu m; build(m);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMinimumWidth(getWidth()));
    }
};

/** integer box: drag up/down or wheel, double-click = default */
struct NumBox : juce::Component, juce::SettableTooltipClient {
    std::function<int()> get;
    std::function<void(int)> set;
    std::function<juce::String(int)> fmt;
    juce::String label;
    int lo = 0, hi = 100, def = 0;
    float pixelsPerStep = 6.f;
    juce::Colour colour = theme::text;
    std::function<bool()> highlighted;
    void paint(juce::Graphics &g) override {
        auto r = getLocalBounds();
        if (label.isNotEmpty()) {
            g.setColour(isEnabled() ? theme::sub : theme::dim); g.setFont(theme::font(11.f));
            g.drawFittedText(label, r.removeFromTop(14), juce::Justification::centred, 1);
        }
        g.setColour(isEnabled() ? theme::well : theme::panel); g.fillRoundedRectangle(r.toFloat().reduced(1.f), 4.f);
        const bool hl = highlighted && highlighted();
        g.setColour(!isEnabled() ? theme::dim : hl ? theme::lock : colour); g.setFont(theme::font(13.f, hl));
        const int v = get ? get() : 0;
        g.drawFittedText(fmt ? fmt(v) : juce::String(v), r, juce::Justification::centred, 1);
    }
    void mouseDown(const juce::MouseEvent &) override { start = get ? get() : 0; }
    void mouseDrag(const juce::MouseEvent &e) override {
        if (!set) return;
        set(juce::jlimit(lo, hi, start - juce::roundToInt((float)e.getDistanceFromDragStartY() / pixelsPerStep)));
        repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent &) override { if (set) set(def); repaint(); }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override {
        if (!set || !get) return;
        set(juce::jlimit(lo, hi, get() + (w.deltaY > 0 ? 1 : -1))); repaint();
    }
private:
    int start = 0;
};

/** titled group that lays out its children in a row (wrapping) */
struct Group : juce::Component {
    juce::String title;
    juce::Colour accent = theme::sub;
    int cellW = 64, cellH = 76;
    std::vector<std::unique_ptr<juce::Component>> items;
    template <typename T> T *add(std::unique_ptr<T> c) { auto *p = c.get(); addAndMakeVisible(*p); items.push_back(std::move(c)); return p; }
    int columns = 0;   // 0 = as many as fit
    int preferredWidth(int maxW) const {
        const int n = (int)items.size(); if (n == 0) return 120;
        int cols = columns > 0 ? columns : juce::jmax(1, juce::jmin(n, (maxW - 12) / cellW));
        return juce::jmax(cols * cellW + 12, 110);
    }
    int preferredHeight(int w) const {
        const int n = (int)items.size();
        int cols = columns > 0 ? columns : juce::jmax(1, (w - 12) / cellW);
        int rows = juce::jmax(1, (n + cols - 1) / cols);
        return 22 + rows * cellH + 6;
    }
    void paint(juce::Graphics &g) override {
        g.setColour(theme::panel); g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.f);
        g.setColour(accent); g.setFont(theme::font(12.f, true));
        g.drawText(title.toUpperCase(), 9, 3, getWidth() - 12, 17, juce::Justification::centredLeft);
    }
    void resized() override {
        const int w = getWidth();
        int cols = columns > 0 ? columns : juce::jmax(1, (w - 12) / cellW);
        int x0 = 6, y0 = 22;
        for (size_t i = 0; i < items.size(); ++i) {
            int c = (int)i % cols, r = (int)i / cols;
            items[i]->setBounds(x0 + c * cellW, y0 + r * cellH, cellW, cellH);
        }
    }
};

/** lays groups out left-to-right, wrapping onto new rows */
inline int flowLayout(std::vector<Group *> groups, juce::Rectangle<int> area, int gap = 8) {
    int x = area.getX(), y = area.getY(), rowH = 0;
    for (auto *g : groups) {
        if (!g->isVisible()) continue;
        int w = juce::jmin(g->preferredWidth(area.getWidth()), area.getWidth());
        if (x > area.getX() && x + w > area.getRight()) { x = area.getX(); y += rowH + gap; rowH = 0; }
        int h = g->preferredHeight(w);
        g->setBounds(x, y, w, h);
        x += w + gap; rowH = juce::jmax(rowH, h);
    }
    return y + rowH - area.getY();
}
