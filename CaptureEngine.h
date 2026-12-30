#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>

static constexpr int numEffects = 7;
// Cada pintada es un bloque independiente que se puede mover. offset desplaza solo el resultado.
struct Clip
{
    int effect = 0, start = 0, end = 0, offset = 0;
    bool operator== (const Clip& o) const { return effect == o.effect && start == o.start && end == o.end && offset == o.offset; }
};
using Clips = std::vector<Clip>;

// Toma sincronizada con la línea de tiempo del host: la muestra N es la muestra N de la canción.
class CaptureEngine
{
public:
    static constexpr double capacitySeconds = 300.0;

    void prepare (double sampleRate);
    void process (juce::AudioBuffer<float>&, bool hostPlaying, juce::int64 hostSample) noexcept;
    void setRendered (juce::AudioBuffer<float>, juce::SparseSet<int>);
    void load (const juce::AudioBuffer<float>&, int start, double sourceRate);
    void clear();
    juce::AudioBuffer<float> recordedAudio() const; // desde 0 hasta el final grabado

    double sampleRate() const noexcept { return rate; }
    int start() const noexcept { return first.load(); }
    int end() const noexcept   { return last.load (std::memory_order_acquire); }
    const float* data (int channel) const noexcept { return take.getReadPointer (channel); }

    std::atomic<bool> recording { false }, playing { false };
    std::atomic<int> position { 0 }, revision { 0 };
    juce::CriticalSection resizeLock; // nunca en process()

private:
    juce::AudioBuffer<float> take, rendered;
    juce::SparseSet<int> active;
    juce::SpinLock renderLock;
    double rate = 0.0;
    std::atomic<int> first { 0 }, last { 0 };
    float gain = 0.0f;
    bool wrote = false;
};
