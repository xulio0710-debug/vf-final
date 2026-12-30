#include "VFCSWaveform.h"

using namespace vfcs;

VFCSWaveform::VFCSWaveform (VFCSProcessor& p) : processor (p)
{
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    addChildComponent (scroll);
    scroll.setAutoHide (false);
    scroll.setColour (juce::ScrollBar::thumbColourId, colours::cyan.withAlpha (0.7f));
    scroll.addListener (this);
}

void VFCSWaveform::setView (int start, int length)
{
    const int a = processor.capture.start(), b = processor.capture.end();
    if (b <= a) return;
    length = juce::jlimit (juce::jmin (getWidth(), b - a), b - a, length);
    start = juce::jlimit (a, b - length, start);
    zoom = { start, start + length };
    zoomed = length < b - a;
    scroll.setVisible (zoomed);
    scroll.setRangeLimits ((double) a, (double) b, juce::dontSendNotification);
    scroll.setCurrentRange ((double) start, (double) length, juce::dontSendNotification);
    repaint();
}

void VFCSWaveform::scrollBarMoved (juce::ScrollBar*, double newStart) { setView ((int) newStart, zoom.getLength()); }

juce::Range<int> VFCSWaveform::view() const
{
    if (zoomed) return zoom;
    const int a = processor.capture.start();
    return { a, juce::jmax (a + 1, processor.capture.end()) };
}

int VFCSWaveform::sampleAt (float x) const
{
    const auto v = view();
    return v.getStart() + (int) (juce::jlimit (0.0f, 1.0f, x / (float) getWidth()) * (float) v.getLength());
}

float VFCSWaveform::xFor (int sample) const
{
    const auto v = view();
    return (float) (sample - v.getStart()) * (float) getWidth() / (float) juce::jmax (1, v.getLength());
}

void VFCSWaveform::paint (juce::Graphics& g)
{
    auto& capture = processor.capture;
    const juce::ScopedLock lock (capture.resizeLock);
    drawCard (g, getLocalBounds().toFloat(), 14.0f, colours::well);
    const double rate = capture.sampleRate();

    if (rate <= 0.0 || capture.end() == 0)
    {
        g.setColour (colours::dim);
        g.setFont (font (18.0f, false));
        g.drawText (juce::String::fromUTF8 (capture.recording.load() ? "Recording is armed: press play in FL Studio"
                                                                     : "Press REC, then play your vocal in FL Studio"),
                    getLocalBounds(), juce::Justification::centred);
        return;
    }

    const auto v = view();
    const float mid = (float) getHeight() * 0.5f + 8.0f;
    if (v != cached || capture.revision.load() != cachedRevision || (int) peaks.size() != getWidth())
    {
        cached = v; cachedRevision = capture.revision.load();
        peaks.assign ((size_t) getWidth(), {});
        for (int x = 0; x < getWidth(); ++x)
        {
            const int a = sampleAt ((float) x), b = juce::jmin (capture.end(), juce::jmax (a + 1, sampleAt ((float) x + 1.0f)));
            if (a < b)
                peaks[(size_t) x] = juce::FloatVectorOperations::findMinAndMax (capture.data (0) + a, b - a);
        }
    }

    // Compases y pulsos tomados de la posición de FL
    const double beat = rate * 60.0 / processor.hostBpm.load() * 4.0 / processor.sigDen.load();
    const int num = juce::jmax (1, processor.sigNum.load());
    const double origin = processor.gridOrigin.load();
    const float spacing = (float) (beat / v.getLength()) * (float) getWidth();
    const int stride = juce::jmax (1, (int) std::ceil (40.0f / (spacing * (float) num)));
    g.setFont (font (11.0f));
    for (int k = (int) std::floor ((v.getStart() - origin) / beat); origin + k * beat < v.getEnd(); ++k)
    {
        const bool isBar = k % num == 0;
        const float x = xFor ((int) std::llround (origin + k * beat));
        if (x < 0.0f || (! isBar && spacing < 12.0f)) continue;
        g.setColour (isBar ? colours::dim.withAlpha (0.55f) : colours::line);
        g.drawVerticalLine ((int) x, isBar ? 4.0f : 22.0f, (float) getHeight() - 4.0f);
        if (isBar && (k / num) % stride == 0)
        {
            g.setColour (colours::text);
            g.drawText (juce::String (k / num + 1), (int) x + 4, 4, 40, 16, juce::Justification::centredLeft);
        }
    }

    g.setColour (colours::cyan.withAlpha (0.85f));
    for (int x = 2; x < getWidth() - 2; ++x)
    {
        const auto r = peaks[(size_t) x];
        g.drawVerticalLine (x, mid - juce::jlimit (-1.0f, 1.0f, r.getEnd()) * (mid - 34.0f),
                               mid - juce::jlimit (-1.0f, 1.0f, r.getStart()) * (mid - 34.0f) + 1.0f);
    }

    { // lo que cambia: resultado superpuesto en blanco
        const juce::ScopedLock view (processor.viewLock);
        g.setColour (colours::text.withAlpha (0.9f));
        for (int x = 2; x < getWidth() - 2; ++x)
        {
            const int a = sampleAt ((float) x), b = juce::jmin (processor.result.getNumSamples(), juce::jmax (a + 1, sampleAt ((float) x + 1.0f)));
            if (a >= b || ! processor.zones.contains (a)) continue;
            const auto r = juce::FloatVectorOperations::findMinAndMax (processor.result.getReadPointer (0) + a, b - a);
            g.setColour (colours::well);
            g.drawVerticalLine (x, 24.0f + 0.0f * mid, (float) getHeight() - 30.0f);
            g.setColour (colours::text.withAlpha (0.9f));
            g.drawVerticalLine (x, mid - r.getEnd() * (mid - 34.0f), mid - r.getStart() * (mid - 34.0f) + 1.0f);
        }
    }
    // Bloques: la pestaña de color mueve el bloque y los bordes lo estiran
    for (int n = 0; n < (int) processor.clips.size(); ++n)
    {
        const auto& clip = processor.clips[(size_t) n];
        const juce::Colour colour (effects[clip.effect].colour);
        const float x1 = xFor (clip.start), x2 = xFor (clip.end), y = 24.0f + 17.0f * (float) clip.effect;
        const bool current = n == processor.selected;
        g.setColour (colour.withAlpha (0.13f));
        g.fillRect (x1, 24.0f, x2 - x1, (float) getHeight() - 48.0f);
        g.setColour (colour.withAlpha (current ? 1.0f : 0.8f));
        g.fillRoundedRectangle (x1, y, juce::jmax (4.0f, x2 - x1), 15.0f, 3.0f);
        g.fillRect (x1, 24.0f, 2.0f, (float) getHeight() - 48.0f);
        g.fillRect (x2 - 2.0f, 24.0f, 2.0f, (float) getHeight() - 48.0f);
        g.setColour (colours::background);
        g.setFont (font (11.0f));
        g.drawText (effects[clip.effect].name, (int) x1 + 5, (int) y, (int) (x2 - x1) - 8, 15, juce::Justification::centredLeft);
        if (clip.effect == 0) // huecos que ocupan las repeticiones
        {
            const int slice = processor.stutterSlice(), reps = processor.stutterLead() / juce::jmax (1, slice);
            g.setColour (colour);
            for (int k = reps; k >= 1; --k)
            {
                const float l = xFor (clip.start + clip.offset - k * slice), r = xFor (clip.start + clip.offset - (k - 1) * slice);
                g.drawRoundedRectangle (l + 1.0f, 44.0f, juce::jmax (1.0f, r - l - 2.0f), (float) getHeight() - 70.0f, 4.0f, 1.0f);
            }
        }
    }

    if (! drag.isEmpty())
    {
        g.setColour (colours::text.withAlpha (0.25f));
        g.fillRect (xFor (drag.getStart()), 24.0f, xFor (drag.getEnd()) - xFor (drag.getStart()), (float) getHeight() - 28.0f);
    }
    if (capture.playing.load())
    {
        g.setColour (capture.recording.load() ? juce::Colour (0xffff6b81) : colours::text);
        g.fillRect (xFor (capture.position.load()), 20.0f, 2.0f, (float) getHeight() - 22.0f);
    }
}

VFCSWaveform::Hit VFCSWaveform::hitTestClip (juce::Point<float> p) const
{
    for (int n = (int) processor.clips.size() - 1; n >= 0; --n)
    {
        const auto& clip = processor.clips[(size_t) n];
        const float x1 = xFor (clip.start), x2 = xFor (clip.end), y = 24.0f + 17.0f * (float) clip.effect;
        const bool onTab = p.y >= y && p.y <= y + 15.0f;
        if (std::abs (p.x - x1) < 6.0f && (onTab || clip.effect == effect)) return { n, Grab::left };
        if (std::abs (p.x - x2) < 6.0f && (onTab || clip.effect == effect)) return { n, Grab::right };
        if (onTab && p.x > x1 && p.x < x2) return { n, Grab::move };
    }
    return {};
}

void VFCSWaveform::mouseMove (const juce::MouseEvent& e)
{
    hover = sampleAt (e.position.x);
    const auto h = hitTestClip (e.position);
    setMouseCursor (h.grab == Grab::move ? juce::MouseCursor::DraggingHandCursor
                    : h.grab == Grab::none ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::LeftRightResizeCursor);
}

void VFCSWaveform::mouseDown (const juce::MouseEvent& e)
{
    anchor = sampleAt (e.position.x);
    drag = {};
    edited = false;
    hit = hitTestClip (e.position);
    if (hit.index >= 0)
    {
        original = processor.clips[(size_t) hit.index];
        processor.selected = hit.index;
    }
}

void VFCSWaveform::mouseDrag (const juce::MouseEvent& e)
{
    if (processor.capture.end() == 0 || e.getDistanceFromDragStart() < 4) return;
    if (hit.index >= 0 && ! e.mods.isRightButtonDown())
    {
        if (! edited) { processor.beginEdit(); edited = true; }
        const int moved = sampleAt (e.position.x) - anchor, end = processor.capture.end();
        auto clip = original;
        if (hit.grab == Grab::move)
        {
            const int by = juce::jlimit (-clip.start, juce::jmax (-clip.start, end - clip.end), moved);
            clip.start += by; clip.end += by;
        }
        else if (hit.grab == Grab::left) clip.start = juce::jlimit (0, clip.end - 64, clip.start + moved);
        else                             clip.end = juce::jlimit (clip.start + 64, juce::jmax (clip.start + 64, end), clip.end + moved);
        processor.editClip (hit.index, clip);
    }
    else
        drag = juce::Range<int>::between (anchor, sampleAt (e.position.x));
    repaint();
}

// Clic: el trozo entero. Arrastrar: zona libre. Botón derecho: quitar.
void VFCSWaveform::mouseUp (const juce::MouseEvent& e)
{
    const bool right = e.mods.isRightButtonDown(), click = e.getDistanceFromDragStart() < 4;
    if (hit.index >= 0 && right && click) processor.removeClip (hit.index);
    else if (hit.index < 0 || right)
    {
        if (click)
        {
            drag = {};
            for (const auto& word : words)
                if (word.contains (anchor)) drag = word;
        }
        processor.paintRange (drag, effect, right);
    }
    drag = {};
    hit = {};
    processor.update();
    repaint();
}

void VFCSWaveform::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.position.y < 22.0f) setView (processor.capture.start(), processor.capture.end()); // ver todo
}

void VFCSWaveform::refreshWords()
{
    auto& capture = processor.capture;
    if (capture.revision.load() == wordRevision || (capture.recording.load() && capture.playing.load())) return;
    wordRevision = capture.revision.load();
    words = detectWords (capture.recordedAudio(), capture.sampleRate());
    zoomed = false;
    scroll.setVisible (false);
}

void VFCSWaveform::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float amount = std::abs (w.deltaX) > std::abs (w.deltaY) ? -w.deltaX : w.deltaY;
    if (juce::approximatelyEqual (amount, 0.0f) || processor.capture.end() <= processor.capture.start()) return;
    const auto v = view();
    if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY)) // desplazar
    {
        setView (v.getStart() - (int) (amount * (float) v.getLength()), v.getLength());
        return;
    }
    const int focus = sampleAt (e.position.x);
    const int length = (int) ((float) v.getLength() * (amount > 0 ? 0.8f : 1.25f));
    setView (focus - (int) (e.position.x / (float) getWidth() * (float) length), length);
}

void ResultView::paint (juce::Graphics& g)
{
    const Effect& fx = effects[effect];
    const juce::Colour colour (fx.colour);
    drawCard (g, getLocalBounds().toFloat(), 14.0f, colours::well);
    g.setColour (colour);
    g.setFont (font (13.0f));
    g.drawText (juce::String (fx.name) + " result", 16, 8, 300, 18, juce::Justification::centredLeft);

    auto& capture = processor.capture;
    const juce::ScopedLock take (capture.resizeLock);
    const juce::ScopedLock view (processor.viewLock);
    const int index = processor.clipFor (effect);
    if (index < 0 || capture.end() == 0)
    {
        g.setColour (colours::dim);
        g.setFont (font (14.0f, false));
        g.drawText ("Click a word to see how this effect changes it",
                    getLocalBounds(), juce::Justification::centred);
        return;
    }

    const auto clip = processor.clips[(size_t) index];
    const juce::Range<int> r (clip.start, clip.end);
    g.setColour (colours::dim);
    g.setFont (font (12.0f, false));
    g.drawText ("Drag the After track to nudge it  |  " + juce::String (juce::roundToInt ((clip.offset + delta) * 1000.0 / capture.sampleRate()))
                    + " ms  |  double-click resets", 340, 8, getWidth() - 356, 18, juce::Justification::centredRight);
    const int rate = (int) capture.sampleRate();
    const int before = effect == 0 ? processor.stutterLead() : effect == 5 ? rate * 3 / 2 : 0;
    const int after = effect == 6 ? rate * 3 / 2 : effect == 0 ? processor.stutterSlice() * 2 : 0;
    const int from = juce::jmax (0, r.getStart() - before - rate / 20);
    const int to = effect == 0 ? r.getStart() + after : r.getEnd() + after + rate / 20;
    span = juce::jmax (1, to - from);
    const float left = 100.0f, width = (float) getWidth() - left - 16.0f;
    auto xFor = [&] (int s) { return left + width * (float) (s - from) / (float) juce::jmax (1, to - from); };

    auto row = [&] (const float* data, int length, float middle, juce::Colour c, const char* label, int shift)
    {
        g.setColour (colours::dim);
        g.setFont (font (12.0f));
        g.drawText (label, 16, (int) middle - 10, 80, 20, juce::Justification::centredLeft);
        g.setColour (c);
        for (int x = 0; x < (int) width; ++x)
        {
            const int a = juce::jmax (0, from - shift + (int) ((double) x / width * (to - from)));
            const int b = juce::jmin (length, juce::jmax (a + 1, from - shift + (int) ((double) (x + 1) / width * (to - from))));
            if (a >= b) continue;
            const auto m = juce::FloatVectorOperations::findMinAndMax (data + a, b - a);
            g.drawVerticalLine ((int) left + x, middle - m.getEnd() * 34.0f, middle - m.getStart() * 34.0f + 1.0f);
        }
    };
    row (capture.data (0), capture.end(), 66.0f, colours::dim.withAlpha (0.7f), "Before", 0);
    if (processor.result.getNumSamples() > 0)
        row (processor.result.getReadPointer (0), processor.result.getNumSamples(), 134.0f, colour, "After", delta);

    if (effect == 0)
    {
        const int slice = processor.stutterSlice(), reps = processor.stutterLead() / juce::jmax (1, slice);
        g.setFont (font (11.0f));
        for (int k = reps; k >= 0; --k)
        {
            const int at = r.getStart() - k * slice + (k > 0 ? clip.offset + delta : 0);
            const float x1 = xFor (at), x2 = xFor (k > 0 ? at + slice : to);
            g.setColour (colour.withAlpha (k > 0 ? 0.9f : 0.5f));
            g.drawRoundedRectangle (x1 + 1.0f, 96.0f, juce::jmax (1.0f, x2 - x1 - 2.0f), 76.0f, 5.0f, 1.2f);
            g.drawText (k > 0 ? "repeat " + juce::String (reps - k + 1) : juce::String ("your word"),
                        (int) x1 + 5, 98, (int) (x2 - x1), 14, juce::Justification::centredLeft);
        }
    }
    else
    {
        g.setColour (colour.withAlpha (0.12f));
        g.fillRect (xFor (r.getStart()), 30.0f, xFor (r.getEnd()) - xFor (r.getStart()), (float) getHeight() - 38.0f);
    }
}

void ResultView::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (e.position.y > 92.0f && processor.clipFor (effect) >= 0 ? juce::MouseCursor::LeftRightResizeCursor
                                                                           : juce::MouseCursor::NormalCursor);
}

void ResultView::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getMouseDownY() < 92 || processor.clipFor (effect) < 0) return;
    delta = (int) ((double) e.getDistanceFromDragStartX() / (getWidth() - 116) * span);
    repaint();
}

void ResultView::mouseUp (const juce::MouseEvent&)
{
    const int index = processor.clipFor (effect);
    if (index >= 0 && delta != 0)
    {
        processor.beginEdit();
        auto clip = processor.clips[(size_t) index];
        clip.offset += delta;
        processor.editClip (index, clip);
        processor.update();
    }
    delta = 0;
    repaint();
}

void ResultView::mouseDoubleClick (const juce::MouseEvent&)
{
    const int index = processor.clipFor (effect);
    if (index < 0 || processor.clips[(size_t) index].offset == 0) return;
    processor.beginEdit();
    auto clip = processor.clips[(size_t) index];
    clip.offset = 0;
    processor.editClip (index, clip);
    processor.update();
    repaint();
}
