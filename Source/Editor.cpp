#include "Processor.h"
namespace {
const juce::Colour bg (0xff1b1e27), side (0xff222531), ink (0xffe4e6f0), dim (0xff8b8fa0), accent (0xffaab0f5);

struct Look : juce::LookAndFeel_V4 {
    Look() {
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff15171f));
        setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        setColour (juce::TextButton::buttonOnColourId, accent.withAlpha (0.25f));
        setColour (juce::TextButton::textColourOffId, dim);
        setColour (juce::TextButton::textColourOnId, ink);
        setColour (juce::Slider::thumbColourId, ink);
        setColour (juce::Slider::trackColourId, accent);
        setColour (juce::Slider::backgroundColourId, juce::Colour (0xff101218));
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float t, float a0, float a1, juce::Slider& s) override {
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6);
        const float rad = juce::jmin (r.getWidth(), r.getHeight()) / 2;
        auto c = r.getCentre();
        g.setColour (juce::Colour (0xff282b37)); g.fillEllipse (c.x - rad + 7, c.y - rad + 7, 2 * rad - 14, 2 * rad - 14);
        auto arc = [&] (float to, juce::Colour col) { juce::Path p; p.addCentredArc (c.x, c.y, rad, rad, 0, a0, to, true);
            g.setColour (col); g.strokePath (p, { 6.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded }); };
        arc (a1, juce::Colour (0xff13151c));
        arc (a0 + t * (a1 - a0), accent);
        g.setColour (ink); g.setFont (juce::FontOptions (rad > 50 ? 22.f : 13.f));
        g.drawText (s.getTextFromValue (s.getValue()), r, juce::Justification::centred);
    }
};

struct Graph : juce::Component {
    SilqProcessor& p; int drag = -1;
    Graph (SilqProcessor& pr) : p (pr) {}
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().withTrimmedLeft (36).withTrimmedTop (24); }
    float fx (float f) const { return plot().getX() + plot().getWidth() * std::log (f / 40.f) / std::log (500.f); }
    float xf (float x) const { return 40.f * std::pow (500.f, (x - plot().getX()) / plot().getWidth()); }
    float dy (float d) const { return plot().getY() + plot().getHeight() * (-d + 1.f) / 24.f; }
    float yd (float y) const { return 1.f - (y - plot().getY()) * 24.f / plot().getHeight(); }
    juce::Point<float> node (int i) const { const float f = p.value ("f" + juce::String (i)); return { fx (f), dy (p.curveDb (f)) }; }

    void paint (juce::Graphics& g) override {
        auto a = plot();
        g.setFont (juce::FontOptions (13.f));
        for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f }) {
            g.setColour (ink.withAlpha (0.08f)); g.drawVerticalLine ((int) fx (f), a.getY(), a.getBottom());
            if (f == 100.f || f == 1000.f || f == 10000.f) { g.setColour (dim);
                g.drawText (f == 100 ? "100" : f == 1000 ? "1k" : "10k", (int) fx (f) - 20, 0, 40, 20, juce::Justification::centred); }
        }
        for (int d : { 0, -6, -12, -18 }) { g.setColour (dim); g.drawText (juce::String (d), 0, (int) dy ((float) d) - 8, 28, 16, juce::Justification::right);
            g.setColour (ink.withAlpha (0.08f)); g.drawHorizontalLine ((int) dy ((float) d), a.getX(), a.getRight()); }
        g.saveState(); g.reduceClipRegion (a.toNearestInt());

        const int N = p.fftSize; const float sr = (float) p.getSampleRateSafe();
        juce::Path curve, spec, red;
        spec.startNewSubPath (a.getX(), a.getBottom()); red.startNewSubPath (a.getX(), dy (0));
        for (float x = a.getX(); x <= a.getRight() + 2; x += 2) {
            const int k0 = juce::jlimit (0, N / 2, (int) (xf (x) * N / sr)), k1 = juce::jlimit (k0, N / 2, (int) (xf (x + 2) * N / sr));
            float s = -120, r = 0;
            for (int k = k0; k <= k1; ++k) { s = juce::jmax (s, p.specDb[k].load()); r = juce::jmax (r, p.redDb[k].load()); }
            spec.lineTo (x, juce::jmap (juce::jlimit (-90.f, 0.f, s), -90.f, 0.f, a.getBottom(), a.getY() + a.getHeight() * 0.35f));
            red.lineTo (x, dy (-r));
            const float y = dy (p.curveDb (xf (x)));
            if (x == a.getX()) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
        }
        juce::Path fill (curve); fill.lineTo (a.getRight() + 2, a.getBottom()); fill.lineTo (a.getX(), a.getBottom()); fill.closeSubPath();
        g.setColour (juce::Colour (0xff6c8fc0).withAlpha (0.35f)); g.fillPath (fill);
        spec.lineTo (a.getRight(), a.getBottom()); spec.closeSubPath();
        g.setColour (ink.withAlpha (0.22f)); g.fillPath (spec);
        red.lineTo (a.getRight(), dy (0)); red.closeSubPath();
        g.setColour (accent.withAlpha (0.45f)); g.fillPath (red);
        const float dash[] { 8, 6 };
        g.setColour (dim); g.drawDashedLine ({ a.getX(), dy (-p.value ("depth")), a.getRight(), dy (-p.value ("depth")) }, dash, 2);
        g.setColour (ink); g.strokePath (curve, juce::PathStrokeType (2.5f));
        g.restoreState();
        for (int i = 0; i < SilqProcessor::nodes; ++i) {
            auto c = node (i);
            if (i == drag) { g.setColour (accent.withAlpha (0.3f)); g.fillEllipse (c.x - 18, c.y - 18, 36, 36); }
            g.setColour (ink); g.fillEllipse (c.x - 8, c.y - 8, 16, 16);
        }
    }
    void gesture (bool start) {
        for (auto* n : { "f", "g" }) if (auto* q = p.apvts.getParameter (n + juce::String (drag)))
            { if (start) q->beginChangeGesture(); else q->endChangeGesture(); }
    }
    void mouseDown (const juce::MouseEvent& e) override {
        for (int i = 0; i < SilqProcessor::nodes; ++i)
            if (node (i).getDistanceFrom (e.position) < 16) { drag = i; gesture (true); return; }
    }
    void mouseDrag (const juce::MouseEvent& e) override {
        if (drag < 0) return;
        const juce::String n (drag);
        p.set ("f" + n, juce::jlimit (40.f, 18000.f, xf (e.position.x)));
        // Move the node by the difference between pointer and current curve
        p.set ("g" + n, juce::jlimit (-12.f, 12.f, p.value ("g" + n) + yd (e.position.y) - p.curveDb (p.value ("f" + n))));
    }
    void mouseUp (const juce::MouseEvent&) override { if (drag >= 0) gesture (false); drag = -1; }
    void mouseDoubleClick (const juce::MouseEvent& e) override {
        for (int i = 0; i < SilqProcessor::nodes; ++i)
            if (node (i).getDistanceFrom (e.position) < 16) p.set ("g" + juce::String (i), 0);
    }
};

// Fixed 1000 x 562 canvas, scaled by the editor
struct Panel : juce::Component, juce::Timer {
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    SilqProcessor& p; Look look; Graph graph;
    juce::Slider s[7]; std::unique_ptr<SA> sa[7];
    juce::ComboBox presets;
    juce::TextButton prev { "<" }, next { ">" }, a { "A" }, b { "B" }, power { "ON" }, delta { "Delta" }, hard { "Hard mode" }, adv { "Advanced" }, liveBtn { "LIVE" };
    std::unique_ptr<BA> da, ha, la;

    Panel (SilqProcessor& pr) : p (pr), graph (pr) {
        setLookAndFeel (&look);
        const char* ids[] { "depth", "sharp", "mix", "sens", "attack", "release", "output" };
        const char* suffix[] { " dB", "", "%", "", " ms", " ms", " dB" };
        for (int i = 0; i < 7; ++i) {
            const bool knob = i < 3;
            s[i].setSliderStyle (knob ? juce::Slider::RotaryHorizontalVerticalDrag : juce::Slider::LinearHorizontal);
            s[i].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            addAndMakeVisible (s[i]);
            sa[i] = std::make_unique<SA> (p.apvts, ids[i], s[i]);
            const juce::String sf (suffix[i]); const int dec = (i == 2 || i >= 4 && i <= 5) ? 0 : 1;
            s[i].textFromValueFunction = [sf, dec, i] (double v) { return juce::String (i == 0 ? -v : v, dec) + sf; };
            s[i].onValueChange = [this] { repaint(); };
        }
        for (auto* c : std::initializer_list<juce::Component*> { &graph, &presets, &prev, &next, &a, &b, &power, &delta, &hard, &adv, &liveBtn })
            addAndMakeVisible (c);
        presets.addItemList (SilqProcessor::presetNames(), 1);
        presets.setSelectedId (p.preset + 1, juce::dontSendNotification);
        presets.onChange = [this] { p.applyPreset (presets.getSelectedId() - 1); };
        prev.onClick = [this] { presets.setSelectedId ((p.preset + 4) % 5 + 1); };
        next.onClick = [this] { presets.setSelectedId ((p.preset + 1) % 5 + 1); };
        a.onClick = [this] { p.toggleAB (0); }; b.onClick = [this] { p.toggleAB (1); };
        delta.setClickingTogglesState (true); liveBtn.setClickingTogglesState (true);
        la = std::make_unique<BA> (p.apvts, "live", liveBtn); hard.setClickingTogglesState (true);
        da = std::make_unique<BA> (p.apvts, "delta", delta);
        ha = std::make_unique<BA> (p.apvts, "hard", hard);
        power.onClick = [this] { p.set ("bypass", p.value ("bypass") > 0.5f ? 0.f : 1.f); };
        adv.onClick = [this] { hard.setVisible (! hard.isVisible()); s[6].setVisible (hard.isVisible()); repaint(); };
        hard.setVisible (false); s[6].setVisible (false);

        setSize (1000, 562);
        s[0].setBounds (35, 125, 140, 140);
        s[1].setBounds (35, 320, 70, 70); s[2].setBounds (35, 395, 70, 70);
        power.setBounds (28, 498, 48, 34); delta.setBounds (100, 498, 80, 34);
        presets.setBounds (236, 18, 232, 36); prev.setBounds (484, 20, 32, 32); next.setBounds (524, 20, 32, 32);
        a.setBounds (580, 20, 32, 32); b.setBounds (616, 20, 32, 32);
        graph.setBounds (226, 80, 754, 368);
        for (int i = 0; i < 3; ++i) s[3 + i].setBounds (238 + i * 208, 500, 172, 24);
        adv.setBounds (866, 490, 106, 34);
        hard.setBounds (866, 20, 108, 32); s[6].setBounds (745, 30, 110, 24); liveBtn.setBounds (664, 20, 72, 32);
        startTimerHz (30);
    }
    ~Panel() override { setLookAndFeel (nullptr); }
    void timerCallback() override {
        a.setToggleState (p.abSlot == 0, juce::dontSendNotification);
        b.setToggleState (p.abSlot == 1, juce::dontSendNotification);
        const bool on = p.value ("bypass") < 0.5f;
        power.setToggleState (on, juce::dontSendNotification); power.setButtonText (on ? "ON" : "OFF");
        if (presets.getSelectedId() != p.preset + 1) presets.setSelectedId (p.preset + 1, juce::dontSendNotification);
        graph.repaint();
    }
    void paint (juce::Graphics& g) override {
        g.fillAll (bg); g.setColour (side); g.fillRect (0, 0, 210, 562);
        g.setColour (ink); g.setFont (juce::FontOptions (44.f).withKerningFactor (0.3f));
        g.drawText ("SILQ", 30, 24, 170, 48, juce::Justification::left);
        g.setFont (juce::FontOptions (11.f).withKerningFactor (0.12f));
        g.drawText ("WM  R SUPPRESSOR", 30, 72, 175, 16, juce::Justification::left);
        g.setColour (dim.withAlpha (0.4f)); g.fillRect (28, 103, 154, 1);
        g.setColour (ink); g.setFont (juce::FontOptions (15.f));
        g.drawText ("Depth", 35, 270, 140, 20, juce::Justification::centred);
        g.drawText ("Sharpness", 115, 345, 90, 20, juce::Justification::left);
        g.drawText ("Mix", 115, 420, 90, 20, juce::Justification::left);
        const char* names[] { "Sensitivity", "Attack", "Release" };
        for (int i = 0; i < 3; ++i) {
            const int x = 226 + i * 208;
            g.setColour (ink.withAlpha (0.09f)); g.drawRoundedRectangle ((float) x, 466.f, 196.f, 72.f, 16.f, 1.f);
            g.setColour (ink); g.drawText (names[i], x + 16, 474, 100, 20, juce::Justification::left);
            g.drawText (s[3 + i].getTextFromValue (s[3 + i].getValue()), x + 90, 474, 90, 20, juce::Justification::right);
        }
        if (s[6].isVisible()) { g.setFont (juce::FontOptions (11.f));
            g.drawText ("Output " + s[6].getTextFromValue (s[6].getValue()), 745, 12, 110, 16, juce::Justification::centred); }
    }
};

struct Editor : juce::AudioProcessorEditor {
    Panel panel;
    Editor (SilqProcessor& p) : AudioProcessorEditor (p), panel (p) {
        addAndMakeVisible (panel);
        setResizable (true, true);
        getConstrainer()->setFixedAspectRatio (1000.0 / 562.0);
        setResizeLimits (750, 422, 2000, 1124);
        setSize (1000, 562);
    }
    void resized() override { panel.setTransform (juce::AffineTransform::scale (getWidth() / 1000.f)); }
};
}
juce::AudioProcessorEditor* SilqProcessor::createEditor() { return new Editor (*this); }
