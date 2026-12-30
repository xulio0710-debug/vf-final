#pragma once
#include "StutterEngine.h"

// Línea telefónica: mono, banda estrecha, micrófono saturado y códec de 8 kHz / 8 bits.
struct PhoneEngine
{
    static void process (Audio& b, double sr, float low, float high, float reso, float mix)
    {
        using Filter = juce::dsp::StateVariableTPTFilter<float>;
        using Type = juce::dsp::StateVariableTPTFilterType;
        const int len = b.getNumSamples();
        const float top = (float) (0.45 * sr);
        Filter hp[3], lp[3], peak, smooth;
        auto setup = [&] (Filter& f, Type type, float freq, float q)
        {
            f.prepare ({ sr, (juce::uint32) len, 1 });
            f.setType (type);
            f.setCutoffFrequency (juce::jlimit (20.0f, top, freq));
            f.setResonance (q);
        };
        for (auto& f : hp) setup (f, Type::highpass, low, 0.8f);
        for (auto& f : lp) setup (f, Type::lowpass, high, 0.8f);
        setup (peak, Type::bandpass, 1800.0f, 1.4f);
        setup (smooth, Type::lowpass, juce::jmin (high * 1.1f, 3900.0f), 0.707f);

        float level = 1.0e-4f;
        for (int c = 0; c < 2; ++c) level = juce::jmax (level, b.getMagnitude (c, 0, len));
        const double step = 8000.0 / sr, mu = std::log (256.0);
        double phase = 1.0;
        float held = 0.0f;
        for (int i = 0; i < len; ++i)
        {
            float v = 0.5f * (b.getSample (0, i) + b.getSample (1, i)) / level;
            for (auto& f : hp) v = f.processSample (0, v);
            for (auto& f : lp) v = f.processSample (0, v);
            v += (0.5f + 2.0f * reso) * peak.processSample (0, v);
            v = std::tanh (2.5f * v + 0.2f) - std::tanh (0.2f);
            phase += step;
            if (phase >= 1.0)
            {
                phase -= 1.0;
                const double coded = std::round (std::log1p (255.0 * std::abs ((double) v)) / mu * 127.0) / 127.0;
                held = (float) std::copysign (std::expm1 (juce::jmin (1.0, coded) * mu) / 255.0, (double) v);
            }
            const float wet = smooth.processSample (0, held) * level * 0.8f;
            for (int c = 0; c < 2; ++c)
                b.setSample (c, i, b.getSample (c, i) * (1.0f - mix) + wet * mix);
        }
    }
};
