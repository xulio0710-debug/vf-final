#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/CaptureEngine.h"

class VFCSProcessor : public juce::AudioProcessor
{
public:
    VFCSProcessor();

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "VFCS"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Pintura (hilo de interfaz)
    void paintRange (juce::Range<int>, int effect, bool erase);
    void removeClip (int index);
    void beginEdit() { push(); }                  // antes de mover o estirar un bloque
    void editClip (int index, Clip);
    int clipFor (int effect) const;               // bloque seleccionado o el último de ese efecto
    void undo();
    void redo();
    void clearAll();     // grabación y efectos; se puede deshacer
    void toggleRecord();
    void update (bool force = false); // vuelve a renderizar si algo cambió
    juce::File exportToFile (juce::File target = {});
    void applyPreset (int index);
    static juce::StringArray presetNames();

    int stutterLead() const; // muestras que ocupan las repeticiones
    int stutterSlice() const;

    juce::AudioProcessorValueTreeState apvts;
    CaptureEngine capture;
    Clips clips;
    int selected = -1;
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<int> sigNum { 4 }, sigDen { 4 };
    std::atomic<double> gridOrigin { 0.0 }; // muestra del compás 1 según FL
    juce::CriticalSection viewLock;         // protege el resultado que dibuja la interfaz
    juce::AudioBuffer<float> result;
    juce::SparseSet<int> zones;

private:
    struct Snapshot { Clips clips; std::shared_ptr<const juce::AudioBuffer<float>> take; int start; };
    void push();
    Snapshot snapshot();
    void restore (const Snapshot&);
    std::vector<Snapshot> history, future;
    std::shared_ptr<const juce::AudioBuffer<float>> cachedTake;
    int cachedRevision = -1;
    juce::String signature;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VFCSProcessor)
};
