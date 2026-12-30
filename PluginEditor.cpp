#include "PluginEditor.h"
#include "Export/AudioExporter.h"

using namespace vfcs;

VFCSCanvas::VFCSCanvas (VFCSProcessor& p) : processor (p), waveform (p), panel (p.apvts), resultView (p)
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) { addAndMakeVisible (c); c.setBounds (x, y, w, h); };
    place (presets, 870, 28, 100, 36);
    place (settings, 976, 28, 100, 36);
    place (rec, 944, 76, 132, 28);
    place (waveform, 24, 110, 1052, 270);
    place (undoTool, 24, 392, 116, 44);
    place (redoTool, 148, 392, 116, 44);
    place (clearTool, 272, 392, 116, 44);
    place (drag, 886, 392, 190, 44);
    for (int i = 0; i < numEffects; ++i)
    {
        auto* b = effectButtons.add (new EffectButton (i));
        place (*b, 24 + i * 151, 448, 143, 56);
        b->onClick = [this, i] { chooseEffect (i); };
    }
    place (panel, 24, 516, 1052, 150);
    place (resultView, 24, 678, 1052, 186 - 12);
    effectButtons[0]->setToggleState (true, juce::dontSendNotification);

    drag.getProperties().set ("primary", true);
    undoTool.onClick = [this] { processor.undo(); processor.update(); waveform.repaint(); };
    redoTool.onClick = [this] { processor.redo(); processor.update(); waveform.repaint(); };
    clearTool.onClick = [this] { processor.clearAll(); processor.update(); waveform.repaint(); };
    clearTool.setTooltip ("Removes the recording and all effects. Undo brings them back.");
    rec.onClick = [this] { processor.toggleRecord(); };
    presets.onClick = [this] { showPresets(); };
    settings.onClick = [this] { showSettings(); };
    drag.setTooltip ("Drag to the playlist, or click to save the WAV");
    drag.onDragOut = [this]
    {
        const auto file = processor.exportToFile();
        if (file.existsAsFile())
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, &drag);
    };
    drag.onClick = [this] { if (! drag.dragged) exportAs(); };

    setSize (width, height);
    startTimerHz (30);
}

// Se pinta solo el efecto seleccionado. Para combinar, se pinta uno y después otro.
void VFCSCanvas::chooseEffect (int i)
{
    for (int n = 0; n < numEffects; ++n)
        effectButtons[n]->setToggleState (n == i, juce::dontSendNotification);
    waveform.effect = i;
    panel.show (i);
    resultView.effect = i;
    resultView.repaint();
}

void VFCSCanvas::timerCallback()
{
    auto& capture = processor.capture;
    if (! juce::Component::isMouseButtonDownAnywhere())
        processor.update();
    rec.setToggleState (capture.recording.load(), juce::dontSendNotification);
    rec.setButtonText (juce::String::fromUTF8 (capture.recording.load() ? "\xe2\x97\x8f RECORDING" : "\xe2\x97\x8f REC"));
    const bool usable = capture.end() > 0;
    drag.setEnabled (usable);
    drag.setAlpha (usable ? 1.0f : 0.5f);
    waveform.refreshWords();
    waveform.repaint();
    resultView.repaint();
    panel.repaint();
    repaint (500, 28, 360, 40);
}

void VFCSCanvas::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    g.setColour (colours::cyan);
    g.setFont (font (36.0f).italicised());
    g.drawText ("VFCS", 26, 24, 110, 44, juce::Justification::centredLeft);
    g.setColour (colours::dim);
    g.setFont (font (13.0f, false));
    g.drawText ("by Prod Gebe", 140, 36, 120, 24, juce::Justification::centredLeft);
    g.drawText (juce::String (juce::roundToInt (processor.hostBpm.load())) + " BPM  |  "
                    + juce::String (processor.sigNum.load()) + "/" + juce::String (processor.sigDen.load()),
                700, 34, 150, 24, juce::Justification::centredRight);
    g.drawText ("Click a word or drag to paint. Drag a colour tab to move, edges to resize. Right-click removes. Wheel zooms.",
                26, 80, 600, 22, juce::Justification::centredLeft);
}

void VFCSCanvas::showPresets()
{
    juce::PopupMenu menu;
    juce::Component::SafePointer<VFCSCanvas> safe (this);
    const auto names = VFCSProcessor::presetNames();
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (names[i], [safe, i] { if (safe) safe->processor.applyPreset (i); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presets));
}

void VFCSCanvas::showSettings()
{
    auto& state = processor.apvts.state;
    juce::Component::SafePointer<VFCSCanvas> safe (this);
    juce::PopupMenu menu, format, quality, scale;
    auto option = [&] (juce::PopupMenu& m, const char* key, int value, int fallback, const juce::String& label)
    {
        m.addItem (label, true, (int) state.getProperty (key, fallback) == value,
                   [safe, key, value] { if (safe) safe->processor.apvts.state.setProperty (key, value, nullptr); });
    };
    option (format, "bits", 24, 24, "WAV 24 bits"); option (format, "bits", 32, 24, "WAV 32 bits float");
    option (quality, "oversampling", 1, 2, "2x"); option (quality, "oversampling", 2, 2, "4x");
    option (quality, "oversampling", 3, 2, "8x");
    for (int percent : { 70, 85, 100, 125 })
        scale.addItem (juce::String (percent) + "%", [safe, percent]
        {
            if (safe)
                if (auto* editor = safe->findParentComponentOfClass<juce::AudioProcessorEditor>())
                    editor->setSize (width * percent / 100, height * percent / 100);
        });
    menu.addSubMenu ("Export format", format);
    menu.addSubMenu ("Oversampling", quality);
    menu.addSubMenu ("Interface size", scale);
    menu.addItem ("Open exports folder", [] { AudioExporter::folder().createDirectory(); AudioExporter::folder().startAsProcess(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (settings));
}

void VFCSCanvas::exportAs()
{
    AudioExporter::folder().createDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Export WAV", AudioExporter::folder().getChildFile ("VFCS.wav"), "*.wav");
    juce::Component::SafePointer<VFCSCanvas> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe != nullptr && fc.getResult() != juce::File())
                                  safe->processor.exportToFile (fc.getResult().withFileExtension ("wav"));
                          });
}

VFCSEditor::VFCSEditor (VFCSProcessor& p) : AudioProcessorEditor (p), canvas (p)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (canvas);
    canvas.sendLookAndFeelChange();
    setResizable (true, true);
    setResizeLimits (660, 511, 1650, 1278);
    getConstrainer()->setFixedAspectRatio ((double) VFCSCanvas::width / VFCSCanvas::height);
    setSize (880, 682);
}

VFCSEditor::~VFCSEditor() { setLookAndFeel (nullptr); }

void VFCSEditor::resized()
{
    canvas.setTransform (juce::AffineTransform::scale ((float) getWidth() / VFCSCanvas::width));
}
