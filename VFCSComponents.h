#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "VFCSLookAndFeel.h"

namespace vfcs
{
using APVTS = juce::AudioProcessorValueTreeState;

class Knob : public juce::Component
{
public:
    Knob (APVTS&, const juce::String& id, const juce::String& title, juce::Colour accent);
    void paint (juce::Graphics&) override;
    void resized() override { slider.setBounds (getLocalBounds().withTrimmedTop (18)); }
private:
    juce::String title;
    juce::Slider slider { juce::Slider::RotaryVerticalDrag, juce::Slider::TextBoxBelow };
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

class Toggle : public juce::ToggleButton
{
public:
    Toggle (APVTS&, const juce::String& id);
private:
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

class Segmented : public juce::Component
{
public:
    Segmented (APVTS&, const juce::String& id);
    void resized() override;
private:
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// Tarjeta de efecto: icono, nombre y color
class EffectButton : public juce::Button
{
public:
    explicit EffectButton (int i) : juce::Button (effects[i].name), index (i) {}
    void paintButton (juce::Graphics&, bool, bool) override;
    bool focused = false;
private:
    int index;
};

// Solo muestra los controles del efecto elegido
class EffectPanel : public juce::Component
{
public:
    explicit EffectPanel (APVTS& s) : state (s) { show (0); }
    void show (int effect);
    void paint (juce::Graphics&) override;
private:
    APVTS& state;
    juce::OwnedArray<juce::Component> controls;
    int current = 0;
};
}
