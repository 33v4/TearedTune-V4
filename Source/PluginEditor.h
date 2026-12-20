#pragma once
#include "PluginProcessor.h"
#include <array>
#include <functional>

//==============================================================================
namespace tc   // TearedTune colours
{
    inline const juce::Colour bg0     { 0xff080a11 };
    inline const juce::Colour bg1     { 0xff0f1320 };
    inline const juce::Colour panelA  { 0xff161b2c };
    inline const juce::Colour panelB  { 0xff10141f };
    inline const juce::Colour stroke  { 0xff252c44 };
    inline const juce::Colour text    { 0xffeaeefa };
    inline const juce::Colour dim     { 0xff7882a2 };
    inline const juce::Colour cyan    { 0xff35e4ff };
    inline const juce::Colour violet  { 0xffa86bff };
    inline const juce::Colour pink    { 0xffff5fa8 };

    inline juce::Font font (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
    }
}

//==============================================================================
class TTLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TTLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return tc::font (13.0f); }
    juce::Font getPopupMenuFont() override { return tc::font (13.0f); }
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& title,
          std::function<juce::String (double)> formatter);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::String title;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
class PitchScope : public juce::Component
{
public:
    explicit PitchScope (TearedTuneProcessor&);
    void tick();
    void paint (juce::Graphics&) override;
private:
    static constexpr int N = 240;
    TearedTuneProcessor& proc;
    std::array<float, N> hin, hout;
    int head = 0, target = -1;
    uint16_t mask = 0xFFF;
    float centre = 60.0f;
    bool haveCentre = false;
};

//==============================================================================
class NoteKeyboard : public juce::Component
{
public:
    std::function<void (int)> onToggle;
    void setState (uint16_t m, int active, int root);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
private:
    int pcAt (juce::Point<float>) const;
    juce::Rectangle<float> keyRect (int pc) const;
    uint16_t mask = 0xFFF; int active = -1, root = -1, hover = -1;
};

//==============================================================================
class Readout : public juce::Component
{
public:
    explicit Readout (TearedTuneProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    TearedTuneProcessor& proc;
};

//==============================================================================
class TearedTuneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TearedTuneEditor (TearedTuneProcessor&);
    ~TearedTuneEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick();                        // also callable manually (used for offline screenshots)
private:
    void timerCallback() override { tick(); }
    void toggleNote (int pc);
    static void setBool (juce::RangedAudioParameter*, bool);

    TearedTuneProcessor& proc;
    TTLookAndFeel lnf;                  // must outlive the child components

    juce::ComboBox keyBox, scaleBox, rangeBox;
    juce::ToggleButton midiButton { "MIDI" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt, rangeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> midiAtt;

    PitchScope scope;
    NoteKeyboard keyboard;
    Readout readout;
    Knob speed, humanize, amount, transpose, detune, mix, output;

    juce::Rectangle<int> scopePanel, speedPanel, kbPanel, knobPanel, rowPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TearedTuneEditor)
};
