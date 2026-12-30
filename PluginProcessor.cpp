#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters/ParameterLayout.h"
#include "DSP/Renderer.h"
#include "Export/AudioExporter.h"

VFCSProcessor::VFCSProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VFCS", vfcs::createParameterLayout()) {}

void VFCSProcessor::prepareToPlay (double sampleRate, int)
{
    const double old = capture.sampleRate();
    capture.prepare (sampleRate);
    if (old > 0.0 && ! juce::approximatelyEqual (old, sampleRate))
    {
        const double k = sampleRate / old;
        for (auto& c : clips)
            c = { c.effect, (int) (c.start * k), (int) (c.end * k), (int) (c.offset * k) };
        history.clear(); future.clear();
        cachedRevision = -1;
    }
    signature.clear();
}

bool VFCSProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (out == stereo && (in == stereo || in == mono)) || (out == mono && in == mono);
}

void VFCSProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    if (getTotalNumInputChannels() == 1 && getTotalNumOutputChannels() == 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());

    bool isPlaying = false;
    juce::int64 sample = 0;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            isPlaying = pos->getIsPlaying();
            if (auto t = pos->getTimeInSamples()) sample = *t;
            if (auto bpm = pos->getBpm()) hostBpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) // rejilla alineada con FL
                if (isPlaying && *ppq >= 0.0)
                    gridOrigin = (double) sample - *ppq * 60.0 / hostBpm.load() * capture.sampleRate();
            if (auto sig = pos->getTimeSignature()) { sigNum = sig->numerator; sigDen = sig->denominator; }
        }
    capture.process (buffer, isPlaying, sample);
}

VFCSProcessor::Snapshot VFCSProcessor::snapshot()
{
    if (cachedRevision != capture.revision.load() || cachedTake == nullptr)
    {
        cachedRevision = capture.revision.load();
        cachedTake = std::make_shared<const juce::AudioBuffer<float>> (capture.recordedAudio());
    }
    return { clips, cachedTake, capture.start() };
}

void VFCSProcessor::push()
{
    history.push_back (snapshot());
    if (history.size() > 40) history.erase (history.begin());
    future.clear();
}

void VFCSProcessor::clearAll()
{
    push();
    clips.clear();
    selected = -1;
    capture.clear();
    signature.clear();
}

void VFCSProcessor::toggleRecord()
{
    if (! capture.recording.load()) push();
    capture.recording = ! capture.recording.load();
    ++capture.revision;
}

void VFCSProcessor::paintRange (juce::Range<int> r, int effect, bool erase)
{
    if (r.getLength() < 32) return;
    push();
    Clips kept;
    Clip fresh { effect, r.getStart(), r.getEnd(), 0 };
    for (const auto& c : clips)
    {
        const bool overlaps = c.start < r.getEnd() && c.end > r.getStart();
        if (! overlaps || (! erase && c.effect != effect)) { kept.push_back (c); continue; }
        if (erase) // recortar lo borrado
        {
            if (c.start < r.getStart()) kept.push_back ({ c.effect, c.start, r.getStart(), c.offset });
            if (c.end > r.getEnd())     kept.push_back ({ c.effect, r.getEnd(), c.end, c.offset });
        }
        else       // mismo efecto solapado: se une
        {
            fresh.start = juce::jmin (fresh.start, c.start);
            fresh.end = juce::jmax (fresh.end, c.end);
        }
    }
    if (! erase) kept.push_back (fresh);
    clips = kept;
    selected = erase ? -1 : (int) clips.size() - 1;
    signature.clear();
}

void VFCSProcessor::removeClip (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) clips.size())) return;
    push();
    clips.erase (clips.begin() + index);
    selected = -1;
    signature.clear();
}

void VFCSProcessor::editClip (int index, Clip c)
{
    if (! juce::isPositiveAndBelow (index, (int) clips.size())) return;
    clips[(size_t) index] = c;
    selected = index;
    signature.clear();
}

int VFCSProcessor::clipFor (int effect) const
{
    if (juce::isPositiveAndBelow (selected, (int) clips.size()) && clips[(size_t) selected].effect == effect)
        return selected;
    for (int i = (int) clips.size() - 1; i >= 0; --i)
        if (clips[(size_t) i].effect == effect) return i;
    return -1;
}

int VFCSProcessor::stutterSlice() const
{
    return StutterEngine::slice (capture.sampleRate(), hostBpm.load(), juce::roundToInt (apvts.getRawParameterValue ("stutterRate")->load()));
}

int VFCSProcessor::stutterLead() const
{
    return stutterSlice() * juce::roundToInt (apvts.getRawParameterValue ("stutterRepeats")->load());
}

void VFCSProcessor::restore (const Snapshot& s)
{
    capture.recording = false;
    const bool sameTake = s.take == snapshot().take;
    clips = s.clips;
    selected = -1;
    if (! sameTake) capture.load (*s.take, s.start, capture.sampleRate());
    cachedTake = s.take;
    cachedRevision = capture.revision.load();
    signature.clear();
}

// Deshace y rehace en orden: pintura, movimientos, borrado total y grabaciones.
void VFCSProcessor::undo()
{
    if (history.empty()) return;
    const auto previous = history.back();
    history.pop_back();
    future.push_back (snapshot());
    restore (previous);
}

void VFCSProcessor::redo()
{
    if (future.empty()) return;
    const auto next = future.back();
    future.pop_back();
    history.push_back (snapshot());
    restore (next);
}

void VFCSProcessor::update (bool force)
{
    if (capture.sampleRate() <= 0.0 || (capture.recording.load() && capture.playing.load())) return;
    juce::String now;
    now << capture.revision.load() << ' ' << hostBpm.load() << ' ' << apvts.state.getProperty ("oversampling", 2).toString();
    for (auto* p : getParameters()) now << ' ' << p->getValue();
    if (! force && now == signature) return;
    signature = now;

    juce::SparseSet<int> active;
    auto audio = renderTimeline (capture.recordedAudio(), clips, capture.sampleRate(), hostBpm.load(), apvts, active);
    capture.setRendered (audio, active);
    const juce::ScopedLock lock (viewLock);
    result = std::move (audio);
    zones = active;
}

// Exporta desde el inicio de la grabación (con la reverb previa y las colas).
juce::File VFCSProcessor::exportToFile (juce::File target)
{
    capture.recording = false;
    update (true);
    const int from = capture.start();
    int to = capture.end();
    for (const auto& c : clips)
        to = juce::jmax (to, c.end + c.offset + (int) capture.sampleRate() * 2);
    to = juce::jmin (to, result.getNumSamples());
    if (to <= from) return {};

    juce::AudioBuffer<float> audio (2, to - from);
    for (int c = 0; c < 2; ++c) audio.copyFrom (c, 0, result, c, from, to - from);
    if (target == juce::File())
        target = AudioExporter::folder().getNonexistentChildFile (
            "VFCS_" + juce::Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S"), ".wav", false);
    return AudioExporter::write (audio, capture.sampleRate(), (int) apvts.state.getProperty ("bits", 24), target)
               ? target : juce::File();
}

juce::StringArray VFCSProcessor::presetNames()
{
    return { "Default", "Hard Stutter", "Tape Vocal", "Analog Crush", "Telephone Vocal", "Wide Doubler", "Dark Glitch" };
}

void VFCSProcessor::applyPreset (int index)
{
    auto set = [this] (const char* id, float value)
    { auto* p = apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (value)); };
    for (auto* p : getParameters()) p->setValueNotifyingHost (p->getDefaultValue());
    switch (index)
    {
        case 1: set ("stutterRate", 4); set ("stutterRepeats", 4); break;
        case 2: set ("tapeCurve", 1); set ("tapeTime", 900); break;
        case 3: set ("distDrive", 70); break;
        case 4: set ("phoneLowCut", 400); set ("phoneHighCut", 3400); break;
        case 5: set ("modAlgo", 3); break;
        case 6: set ("distTone", 25); set ("stutterRate", 5); set ("verbMix", 60); break;
        default: break;
    }
}

void VFCSProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    juce::String text;
    for (const auto& c : clips)
        text << c.effect << ' ' << c.start << ' ' << c.end << ' ' << c.offset << ' ';
    state.setProperty ("clips", text, nullptr);
    state.removeProperty ("take", nullptr);
    state.setProperty ("grid", gridOrigin.load(), nullptr);
    const auto audio = capture.recordedAudio();
    if (audio.getNumSamples() > 0)
    {
        juce::MemoryBlock flac;
        auto stream = std::make_unique<juce::MemoryOutputStream> (flac, false);
        std::unique_ptr<juce::AudioFormatWriter> writer (juce::FlacAudioFormat().createWriterFor (
            stream.get(), capture.sampleRate(), 2, 24, {}, 0));
        if (writer != nullptr)
        {
            stream.release();
            writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
            writer.reset();
            state.setProperty ("take", flac.toBase64Encoding(), nullptr);
            state.setProperty ("takeStart", capture.start(), nullptr);
            state.setProperty ("takeRate", capture.sampleRate(), nullptr);
        }
    }
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void VFCSProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    const auto encoded = state.getProperty ("take").toString();
    state.removeProperty ("take", nullptr);
    apvts.replaceState (state);

    const double savedRate = state.getProperty ("takeRate", 0.0);
    juce::MemoryBlock flac;
    if (encoded.isNotEmpty() && flac.fromBase64Encoding (encoded))
    {
        std::unique_ptr<juce::AudioFormatReader> reader (
            juce::FlacAudioFormat().createReaderFor (new juce::MemoryInputStream (flac, false), true));
        if (reader != nullptr)
        {
            juce::AudioBuffer<float> audio (2, (int) reader->lengthInSamples);
            reader->read (&audio, 0, audio.getNumSamples(), 0, true, true);
            capture.load (audio, (int) state.getProperty ("takeStart"), reader->sampleRate);
        }
    }
    const double scale = savedRate > 0.0 && capture.sampleRate() > 0.0 ? capture.sampleRate() / savedRate : 1.0;
    clips.clear();
    selected = -1;
    const auto t = juce::StringArray::fromTokens (state.getProperty ("clips").toString(), " ", "");
    for (int n = 0; n + 3 < t.size(); n += 4)
        if (t[n].isNotEmpty())
            clips.push_back ({ juce::jlimit (0, numEffects - 1, t[n].getIntValue()), (int) (t[n + 1].getIntValue() * scale),
                               (int) (t[n + 2].getIntValue() * scale), (int) (t[n + 3].getIntValue() * scale) });
    gridOrigin = (double) state.getProperty ("grid", 0.0) * scale;
    history.clear(); future.clear();
    cachedRevision = -1;
    signature.clear();
    update();
}

juce::AudioProcessorEditor* VFCSProcessor::createEditor() { return new VFCSEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VFCSProcessor(); }
