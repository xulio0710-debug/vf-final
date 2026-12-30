#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace vfcs
{
namespace colours
{
    const juce::Colour background { 0xff050d11 }, card { 0xff0a171c }, well { 0xff061014 }, line { 0xff1d3a42 },
                       cyan { 0xff2ff3ee }, text { 0xffe8f4f5 }, dim { 0xff8fa9ae };
}

struct Effect { const char* name; juce::uint32 colour; const char* icon; const char* info; };
extern const Effect effects[7];

juce::Font font (float height, bool bold = true);
void drawCard (juce::Graphics&, juce::Rectangle<float>, float corner, juce::Colour fill = colours::card,
               juce::Colour edge = colours::line);
void drawIcon (juce::Graphics&, const char* svgPath, juce::Rectangle<float>, juce::Colour);

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};
}
