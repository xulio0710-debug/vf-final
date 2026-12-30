#pragma once
#include "StutterEngine.h"

// Las dos devuelven solo la señal de reverb, para sumarla a la voz.
struct ReverbEngine
{
    static Audio wet (const Audio& in, double sr, float size, float decay, float tone)
    {
        const int len = in.getNumSamples(), tail = (int) (decay * sr);
        Audio out (2, len + tail);
        out.clear();
        for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, in, c, 0, len);
        juce::Reverb reverb;
        reverb.setSampleRate (sr);
        reverb.setParameters ({ 0.3f + 0.69f * size, 1.0f - tone, 1.0f, 0.0f, 1.0f, 0.0f });
        reverb.processStereo (out.getWritePointer (0), out.getWritePointer (1), out.getNumSamples());
        for (int c = 0; c < 2; ++c)
            out.applyGainRamp (c, len, tail, 1.0f, 0.0f);
        return out;
    }
};

struct BackverbEngine // reverb al revés: termina justo donde empieza la zona pintada
{
    static Audio swell (const Audio& word, double sr, float size, float decay, float tone)
    {
        Audio reversed (word);
        reversed.reverse (0, reversed.getNumSamples());
        const auto wet = ReverbEngine::wet (reversed, sr, size, decay, tone);
        const int tail = (int) (decay * sr);
        const int from = juce::jmin (word.getNumSamples(), (int) (0.08 * sr));
        Audio out (2, tail);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < tail; ++i)
                out.setSample (c, tail - 1 - i, wet.getSample (c, from + i));
        out.applyGainRamp (0, juce::jmin (tail, (int) (0.02 * sr)), 0.0f, 1.0f);
        const int edge = juce::jmin (tail, (int) (0.005 * sr));
        out.applyGainRamp (tail - edge, edge, 1.0f, 0.0f);
        return out;
    }
};
