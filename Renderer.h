#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "TapeStopEngine.h"
#include "DistortionEngine.h"
#include "PhoneEngine.h"
#include "ModulationEngine.h"
#include "BackverbEngine.h"
#include "CaptureEngine.h"

inline float rmsOf (const Audio& a)
{
    return a.getNumSamples() == 0 ? 0.0f
         : 0.5f * (a.getRMSLevel (0, 0, a.getNumSamples()) + a.getRMSLevel (1, 0, a.getNumSamples()));
}

// Procesa solo lo pintado. Orden: Tape, Distortion, Phone, Modulation, Stutter, Reverb, Backverb.
// 'active' recibe las zonas donde debe sonar el resultado en lugar de la señal en directo.
inline Audio renderTimeline (const Audio& take, const Clips& clips, double sr, double bpm,
                             juce::AudioProcessorValueTreeState& s, juce::SparseSet<int>& active)
{
    auto v   = [&s] (const char* id) { return s.getRawParameterValue (id)->load(); };
    auto pc  = [&v] (const char* id) { return v (id) / 100.0f; };
    auto idx = [&v] (const char* id) { return juce::roundToInt (v (id)); };

    const int length = take.getNumSamples();
    Audio out (2, length + (int) (10.0 * sr));
    out.clear();
    for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, take, c, 0, length);
    active.clear();

    // copia (o suma) 'src' en la posición 'at', recortando lo que se salga
    auto put = [&out, &active] (const Audio& src, int at, bool add, float gain)
    {
        const int skip = juce::jmax (0, -at), count = juce::jmin (src.getNumSamples(), out.getNumSamples() - at) - skip;
        if (count <= 0) return;
        for (int c = 0; c < 2; ++c)
            if (add) out.addFrom (c, at + skip, src, c, skip, count, gain);
            else     out.copyFrom (c, at + skip, src.getReadPointer (c, skip), count, gain);
        active.addRange ({ at + skip, at + skip + count });
    };

    const char* autoIds[] = { "stutterAuto", "tapeAuto", "distAuto", "phoneAuto", "modAuto", "verbAuto", "revAuto" };
    for (int fx : { 1, 2, 3, 4, 0, 6, 5 })
    {
        const bool autoGain = v (autoIds[fx]) > 0.5f;
        for (const auto& clip : clips)
        {
            if (clip.effect != fx) continue;
            const int start = juce::jlimit (0, length, clip.start), len = juce::jlimit (0, length, clip.end) - start;
            if (len < 32) continue;

            if (fx == 0) // repeticiones antes de la palabra
            {
                const int slice = juce::jmin (StutterEngine::slice (sr, bpm, idx ("stutterRate")), length - start);
                const int reps = idx ("stutterRepeats");
                Audio first (2, slice);
                for (int c = 0; c < 2; ++c) first.copyFrom (c, 0, out, c, start, slice);
                const float level = rmsOf (first);
                auto copy = StutterEngine::syllable (first, sr, v ("stutterFade"));
                const float after = rmsOf (copy);
                if (autoGain && after > 1.0e-6f) copy.applyGain (juce::jlimit (0.5f, 2.0f, level / after));
                for (int k = 0; k < reps; ++k) // k = 0 es la primera que suena
                {
                    Audio rep (copy);
                    StutterEngine::shape (rep, k, reps, pc ("stutterPan"), pc ("stutterRise"));
                    put (rep, start - (reps - k) * slice + clip.offset, false, pc ("stutterOutput"));
                }
                continue;
            }

            Audio seg (2, len);
            for (int c = 0; c < 2; ++c) seg.copyFrom (c, 0, out, c, start, len);
            const Audio dry (seg);
            const float level = rmsOf (dry);

            if (fx >= 5) // reverbs: capa que se suma a la voz
            {
                const bool back = fx == 5;
                auto wet = back ? BackverbEngine::swell (dry, sr, pc ("verbSize"), v ("verbDecay"), pc ("verbTone"))
                                : ReverbEngine::wet (dry, sr, pc ("revSize"), v ("revDecay"), pc ("revTone"));
                float gain = pc (back ? "verbMix" : "revMix");
                const float wetLevel = rmsOf (wet);
                if (autoGain && wetLevel > 1.0e-6f) gain *= juce::jmin (8.0f, level * 0.7f / wetLevel);
                put (wet, (back ? start - wet.getNumSamples() : start) + clip.offset, true, gain);
                active.addRange ({ start, start + len });
                continue;
            }

            switch (fx)
            {
                case 1: TapeStopEngine::process (seg, sr, v ("tapeTime"), pc ("tapeSpeed"), idx ("tapeCurve"), pc ("tapeMix")); break;
                case 2: DistortionEngine::process (seg, sr, pc ("distDrive"), pc ("distTone"), pc ("distMix"), idx ("distMode"),
                                                   juce::jlimit (1, 3, (int) s.state.getProperty ("oversampling", 2))); break;
                case 3: PhoneEngine::process (seg, sr, v ("phoneLowCut"), v ("phoneHighCut"), pc ("phoneReso"), pc ("phoneMix")); break;
                default: ModulationEngine::process (seg, sr, idx ("modAlgo"), v ("modRate"), pc ("modDepth"), pc ("modWidth"), pc ("modMix"));
            }
            const float after = rmsOf (seg);
            if (autoGain && after > 1.0e-6f) seg.applyGain (juce::jlimit (0.25f, fx == 1 ? 1.4f : 4.0f, level / after));

            const int fade = juce::jmax (1, juce::jmin (len / 2, (int) (0.004 * sr))); // sin chasquidos
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < len; ++i)
                {
                    const float w = juce::jmin (1.0f, (float) juce::jmin (i, len - 1 - i) / (float) fade);
                    seg.setSample (c, i, dry.getSample (c, i) * (1.0f - w) + seg.getSample (c, i) * w);
                }
            if (clip.offset != 0) // se mueve como un clip: el hueco queda en silencio
                for (int c = 0; c < 2; ++c) out.clear (c, start, len);
            active.addRange ({ start, start + len });
            put (seg, start + clip.offset, false, 1.0f);
        }
    }
    for (int c = 0; c < 2; ++c)
        juce::FloatVectorOperations::clip (out.getWritePointer (c), out.getReadPointer (c), -0.99f, 0.99f, out.getNumSamples());
    return out;
}

// Divide la voz en trozos contiguos por pausas y bajadas de volumen (no reconoce el habla).
inline std::vector<juce::Range<int>> detectWords (const Audio& a, double sr)
{
    std::vector<juce::Range<int>> words;
    const int hop = juce::jmax (1, (int) (0.01 * sr)), frames = a.getNumSamples() / hop;
    if (frames < 8) return words;
    std::vector<float> raw ((size_t) frames), env ((size_t) frames);
    float peak = 0.0f;
    for (int i = 0; i < frames; ++i)
        peak = juce::jmax (peak, raw[(size_t) i] = 0.5f * (a.getRMSLevel (0, i * hop, hop) + a.getRMSLevel (1, i * hop, hop)));
    for (int i = 0; i < frames; ++i)
        env[(size_t) i] = 0.25f * raw[(size_t) juce::jmax (0, i - 1)] + 0.5f * raw[(size_t) i]
                        + 0.25f * raw[(size_t) juce::jmin (frames - 1, i + 1)];
    const float threshold = juce::jmax (0.006f, peak * 0.08f);
    auto highest = [&env] (int from, int to) { float m = 0.0f; for (int i = from; i < to; ++i) m = juce::jmax (m, env[(size_t) i]); return m; };

    std::vector<juce::Range<int>> spoken; // en bloques de 10 ms
    for (int i = 0; i < frames; ++i)
        if (env[(size_t) i] > threshold)
        {
            if (! spoken.empty() && i - spoken.back().getEnd() <= 4) spoken.back().setEnd (i + 1);
            else spoken.push_back ({ i, i + 1 });
        }

    std::vector<juce::Range<int>> parts;
    for (const auto& region : spoken)
    {
        if (region.getLength() < 6) continue;
        int from = region.getStart();
        for (int i = from + 14; i < region.getEnd() - 12; ++i)
        {
            bool lowest = i - from >= 14;
            for (int k = juce::jmax (0, i - 5); lowest && k <= juce::jmin (frames - 1, i + 5); ++k)
                lowest = env[(size_t) i] <= env[(size_t) k];
            if (lowest && env[(size_t) i] < 0.6f * juce::jmin (highest (from, i), highest (i + 1, juce::jmin (region.getEnd(), i + 26))))
            {
                parts.push_back ({ from, i });
                from = i;
            }
        }
        parts.push_back ({ from, region.getEnd() });
    }

    // Sin huecos: cada trozo llega hasta justo antes del siguiente (salvo silencios de más de 1 s)
    for (size_t i = 0; i < parts.size(); ++i)
    {
        int begin = juce::jmax (0, parts[i].getStart() - 2), end = juce::jmin (frames, parts[i].getEnd() + 10);
        if (! words.empty() && parts[i].getStart() - parts[i - 1].getEnd() < 100)
        {
            begin = juce::jmax (parts[i - 1].getEnd(), parts[i].getStart() - 2) * hop;
            words.back().setEnd (begin);
            begin /= hop;
        }
        words.push_back ({ begin * hop, juce::jmax (begin + 1, end) * hop });
    }
    return words;
}
