#include "VFCSComponents.h"

namespace vfcs
{
Knob::Knob (APVTS& s, const juce::String& id, const juce::String& t, juce::Colour accent) : title (t)
{
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 20);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    addAndMakeVisible (slider);
    attachment = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
    auto* p = s.getParameter (id);
    slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

void Knob::paint (juce::Graphics& g)
{
    g.setColour (colours::dim);
    g.setFont (font (11.0f));
    g.drawText (title, getLocalBounds().removeFromTop (16), juce::Justification::centred);
}

Toggle::Toggle (APVTS& s, const juce::String& id)
    : attachment (std::make_unique<APVTS::ButtonAttachment> (s, id, *this)) {}

Segmented::Segmented (APVTS& s, const juce::String& id)
{
    auto* p = s.getParameter (id);
    for (auto& name : p->getAllValueStrings())
    {
        auto* b = buttons.add (new juce::TextButton (name));
        const int index = buttons.size() - 1;
        b->onClick = [this, index] { attachment->setValueAsCompleteGesture ((float) index); };
        addAndMakeVisible (b);
    }
    attachment = std::make_unique<juce::ParameterAttachment> (*p, [this] (float v)
    {
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setToggleState (i == juce::roundToInt (v), juce::dontSendNotification);
    });
    attachment->sendInitialUpdate();
}

void Segmented::resized()
{
    const int w = getWidth() / juce::jmax (1, buttons.size());
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setBounds (i * w, 0, w - 4, getHeight());
}

void EffectButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const juce::Colour colour (effects[index].colour);
    const bool on = getToggleState();
    drawCard (g, getLocalBounds().toFloat(), 12.0f,
              on ? colours::card.interpolatedWith (colour, 0.16f) : (over ? colours::card.brighter (0.1f) : colours::card),
              on ? colour : colours::line);
    drawIcon (g, effects[index].icon, { 14.0f, (float) getHeight() * 0.5f - 11.0f, 22.0f, 22.0f }, colour);
    g.setColour (on ? colours::text : colours::dim);
    g.setFont (font (13.0f));
    g.drawText (effects[index].name, 44, 0, getWidth() - 46, getHeight(), juce::Justification::centredLeft);
}

void EffectPanel::show (int effect)
{
    current = effect;
    controls.clear();
    const juce::Colour accent (effects[effect].colour);
    struct K { const char* id; const char* title; };
    const std::vector<K> knobs[] = {
        { { "stutterRepeats", "REPEATS" }, { "stutterRate", "RATE" }, { "stutterFade", "FADE IN" }, { "stutterPan", "PAN" }, { "stutterRise", "RISE" }, { "stutterOutput", "OUTPUT" } },
        { { "tapeTime", "TIME" }, { "tapeSpeed", "SPEED" }, { "tapeMix", "MIX" } },
        { { "distDrive", "DRIVE" }, { "distTone", "TONE" }, { "distMix", "MIX" } },
        { { "phoneLowCut", "LOW CUT" }, { "phoneHighCut", "HIGH CUT" }, { "phoneReso", "RESONANCE" }, { "phoneMix", "MIX" } },
        { { "modRate", "RATE" }, { "modDepth", "DEPTH" }, { "modWidth", "WIDTH" }, { "modMix", "MIX" } },
        { { "verbSize", "SIZE" }, { "verbDecay", "DECAY" }, { "verbTone", "TONE" }, { "verbMix", "MIX" } },
        { { "revSize", "SIZE" }, { "revDecay", "DECAY" }, { "revTone", "TONE" }, { "revMix", "MIX" } } };
    const char* autos[] = { "stutterAuto", "tapeAuto", "distAuto", "phoneAuto", "modAuto", "verbAuto", "revAuto" };
    const char* modes[] = { nullptr, "tapeCurve", "distMode", nullptr, "modAlgo", nullptr, nullptr };

    auto add = [this] (juce::Component* c, juce::Rectangle<int> r)
    { controls.add (c); addAndMakeVisible (c); c->setBounds (r); };

    add (new Toggle (state, autos[effect]), { 22, 110, 140, 24 });
    const int w = juce::jmin (88, 450 / (int) knobs[effect].size());
    int x = 592 + (450 - w * (int) knobs[effect].size()) / 2;
    for (auto& k : knobs[effect])
    {
        add (new Knob (state, k.id, k.title, accent), { x, 14, w, 122 });
        x += w;
    }
    if (modes[effect] != nullptr)
        add (new Segmented (state, modes[effect]), { 196, 108, 384, 28 });
    for (auto* c : controls)
        c->sendLookAndFeelChange();
    repaint();
}

void EffectPanel::paint (juce::Graphics& g)
{
    const auto& fx = effects[current];
    const juce::Colour accent (fx.colour);
    auto value = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    drawCard (g, getLocalBounds().toFloat(), 14.0f);
    g.setColour (accent.withAlpha (0.15f));
    g.fillEllipse (20.0f, 18.0f, 38.0f, 38.0f);
    drawIcon (g, fx.icon, { 27.0f, 25.0f, 24.0f, 24.0f }, accent);
    g.setColour (accent);
    g.setFont (font (18.0f));
    g.drawText (fx.name, 66, 23, 116, 28, juce::Justification::centredLeft);
    g.setColour (colours::dim);
    g.setFont (font (12.0f, false));
    g.drawFittedText (fx.info, 22, 64, 158, 36, juce::Justification::centredLeft, 2);
    g.setColour (colours::line);
    g.drawVerticalLine (186, 16.0f, 134.0f);
    g.drawVerticalLine (590, 16.0f, 134.0f);

    const bool hasMode = current == 1 || current == 2 || current == 4;
    const juce::Rectangle<float> r (196.0f, 14.0f, 384.0f, hasMode ? 86.0f : 122.0f);
    drawCard (g, r, 10.0f, colours::well);
    const auto in = r.reduced (12.0f);

    if (current == 0) // arriba izquierda, abajo derecha; la altura es el volumen
    {
        const int repeats = juce::roundToInt (value ("stutterRepeats"));
        const float pan = value ("stutterPan") / 100.0f, rise = value ("stutterRise") / 100.0f;
        const float w = (in.getWidth() - 20.0f) / ((float) repeats + 2.0f), mid = in.getCentreY();
        g.setColour (colours::dim);
        g.setFont (font (11.0f));
        g.drawText ("L", (int) in.getX(), (int) in.getY(), 14, 14, juce::Justification::centred);
        g.drawText ("R", (int) in.getX(), (int) in.getBottom() - 14, 14, 14, juce::Justification::centred);
        for (int i = 0; i <= repeats; ++i)
        {
            const bool word = i == repeats;
            const float level = word ? 1.0f : 1.0f - rise * (1.0f - (float) (i + 1) / (float) (repeats + 1));
            const float height = 46.0f * level, shift = word ? 0.0f : (i % 2 == 0 ? -1.0f : 1.0f) * pan * 28.0f;
            g.setColour (accent.withAlpha (word ? 0.95f : 0.6f));
            g.fillRoundedRectangle (in.getX() + 20.0f + w * (float) i, mid + shift - height * 0.5f,
                                    (word ? w * 2.0f : w) - 4.0f, height, 4.0f);
        }
        return;
    }

    juce::Path p;
    for (int i = 0; i <= 200; ++i)
    {
        const float t = (float) i / 200.0f;
        float y = 0.0f; // 0..1
        if (current == 1)
            y = 1.0f - value ("tapeSpeed") / 100.0f * (value ("tapeCurve") < 0.5f ? t * t * (3.0f - 2.0f * t)
                                                       : value ("tapeCurve") < 1.5f ? t : std::sqrt (t));
        else if (current == 2)
        {
            const float x = (t * 2.0f - 1.0f) * (1.0f + value ("distDrive") / 12.0f);
            y = 0.5f + 0.5f * (value ("distMode") > 1.5f ? juce::jlimit (-1.0f, 1.0f, x) : x / std::sqrt (1.0f + x * x));
        }
        else if (current == 3)
        {
            const float f = 20.0f * std::pow (1000.0f, t), low = value ("phoneLowCut"), high = value ("phoneHighCut");
            float m = 1.0f / std::sqrt ((1.0f + std::pow (low / f, 4.0f)) * (1.0f + std::pow (f / high, 4.0f)));
            for (float edge : { low, high })
                m *= 1.0f + value ("phoneReso") / 100.0f * std::exp (-32.0f * std::pow (std::log10 (f / edge), 2.0f));
            y = juce::jlimit (0.0f, 1.0f, 0.75f + 20.0f * std::log10 (m + 1.0e-6f) / 60.0f);
        }
        else if (current == 4)
            y = 0.5f + 0.45f * value ("modDepth") / 100.0f * std::sin (t * juce::MathConstants<float>::twoPi * (1.0f + value ("modRate")));
        else
        {
            const float decay = value (current == 5 ? "verbDecay" : "revDecay");
            const float age = (current == 5 ? 1.0f - t : t) * 10.0f;
            y = age <= decay ? std::pow (1.0f - age / decay, 2.0f) : 0.0f;
        }
        const juce::Point<float> point (in.getX() + in.getWidth() * t, in.getBottom() - in.getHeight() * y);
        if (i == 0) p.startNewSubPath (point); else p.lineTo (point);
    }
    g.setColour (accent);
    g.strokePath (p, juce::PathStrokeType (2.2f));
}
}
