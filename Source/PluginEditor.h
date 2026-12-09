#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

namespace Colours_
{
    const juce::Colour bg       { 0xff0e1016 };
    const juce::Colour panel    { 0xff171a24 };
    const juce::Colour panelHi  { 0xff222636 };
    const juce::Colour text     { 0xffe8eaf2 };
    const juce::Colour dim      { 0xff8a90a6 };
    const juce::Colour accent   { 0xff8b5cff }; // violet = corrected output
    const juce::Colour accent2  { 0xff22d3ee }; // cyan
    const juce::Colour input    { 0xfff5a524 }; // orange = raw input pitch
}

//==============================================================================
class TuneLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TuneLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

//==============================================================================
class PitchView : public juce::Component
{
public:
    explicit PitchView (AyzeeTuneProcessor& p) : proc (p) {}
    void pushFrame();
    void paint (juce::Graphics&) override;

private:
    AyzeeTuneProcessor& proc;
    static constexpr int kLen = 240;
    std::array<float, kLen> inHist {}, outHist {};
    int write = 0;
    float centre = 60.0f;
    int lastTarget = -1;
    float lastCents = 0.0f;
    float shownInHz = 0.0f;
};

//==============================================================================
class NoteStrip : public juce::Component
{
public:
    explicit NoteStrip (AyzeeTuneProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void resized() override;

private:
    juce::Rectangle<float> keyBounds (int pc) const;
    AyzeeTuneProcessor& proc;
};

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& title,
          const juce::String& suffix, int decimals, bool big = false);
    void resized() override;
    void paint (juce::Graphics&) override;

    juce::Slider slider;

private:
    juce::String title;
    bool isBig;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

//==============================================================================
class AyzeeTuneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AyzeeTuneEditor (AyzeeTuneProcessor&);
    ~AyzeeTuneEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    AyzeeTuneProcessor& proc;
    TuneLookAndFeel lnf;

    PitchView pitchView;
    NoteStrip notes;

    juce::ComboBox keyBox, scaleBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt;

    Knob retune, amount, humanize, formant, transpose, mix;

    juce::ToggleButton midiToggle { "MIDI-Steuerung" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> midiAtt;

    juce::TextButton presetHard { "HARD TUNE" }, presetPop { "POP" }, presetNatural { "NATUERLICH" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AyzeeTuneEditor)
};
