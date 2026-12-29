#pragma once
#include "PluginProcessor.h"

// The panel is drawn on a fixed 1280 x 700 surface and scaled to the window, so it stays sharp at any size.
struct Look : juce::LookAndFeel_V4
{
    Look();
    juce::Font text (float px, bool bold = false) const;
    juce::Font title (float px) const;
    juce::Font getPopupMenuFont() override { return text (17.0f); }
    juce::Typeface::Ptr medium, semi, cinzel;
};

struct Knob : juce::Slider
{
    Knob (QMProcessor&, const juce::String& id, const juce::String& label, bool big, int steps, std::vector<std::pair<float, juce::String>> numbers, Look&);
    void paint (juce::Graphics&) override;
    void startedDragging() override { proc.remember (id); }
    void valueChanged() override { repaint(); }
    QMProcessor& proc; juce::String id, label; bool big; int steps; std::vector<std::pair<float, juce::String>> numbers; Look& look;
    juce::RangedAudioParameter& param; juce::Path body;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
};

struct Lever : juce::Button
{
    Lever (QMProcessor&, const juce::String& id, const juce::String& label, const juce::String& on, const juce::String& off, bool inverted, Look&);
    void paintButton (juce::Graphics&, bool, bool) override;
    void clicked() override;
    using juce::Button::clicked;
    bool isOn() const { return (param.getValue() > 0.5f) != inverted; }
    QMProcessor& proc; juce::String id, label, on, off; bool inverted; Look& look; juce::RangedAudioParameter& param; juce::ParameterAttachment attach;
};

struct Flat : juce::Button
{
    enum Style { quiet, segment, metal, name, arrowLeft, arrowRight };
    Flat (const juce::String& t, Style s, Look& l) : juce::Button (t), style (s), look (l) { setWantsKeyboardFocus (true); }
    void paintButton (juce::Graphics&, bool, bool) override;
    Style style; Look& look;
};

struct Meter : juce::Component, juce::SettableTooltipClient
{
    explicit Meter (Look&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void setMode (int);
    void update (float reduction, float inDb, float outDb, bool clip);
    Look& look; int mode = 0; float pos = 1.0f; bool lit = false; juce::uint32 litUntil = 0;
};

struct Tube : juce::Component
{
    Tube() { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
    void update (float level, bool power);
    float glow = 0.0f, shown = -1.0f;
};

struct Panel : juce::Component
{
    explicit Panel (QMProcessor&);
    ~Panel() override;
    void paint (juce::Graphics&) override;
    void refresh();
    void presetMenu();
    QMProcessor& proc; Look look;
    juce::Image backdrop; float backdropScale = 0;
    std::vector<std::unique_ptr<Knob>> knobs;
    Lever power, autoGain, link;
    Meter meter; Tube tubes[2];
    Flat prev, next, preset, undo, redo, a, b; std::vector<std::unique_ptr<Flat>> os, modes;
    int lastClip = 0;
};

class QMEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit QMEditor (QMProcessor&);
    ~QMEditor() override { stopTimer(); }
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1b1718)); }
    void refresh() { panel.refresh(); }
    Panel panel;
private:
    void timerCallback() override { panel.refresh(); }
    QMProcessor& proc;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (QMEditor)
};
