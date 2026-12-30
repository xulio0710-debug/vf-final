#include "PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>
#include "DSP/Renderer.h"

static int failures = 0;
static void check (bool ok, const juce::String& name)
{
    std::cout << (ok ? "PASS  " : "FAIL  ") << name << '\n';
    if (! ok) ++failures;
}

struct Head : juce::AudioPlayHead
{
    bool playing = true;
    juce::int64 sample = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (playing); p.setTimeInSamples (sample); p.setBpm (120.0); p.setPpqPosition ((double) sample / 24000.0);
        return p;
    }
};

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    VFCSProcessor a, b;
    Head head;
    a.setPlayHead (&head);
    a.prepareToPlay (48000.0, 480);
    juce::AudioBuffer<float> block (2, 480);
    juce::MidiBuffer midi;

    auto voice = [] (juce::int64 i) { return 0.3f * std::sin (0.03f * (float) i) * (0.5f + 0.5f * std::sin (0.0007f * (float) i)); };
    auto run = [&] (int from, int blocks, juce::AudioBuffer<float>* capture = nullptr)
    {
        for (int n = 0; n < blocks; ++n)
        {
            head.sample = from + n * 480;
            for (int i = 0; i < 480; ++i)
                for (int c = 0; c < 2; ++c) block.setSample (c, i, voice (head.sample + i));
            a.processBlock (block, midi);
            if (capture != nullptr)
                for (int c = 0; c < 2; ++c) capture->copyFrom (c, n * 480, block, c, 0, 480);
        }
    };

    run (96000, 10);
    check (a.capture.end() == 0, "sin REC no graba");
    a.toggleRecord();
    run (96000, 300); // empieza en el compas 2
    check (std::abs (a.gridOrigin.load()) < 1.0, "rejilla alineada con el host");
    head.playing = false; a.processBlock (block, midi); head.playing = true;
    check (a.capture.start() == 96000 && a.capture.end() == 240000, "graba en su posicion de la cancion");
    check (! a.capture.recording.load(), "REC se apaga al parar");

    juce::AudioBuffer<float> out (2, 480 * 100);
    auto differs = [&] (int from, int to)
    { for (int i = from; i < to; ++i) if (std::abs (out.getSample (0, i) - voice (96000 + i)) > 0.01f) return true;
      return false; };
    const juce::Range<int> zone (115200, 129600);
    const char* names[] = { "stutter", "tape stop", "distortion", "phone", "modulation", "backverb", "reverb" };
    for (int fx = 0; fx < numEffects; ++fx)
    {
        a.paintRange (zone, fx, false); a.update();
        run (96000, 100, &out);
        bool finite = true;
        for (int i = 0; i < out.getNumSamples(); ++i) finite = finite && std::abs (out.getSample (0, i)) <= 1.0f;
        const bool heard = fx == 0 ? differs (7300, 19100) : fx == 5 ? differs (1000, 19000) : differs (19300, 40000);
        check (finite && heard, juce::String (names[fx]) + ": suena donde se pinta");
        if (fx != 5 && fx != 0) check (! differs (0, 19000), juce::String (names[fx]) + ": antes de la zona, intacto");
        if (fx == 0)
        {
            check (std::abs (out.getSample (0, 7200 + 3000) - voice (115200 + 3000)) < 0.01f
                   && std::abs (out.getSample (0, 13200 + 3000) - voice (115200 + 3000)) < 0.01f, "stutter: ye-ye antes de la frase");
            check (! differs (19300, 40000), "stutter: la frase entra intacta");
        }
        a.undo(); a.update();
    }
    run (96000, 100, &out);
    check (! differs (0, out.getNumSamples()), "deshacer deja la voz original");

    auto has = [&a] (int fx, int at)
    { for (auto& c : a.clips) if (c.effect == fx && c.start <= at && at < c.end) return true; return false; };
    for (int fx : { 0, 2, 3, 6 }) a.paintRange (zone, fx, false);
    check (has (0, 120000) && has (2, 120000) && has (3, 120000) && has (6, 120000) && ! has (1, 120000), "varios efectos, de uno en uno");
    a.paintRange ({ 120000, 125000 }, 0, true);
    check (! has (0, 121000) && has (0, 116000), "borrador");
    a.undo();
    check (has (0, 121000), "undo");
    a.redo();
    check (! has (0, 121000), "redo");
    a.clips.clear();
    a.paintRange (zone, 2, false);
    a.beginEdit();
    a.editClip (0, { 2, zone.getStart(), zone.getEnd(), 4800 });
    a.update();
    run (96000, 100, &out);
    check (std::abs (out.getSample (0, 20000)) < 0.001f && differs (34000, 38000), "desplazar el resultado");
    a.clips.clear();
    a.paintRange (zone, 0, false);
    a.apvts.getParameter ("stutterPan")->setValueNotifyingHost (1.0f);
    a.update();
    run (96000, 100, &out);
    check (out.getMagnitude (1, 7400, 4800) < 0.001f && out.getMagnitude (0, 7400, 4800) > 0.01f
           && out.getMagnitude (0, 13300, 5000) < 0.001f && out.getMagnitude (1, 13300, 5000) > 0.01f, "stutter pan: izquierda, derecha");
    a.apvts.getParameter ("stutterPan")->setValueNotifyingHost (0.0f);
    a.clips.clear();
    a.paintRange (zone, 2, false);
    a.update();

    // Autogain: la distorsion no cambia mucho el volumen
    run (96000, 100, &out);
    const float ratio = out.getRMSLevel (0, 20000, 12000);
    float ref = 0.0f;
    for (int i = 20000; i < 32000; ++i) ref += voice (96000 + i) * voice (96000 + i);
    check (std::abs (juce::Decibels::gainToDecibels (ratio / std::sqrt (ref / 12000.0f))) < 1.5f, "autogain");

    a.clearAll(); a.update();
    check (a.capture.end() == 0 && a.clips.empty(), "clear all borra todo");
    a.undo(); a.update();
    check (a.capture.end() == 240000 && ! a.clips.empty(), "undo recupera lo borrado");
    Audio speech (2, 48000);
    speech.clear();
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 48000; ++i)
            if ((i > 4800 && i < 14400) || (i > 24000 && i < 36000)) speech.setSample (c, i, 0.3f * std::sin (0.05f * (float) i));
    const auto words = detectWords (speech, 48000.0);
    check (words.size() == 2 && words[0].getEnd() == words[1].getStart(), "2 palabras sin hueco");

    for (int bits : { 24, 32 })
    {
        a.apvts.state.setProperty ("bits", bits, nullptr);
        juce::TemporaryFile temp (".wav");
        const auto file = a.exportToFile (temp.getFile());
        std::unique_ptr<juce::AudioFormatReader> reader (juce::WavAudioFormat().createReaderFor (file.createInputStream().release(), true));
        check (reader != nullptr && (int) reader->bitsPerSample == bits && reader->lengthInSamples >= 144000, "export WAV");
    }
    juce::MemoryBlock saved;
    a.getStateInformation (saved);
    b.prepareToPlay (48000.0, 480);
    b.setStateInformation (saved.getData(), (int) saved.getSize());
    check (b.capture.start() == 96000 && b.capture.end() == 240000 && b.clips == a.clips, "proyecto: toma y pintura");

    if (argc > 1)
    {
        a.clips.clear();
        a.paintRange ({ 124000, 140000 }, 0, false);
        a.paintRange ({ 150000, 185000 }, 3, false);
        a.paintRange ({ 190000, 215000 }, 5, false);
        a.selected = 0;
        a.update();
        std::unique_ptr<juce::AudioProcessorEditor> ed (a.createEditor());
        ed->setSize (1100, 852);
        auto image = ed->createComponentSnapshot (ed->getLocalBounds());
        juce::File file (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        file.deleteFile();
        juce::FileOutputStream stream (file);
        check (stream.openedOk() && juce::PNGImageFormat().writeImageToStream (image, stream), "captura de interfaz");
    }
    return failures == 0 ? 0 : 1;
}
