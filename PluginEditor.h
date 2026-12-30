#pragma once
#include "PluginProcessor.h"
#include "GUI/VFCSComponents.h"
#include "GUI/VFCSWaveform.h"

// Arrastrar: WAV a la playlist. Clic: guardar como...
struct DragButton : juce::TextButton
{
    using juce::TextButton::TextButton;
    std::function<void()> onDragOut;
    bool dragged = false;
    void mouseDown (const juce::MouseEvent& e) override { dragged = false; juce::TextButton::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (isEnabled() && ! dragged && e.getDistanceFromDragStart() > 8) { dragged = true; onDragOut(); }
    }
};

class VFCSCanvas : public juce::Component, private juce::Timer
{
public:
    static constexpr int width = 1100, height = 852;
    explicit VFCSCanvas (VFCSProcessor&);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    void chooseEffect (int);
    void showPresets();
    void showSettings();
    void exportAs();

    VFCSProcessor& processor;
    VFCSWaveform waveform;
    vfcs::EffectPanel panel;
    ResultView resultView;
    juce::OwnedArray<vfcs::EffectButton> effectButtons;
    juce::TextButton presets { "Presets" }, settings { "Settings" }, rec { "REC" },
                     undoTool { "Undo" }, redoTool { "Redo" }, clearTool { "Clear all" };
    DragButton drag { "Drag to FL" };
    std::unique_ptr<juce::FileChooser> chooser;
};

class VFCSEditor : public juce::AudioProcessorEditor
{
public:
    explicit VFCSEditor (VFCSProcessor&);
    ~VFCSEditor() override;
    void resized() override;
private:
    vfcs::LookAndFeel lookAndFeel;
    VFCSCanvas canvas;
    juce::TooltipWindow tooltips { this };
};
