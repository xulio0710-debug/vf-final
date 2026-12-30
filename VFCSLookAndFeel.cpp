#include "VFCSLookAndFeel.h"

namespace vfcs
{
const Effect effects[7] = {
    { "Stutter",    0xffb98cff, "M4 8v8M9 5v14M14 8v8M19 10v4", "Repeats before the word" },
    { "Tape Stop",  0xfff5c542, "M3 6c8 0 8 12 18 12", "Slows the tape down" },
    { "Distortion", 0xff7ed957, "M3 14l4-8 4 12 4-14 3 14 3-4", "Drive and grit" },
    { "Phone",      0xffff9d45, "M6 4h4l1.5 5-2.5 1.5a12 12 0 0 0 4.5 4.5L15 12.5l5 1.5v4c-8 2-16-6-14-14z", "Phone and radio voice" },
    { "Modulation", 0xff35d6e8, "M2 12c3-9 6-9 10 0s7 9 10 0", "Movement and width" },
    { "Backverb",   0xffff6b81, "M3 14v-4M8 16V8M13 18V6M18 21V3", "Reverse swell into word" },
    { "Reverb",     0xff7aa2ff, "M3 21V3M8 18V6M13 16V8M18 14v-4", "Space and tail" } };

juce::Font font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

void drawCard (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour fill, juce::Colour edge)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, corner);
    g.setColour (edge);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void drawIcon (juce::Graphics& g, const char* svg, juce::Rectangle<float> area, juce::Colour colour)
{
    auto p = juce::Drawable::parseSVGPath (svg);
    p.applyTransform (juce::AffineTransform::scale (area.getWidth() / 24.0f).translated (area.getX(), area.getY()));
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::PopupMenu::backgroundColourId, colours::card);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::line);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float start, float end, juce::Slider& s)
{
    const auto c = juce::Rectangle<int> (x, y, w, h).toFloat().getCentre();
    const float radius = juce::jmin (w, h) * 0.5f - 4.0f, angle = start + pos * (end - start);
    auto arc = [&] (float to, juce::Colour col)
    {
        juce::Path p;
        p.addCentredArc (c.x, c.y, radius, radius, 0.0f, start, to, true);
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    arc (end, colours::line);
    arc (angle, s.findColour (juce::Slider::rotarySliderFillColourId));
    const float body = radius - 8.0f;
    g.setGradientFill ({ juce::Colour (0xff22404a), c.x, c.y - body, juce::Colour (0xff0e1d23), c.x, c.y + body, false });
    g.fillEllipse (c.x - body, c.y - body, body * 2.0f, body * 2.0f);
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -body + 3.0f, 3.0f, body * 0.45f, 1.5f);
    g.setColour (colours::text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (15.0f));
    return l;
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    const bool on = b.getToggleState();
    juce::Rectangle<float> r (0.0f, ((float) b.getHeight() - 16.0f) * 0.5f, 30.0f, 16.0f);
    g.setColour (on ? colours::cyan : colours::line);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (on ? colours::background : colours::dim);
    g.fillEllipse (on ? r.getRight() - 14.0f : r.getX() + 2.0f, r.getY() + 2.0f, 12.0f, 12.0f);
    g.setColour (colours::dim);
    g.setFont (font (12.0f));
    g.drawText ("Auto gain", 38, 0, b.getWidth() - 38, b.getHeight(), juce::Justification::centredLeft);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    const bool primary = b.getProperties()["primary"];
    auto fill = primary ? colours::cyan : b.getToggleState() ? juce::Colour (0xff1b3a43) : colours::card;
    drawCard (g, b.getLocalBounds().toFloat(), 8.0f, over ? fill.brighter (0.15f) : fill, primary ? fill : colours::line);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (font (13.0f));
    g.setColour ((bool) b.getProperties()["primary"] ? colours::background : colours::text);
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}
}
