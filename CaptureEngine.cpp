#include "CaptureEngine.h"

void CaptureEngine::prepare (double newRate)
{
    const juce::ScopedLock lock (resizeLock);
    gain = 0.0f; wrote = false;
    if (juce::approximatelyEqual (newRate, rate)) return;

    const auto old = recordedAudio();
    const double oldRate = rate;
    const int oldStart = first.load();
    rate = newRate;
    first = 0; last = 0;
    take.setSize (2, (int) (capacitySeconds * rate));
    take.clear();
    setRendered ({}, {});
    if (old.getNumSamples() > 0) load (old, (int) (oldStart * rate / oldRate), oldRate);
}

// 'source' empieza en la muestra 0 de la canción; 'start' es donde empezó la grabación.
void CaptureEngine::load (const juce::AudioBuffer<float>& source, int start, double sourceRate)
{
    const juce::ScopedLock lock (resizeLock);
    if (rate <= 0.0)
    {
        rate = sourceRate;
        take.setSize (2, (int) (capacitySeconds * rate));
    }
    take.clear();
    const double ratio = sourceRate / rate;
    const int n = juce::jmin (take.getNumSamples(), (int) (source.getNumSamples() / ratio));
    for (int c = 0; c < 2 && n > 0; ++c)
    {
        juce::LagrangeInterpolator interpolator;
        if (juce::approximatelyEqual (ratio, 1.0)) take.copyFrom (c, 0, source, c, 0, n);
        else interpolator.process (ratio, source.getReadPointer (c), take.getWritePointer (c), n, source.getNumSamples(), 0);
    }
    first = juce::jlimit (0, n, start);
    last = n;
    recording = false;
    ++revision;
}

void CaptureEngine::clear()
{
    const juce::ScopedLock lock (resizeLock);
    recording = false;
    first = 0; last = 0;
    take.clear();
    setRendered ({}, {});
    ++revision;
}

juce::AudioBuffer<float> CaptureEngine::recordedAudio() const
{
    const juce::ScopedLock lock (resizeLock);
    juce::AudioBuffer<float> out (2, end());
    for (int c = 0; c < 2 && end() > 0; ++c) out.copyFrom (c, 0, take, c, 0, out.getNumSamples());
    return out;
}

void CaptureEngine::setRendered (juce::AudioBuffer<float> audio, juce::SparseSet<int> zones)
{
    const juce::SpinLock::ScopedLockType lock (renderLock);
    std::swap (rendered, audio);
    std::swap (active, zones);
}

void CaptureEngine::process (juce::AudioBuffer<float>& buffer, bool hostPlaying, juce::int64 hostSample) noexcept
{
    const int num = buffer.getNumSamples(), channels = buffer.getNumChannels();
    playing = hostPlaying;
    if (channels == 0 || take.getNumSamples() == 0) return;

    if (! hostPlaying)
    {
        if (wrote) { recording = false; wrote = false; ++revision; } // al parar FL se apaga REC
        gain = 0.0f;
        return;
    }
    const int pos = (int) juce::jlimit<juce::int64> (0, take.getNumSamples(), hostSample);
    position = pos;

    if (recording.load())
    {
        const int n = juce::jmin (num, take.getNumSamples() - pos);
        if (n <= 0) return;
        for (int c = 0; c < 2; ++c)
            take.copyFrom (c, pos, buffer, juce::jmin (c, channels - 1), 0, n);
        if (last.load() == 0 || pos < first.load()) first = pos;
        if (pos + n > last.load()) last.store (pos + n, std::memory_order_release);
        wrote = true;
        ++revision;
        return;
    }

    wrote = false;
    const juce::SpinLock::ScopedTryLockType lock (renderLock);
    if (! lock.isLocked()) return;
    const float step = 1.0f / (float) juce::jmax (1.0, 0.003 * rate);
    for (int i = 0; i < num; ++i)
    {
        const int at = pos + i;
        const bool on = at < rendered.getNumSamples() && active.contains (at);
        gain = juce::jlimit (0.0f, 1.0f, gain + (on ? step : -step));
        if (gain <= 0.0f) continue;
        for (int c = 0; c < channels; ++c)
        {
            const float wet = at < rendered.getNumSamples() ? rendered.getSample (juce::jmin (c, 1), at) : 0.0f;
            buffer.setSample (c, i, buffer.getSample (c, i) * (1.0f - gain) + wet * gain);
        }
    }
}
