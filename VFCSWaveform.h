#pragma once
#include "../PluginProcessor.h"
#include "VFCSLookAndFeel.h"
#include "../DSP/Renderer.h"

// Antes / después. Arrastrando la fila "After" se coloca el efecto con precisión.
class ResultView : public juce::Component
{
public:
    explicit ResultView (VFCSProcessor& p) : processor (p) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    int effect = 0;
private:
    VFCSProcessor& processor;
    int delta = 0, span = 1; // desplazamiento mientras se arrastra, y muestras visibles
};

class VFCSWaveform : public juce::Component, private juce::ScrollBar::Listener
{
public:
    explicit VFCSWaveform (VFCSProcessor&);
    ~VFCSWaveform() override { scroll.removeListener (this); }
    void paint (juce::Graphics&) override;
    void resized() override { scroll.setBounds (12, getHeight() - 14, getWidth() - 24, 10); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void refreshWords();

    int effect = 0; // único efecto seleccionado
private:
    enum class Grab { none, move, left, right };
    struct Hit { int index = -1; Grab grab = Grab::none; };
    Hit hitTestClip (juce::Point<float>) const;
    void scrollBarMoved (juce::ScrollBar*, double newStart) override;
    void setView (int start, int length);
    juce::Range<int> view() const;
    int sampleAt (float x) const;
    float xFor (int sample) const;

    VFCSProcessor& processor;
    juce::ScrollBar scroll { false };
    std::vector<juce::Range<float>> peaks;
    std::vector<juce::Range<int>> words;
    juce::Range<int> zoom, cached, drag;
    int cachedRevision = -1, anchor = 0, hover = -1, wordRevision = -1;
    bool zoomed = false, edited = false;
    Hit hit;
    Clip original;
};
