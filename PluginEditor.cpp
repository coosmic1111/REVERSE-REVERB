#include "PluginEditor.h"
#include <cmath>

namespace rr
{
namespace
{
    const juce::Colour background (0xff100f18), panel (0xff171522), panelDark (0xff0b0a11),
                       outline (0xff302b47), violet (0xffa855f7), violetLight (0xffc98bff),
                       text (0xffeeebf7), dim (0xff9c96b4), dryColour (0xff7d8fb3);

    const juce::Rectangle<int> dropArea { 20, 96, 920, 250 }, graphArea { 20, 360, 740, 194 },
                               mixArea { 774, 360, 166, 194 }, statusArea { 20, 568, 920, 54 };

    juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::Font font (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    void card (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour fill)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (area.toFloat(), 14.0f);
        g.setColour (outline);
        g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 14.0f, 1.0f);
    }

    /** Min/max waveform of a buffer placed on a time axis of 'span' samples. */
    juce::Path waveform (const juce::AudioBuffer<float>& b, juce::Rectangle<float> area, int span, float scale)
    {
        juce::Path p;
        const int columns = (int) area.getWidth();

        for (int x = 0; x < columns; ++x)
        {
            const int from = (int) ((juce::int64) x * span / columns);
            const int to = juce::jmin (b.getNumSamples(), (int) ((juce::int64) (x + 1) * span / columns) + 1);

            if (from >= to)
                continue;

            float level = 0.0f;
            for (int c = 0; c < b.getNumChannels(); ++c)
                level = juce::jmax (level, b.getMagnitude (c, from, to - from));

            const float h = juce::jmin (1.0f, level * scale) * area.getHeight() * 0.5f;
            p.addRectangle (area.getX() + (float) x, area.getCentreY() - h, 1.0f, juce::jmax (0.5f, h * 2.0f));
        }

        return p;
    }
}

//==============================================================================
PluginLookAndFeel::PluginLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, panelDark);
    setColour (juce::ComboBox::outlineColourId, outline);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, text);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, violet.darker (0.4f));
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, outline);
    setColour (juce::Slider::textBoxBackgroundColourId, panelDark);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
}

void PluginLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float position,
                                          float startAngle, float endAngle, juce::Slider&)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (8.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = startAngle + position * (endAngle - startAngle);

    auto arc = [&] (float to, juce::Colour colour, float thickness)
    {
        juce::Path p;
        p.addCentredArc (c.x, c.y, radius, radius, 0.0f, startAngle, to, true);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    arc (endAngle, outline, 6.0f);
    arc (angle, violet.withAlpha (0.25f), 12.0f);
    arc (angle, violetLight, 6.0f);

    const float knob = radius - 10.0f;
    g.setGradientFill ({ juce::Colour (0xff3a3650), c.x, c.y - knob, panelDark, c.x, c.y + knob, false });
    g.fillEllipse (c.x - knob, c.y - knob, knob * 2.0f, knob * 2.0f);
    g.setColour (text);
    g.drawLine ({ c.getPointOnCircumference (knob * 0.45f, angle), c.getPointOnCircumference (knob * 0.9f, angle) }, 3.5f);
}

void PluginLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                              bool over, bool down)
{
    const auto area = b.getLocalBounds().toFloat().reduced (0.75f);
    g.setColour (down ? violet.darker (0.6f) : over ? juce::Colour (0xff2a2440) : panelDark);
    g.fillRoundedRectangle (area, area.getHeight() * 0.5f);
    g.setColour (over ? violetLight : outline.brighter (0.3f));
    g.drawRoundedRectangle (area, area.getHeight() * 0.5f, 1.3f);
}

//==============================================================================
void DragHandle::paint (juce::Graphics& g)
{
    g.setColour (isEnabled() ? violetLight : dim.withAlpha (0.5f));
    g.setFont (font (15.0f, true));
    g.drawText (utf8 ("✥  Arrastra el resultado a tu DAW"), getLocalBounds(), juce::Justification::centredRight);
}

void DragHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (! started && isEnabled() && e.getDistanceFromDragStart() > 5 && onStartDrag != nullptr)
    {
        started = true;
        onStartDrag();
    }
}

//==============================================================================
ReverseReverbEditor::ReverseReverbEditor (ReverseReverbProcessor& p)
    : AudioProcessorEditor (p), processor (p), mixAttachment (p.parameters, "mix", mixSlider)
{
    setLookAndFeel (&lookAndFeel);

    for (juce::Component* c : { (juce::Component*) &presetBox, (juce::Component*) &settingsButton,
                                (juce::Component*) &loadButton, (juce::Component*) &playSource,
                                (juce::Component*) &playResult, (juce::Component*) &exportButton,
                                (juce::Component*) &folderButton, (juce::Component*) &mixSlider,
                                (juce::Component*) &dragHandle })
        addAndMakeVisible (c);

    mixSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 30);
    mixSlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + " %"; };
    mixSlider.updateText();
    settingsButton.setButtonText (utf8 ("⚙"));

    loadButton.onClick = [this] { chooseSample(); };
    playSource.onClick = [this] { processor.togglePreview (ReverseReverbProcessor::Preview::original); };
    playResult.onClick = [this] { processor.togglePreview (ReverseReverbProcessor::Preview::result); };
    exportButton.onClick = [this] { exportAs(); };
    folderButton.onClick = [this] { showInFolder(); };
    settingsButton.onClick = [this] { showSettingsMenu(); };
    dragHandle.onStartDrag = [this] { startDrag(); };

    presetBox.onChange = [this]
    {
        if (const auto* preset = processor.presets.find (presetBox.getText()))
            processor.applyPreset (*preset);
    };
    presetBox.setJustificationType (juce::Justification::centred);
    refreshPresetBox();

    setSize (960, 640);
    timerCallback();
    startTimerHz (30);
}

ReverseReverbEditor::~ReverseReverbEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ReverseReverbEditor::resized()
{
    presetBox.setBounds (610, 26, 260, 40);
    settingsButton.setBounds (890, 26, 40, 40);
    playSource.setBounds (40, 296, 130, 34);
    loadButton.setBounds (760, 296, 160, 34);
    playResult.setBounds (graphArea.getRight() - 150, graphArea.getY() + 8, 138, 26);
    mixSlider.setBounds (mixArea.withTrimmedTop (30).reduced (8, 4));
    exportButton.setBounds (330, 578, 130, 34);
    folderButton.setBounds (470, 578, 160, 34);
    dragHandle.setBounds (650, 570, 272, 50);
    rebuildPaths();
}

void ReverseReverbEditor::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    int id = 1;

    for (const auto& preset : processor.presets.getPresets())
        presetBox.addItem (preset.name, id++);

    shownPreset = processor.getPresetName();
    presetBox.setText (shownPreset, juce::dontSendNotification);
}

void ReverseReverbEditor::timerCallback()
{
    const auto current = processor.getSession();

    if (current != shown)
    {
        shown = current;
        rebuildPaths();
    }

    if (processor.getPresetName() != shownPreset)
        refreshPresetBox();

    const bool ready = shown != nullptr && ! processor.isBusy();
    exportButton.setEnabled (ready);
    folderButton.setEnabled (ready);
    dragHandle.setEnabled (ready);
    playSource.setVisible (shown != nullptr);
    playResult.setVisible (shown != nullptr);

    using P = ReverseReverbProcessor::Preview;
    playSource.setButtonText (utf8 (processor.isPlaying (P::original) ? "❚❚  PAUSA" : "▶  ORIGINAL"));
    playResult.setButtonText (utf8 (processor.isPlaying (P::result) ? "❚❚  PAUSA" : "▶  RESULTADO"));
    repaint();
}

void ReverseReverbEditor::rebuildPaths()
{
    sourcePath.clear();
    dryPath.clear();
    wetPath.clear();
    envelopePath.clear();

    if (shown == nullptr)
        return;

    const auto& r = shown->render;
    const float scale = 1.0f / juce::jmax (0.01f, shown->analysis.peak);
    const int total = r.dry.getNumSamples();

    sourcePath = waveform (*shown->source, { 40.0f, 164.0f, 880.0f, 122.0f }, shown->source->getNumSamples(), scale);

    const auto plot = graphArea.toFloat().reduced (16.0f, 0.0f).withTrimmedTop (38.0f).withTrimmedBottom (28.0f);
    dryPath = waveform (r.dry, plot, total, scale);
    wetPath = waveform (r.wet, plot, total, scale);

    // Envelope of the generated effect.
    const int columns = (int) plot.getWidth() / 3;
    envelopePath.startNewSubPath (plot.getX(), plot.getCentreY());

    for (int x = 0; x < columns; ++x)
    {
        const int from = (int) ((juce::int64) x * total / columns);
        const int len = juce::jmax (1, (int) ((juce::int64) (x + 1) * total / columns) - from);
        const float level = r.wet.getMagnitude (from, juce::jmin (len, total - from));
        envelopePath.lineTo (plot.getX() + plot.getWidth() * (float) (x + 0.5f) / (float) columns,
                             plot.getCentreY() - juce::jmin (1.0f, level * scale) * plot.getHeight() * 0.5f);
    }
}

void ReverseReverbEditor::paintHeader (juce::Graphics& g)
{
    juce::Path wave;
    const float heights[] = { 4, 12, 24, 14, 34, 22, 10, 18, 6 };
    wave.startNewSubPath (26.0f, 48.0f);

    for (int i = 0; i < 9; ++i)
        wave.lineTo (34.0f + 8.0f * (float) i, 48.0f + (i % 2 == 0 ? -1.0f : 1.0f) * heights[i]);

    wave.lineTo (108.0f, 48.0f);
    g.setColour (violet);
    g.strokePath (wave, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setFont (font (36.0f, true));
    g.setGradientFill ({ text, 132.0f, 0.0f, violetLight, 470.0f, 0.0f, false });
    g.drawText ("REVERSE REVERB", 132, 16, 460, 42, juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (font (16.0f));
    g.drawText (utf8 ("Analyze • Generate • Drag & Drop"), 133, 58, 400, 20, juce::Justification::centredLeft);
}

void ReverseReverbEditor::paintDropZone (juce::Graphics& g)
{
    card (g, dropArea, panel);
    g.setGradientFill ({ violet.withAlpha (dragOver ? 0.3f : 0.12f), 480.0f, 96.0f, panel.withAlpha (0.0f), 480.0f, 346.0f, false });
    g.fillRoundedRectangle (dropArea.toFloat().reduced (8.0f), 12.0f);

    juce::Path border, dashed;
    border.addRoundedRectangle (dropArea.toFloat().reduced (8.0f), 12.0f);
    const float dashes[] = { 9.0f, 7.0f };
    juce::PathStrokeType (1.5f).createDashedStroke (dashed, border, dashes, 2);
    g.setColour (violetLight.withAlpha (dragOver ? 1.0f : 0.65f));
    g.fillPath (dashed);

    if (shown == nullptr)
    {
        juce::Path icon;
        icon.addRoundedRectangle (450.0f, 122.0f, 60.0f, 74.0f, 8.0f);
        icon.startNewSubPath (458.0f, 160.0f);
        const float ys[] = { 150, 172, 140, 178, 152, 164, 160 };
        for (int i = 0; i < 7; ++i)
            icon.lineTo (464.0f + 5.5f * (float) i, ys[i]);
        g.setColour (violetLight);
        g.strokePath (icon, juce::PathStrokeType (3.0f));

        g.setColour (text);
        g.setFont (font (22.0f, true));
        g.drawText (utf8 ("Arrastra tu muestra de audio aquí"), 40, 208, 880, 30, juce::Justification::centred);
        g.setColour (dim);
        g.setFont (font (15.0f));
        g.drawText ("(WAV, AIFF, FLAC, MP3)", 40, 242, 880, 22, juce::Justification::centred);
        return;
    }

    g.setColour (text);
    g.setFont (font (17.0f, true));
    g.drawText (shown->file.getFileName(), 40, 114, 560, 24, juce::Justification::centredLeft, true);
    g.setColour (dim);
    g.setFont (font (14.0f));
    const auto info = juce::String (shown->analysis.durationSeconds, 2) + utf8 (" s   •   ")
                    + juce::String (shown->sampleRate / 1000.0, 1) + utf8 (" kHz   •   ")
                    + (shown->source->getNumChannels() == 1 ? "Mono" : utf8 ("Estéreo"));
    g.drawText (info, 560, 114, 360, 24, juce::Justification::centredRight);

    const auto& a = shown->analysis;
    g.drawText (utf8 ("Pico ") + juce::String (juce::Decibels::gainToDecibels (a.peak), 1) + " dBFS   RMS "
                  + juce::String (juce::Decibels::gainToDecibels (a.rms), 1) + utf8 (" dBFS   •   Transitorios: ")
                  + juce::String ((int) a.transients.size()) + utf8 ("   •   Centroide ")
                  + juce::String (juce::roundToInt (a.spectralCentroidHz)) + " Hz"
                  + (a.percussive ? utf8 ("   •   Percusivo") : juce::String()),
                40, 138, 880, 20, juce::Justification::centredLeft);

    g.setColour (dryColour);
    g.fillPath (sourcePath);

    // Detected transients and the reference point.
    const int length = shown->source->getNumSamples();
    for (int t : a.transients)
    {
        g.setColour (violetLight.withAlpha (t == a.referenceSample ? 1.0f : 0.35f));
        g.fillRect (40.0f + 880.0f * (float) t / (float) length, 164.0f, 1.0f, 122.0f);
    }

    using P = ReverseReverbProcessor::Preview;
    if (processor.isPlaying (P::original))
    {
        g.setColour (juce::Colours::white);
        g.fillRect (40.0f + 880.0f * (float) (processor.getPreviewSeconds() / a.durationSeconds), 164.0f, 1.5f, 122.0f);
    }
}

void ReverseReverbEditor::paintGraph (juce::Graphics& g)
{
    card (g, graphArea, panelDark);
    const auto plot = graphArea.toFloat().reduced (16.0f, 0.0f).withTrimmedTop (38.0f).withTrimmedBottom (28.0f);

    g.setFont (font (13.0f, true));
    g.setColour (dryColour);
    g.drawText (utf8 ("■ Original"), 36, 368, 90, 22, juce::Justification::centredLeft);
    g.setColour (violetLight);
    g.drawText (utf8 ("■ Reverse reverb"), 130, 368, 140, 22, juce::Justification::centredLeft);

    if (shown == nullptr)
    {
        g.setColour (dim);
        g.setFont (font (15.0f));
        g.drawText (utf8 ("El resultado aparecerá aquí"), graphArea, juce::Justification::centred);
        return;
    }

    const auto& r = shown->render;
    const double seconds = r.dry.getNumSamples() / r.sampleRate;

    g.setColour (violet.withAlpha (0.75f));
    g.fillPath (wetPath);
    g.setColour (dryColour.withAlpha (0.8f));
    g.fillPath (dryPath);
    g.setColour (violetLight);
    g.strokePath (envelopePath, juce::PathStrokeType (2.0f));

    const float refX = plot.getX() + plot.getWidth() * (float) r.referenceSample / (float) r.dry.getNumSamples();
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.fillRect (refX, plot.getY(), 1.0f, plot.getHeight());

    double step = 0.1;
    for (double candidate : { 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 30.0 })
        if (seconds / step > 8.0)
            step = candidate;

    g.setColour (dim);
    g.setFont (font (12.0f));
    for (double t = 0.0; t <= seconds; t += step)
    {
        const float x = plot.getX() + plot.getWidth() * (float) (t / seconds);
        g.drawText (juce::String (t, step < 0.5 ? 2 : 1) + "s", juce::Rectangle<float> (x - 24.0f, plot.getBottom() + 6.0f, 48.0f, 16.0f),
                    juce::Justification::centred);
    }

    g.drawText (utf8 ("El original entra en ") + juce::String (r.dryStartSample / r.sampleRate, 3) + " s",
                290, 368, 300, 22, juce::Justification::centredLeft);

    if (processor.isPlaying (ReverseReverbProcessor::Preview::result))
    {
        g.setColour (juce::Colours::white);
        g.fillRect (plot.getX() + plot.getWidth() * (float) (processor.getPreviewSeconds() / seconds),
                    plot.getY(), 1.5f, plot.getHeight());
    }
}

void ReverseReverbEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    paintHeader (g);
    paintDropZone (g);
    paintGraph (g);

    card (g, mixArea, panel);
    g.setColour (text);
    g.setFont (font (19.0f, true));
    g.drawText ("MIX", mixArea.withHeight (36), juce::Justification::centred);

    card (g, statusArea, panel);
    const auto error = localError.isNotEmpty() ? localError : processor.getError();
    juce::String status = utf8 ("Carga una muestra para empezar");

    if (processor.isBusy())
        status = utf8 ("Analizando y generando… ") + juce::String (juce::roundToInt (processor.getProgress() * 100.0f)) + " %";
    else if (error.isNotEmpty())
        status = error;
    else if (shown != nullptr)
        status = utf8 ("✓  Muestra analizada");

    g.setColour (error.isNotEmpty() ? juce::Colour (0xffff7b8a) : violetLight);
    g.setFont (font (14.0f));
    g.drawFittedText (status, 36, 574, 280, 40, juce::Justification::centredLeft, 2);

    if (processor.isBusy())
    {
        g.setColour (violet);
        g.fillRoundedRectangle (36.0f, 612.0f, 270.0f * processor.getProgress(), 4.0f, 2.0f);
    }
}

//==============================================================================
bool ReverseReverbEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;mp3");
}

void ReverseReverbEditor::fileDragEnter (const juce::StringArray&, int, int) { dragOver = true; repaint(); }
void ReverseReverbEditor::fileDragExit (const juce::StringArray&)            { dragOver = false; repaint(); }

void ReverseReverbEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    const juce::File file (files[0]);

    // Ignore our own render being dropped back onto the window.
    if (! file.isAChildOf (processor.getExportFolder()))
    {
        localError.clear();
        processor.loadSample (file);
    }
}

void ReverseReverbEditor::chooseSample()
{
    chooser = std::make_unique<juce::FileChooser> ("Seleccionar muestra", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult().existsAsFile())
                              {
                                  localError.clear();
                                  processor.loadSample (fc.getResult());
                              }
                          });
}

void ReverseReverbEditor::exportAs()
{
    chooser = std::make_unique<juce::FileChooser> ("Exportar WAV",
                  juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                      .getChildFile ("ReverseReverb_Processed.wav"), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult() == juce::File())
                                  return;

                              juce::String error;
                              processor.exportTo (fc.getResult().withFileExtension ("wav"), error);
                              localError = error;
                          });
}

void ReverseReverbEditor::showInFolder()
{
    juce::String error;
    const auto file = processor.exportCurrent (error);
    localError = error;

    if (file.existsAsFile())
    {
        processor.markRenderInUse();
        file.revealToUser();
    }
}

void ReverseReverbEditor::startDrag()
{
    juce::String error;
    const auto file = processor.exportCurrent (error);   // guarantees the WAV matches MIX
    localError = error;

    if (! file.existsAsFile())
        return;

    processor.markRenderInUse();

    if (! performExternalDragDropOfFiles ({ file.getFullPathName() }, false, &dragHandle))
        localError = utf8 ("El arrastre no está disponible. Usa SHOW IN FOLDER o EXPORT WAV.");
}

void ReverseReverbEditor::showSettingsMenu()
{
    juce::PopupMenu menu;
    const auto format = processor.getExportFormat();
    const auto* preset = processor.presets.find (processor.getPresetName());
    juce::Component::SafePointer<ReverseReverbEditor> safe (this);

    menu.addItem ("Guardar preset de usuario...", [safe] { if (safe != nullptr) safe->askPresetName(); });
    menu.addItem ("Borrar preset de usuario", preset != nullptr && ! preset->factory, false, [safe]
    {
        if (safe == nullptr)
            return;

        safe->processor.presets.removeUser (safe->processor.getPresetName());

        if (const auto* first = safe->processor.presets.find ("Default Reverse"))
            safe->processor.applyPreset (*first);

        safe->refreshPresetBox();
    });
    menu.addItem ("Abrir carpeta de presets", [safe]
    {
        if (safe != nullptr && safe->processor.presets.getFolder().createDirectory())
            safe->processor.presets.getFolder().revealToUser();
    });
    menu.addSeparator();
    menu.addItem ("WAV 24 bits", true, format == ExportFormat::pcm24,
                  [safe] { if (safe != nullptr) safe->processor.setExportFormat (ExportFormat::pcm24); });
    menu.addItem ("WAV 32-bit float", true, format == ExportFormat::float32,
                  [safe] { if (safe != nullptr) safe->processor.setExportFormat (ExportFormat::float32); });
    menu.addItem ("Carpeta de renders...", [safe]
    {
        if (safe == nullptr)
            return;

        safe->chooser = std::make_unique<juce::FileChooser> ("Carpeta de renders", safe->processor.getExportFolder());
        safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                    [safe] (const juce::FileChooser& fc)
                                    {
                                        if (safe != nullptr && fc.getResult().isDirectory())
                                            safe->processor.setExportFolder (fc.getResult());
                                    });
    });
    menu.addSeparator();
    menu.addItem ("REVERSE REVERB 1.0.0 - Independent Audio Tools", false, false, nullptr);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (settingsButton));
}

void ReverseReverbEditor::askPresetName()
{
    auto* window = new juce::AlertWindow ("Guardar preset", "Nombre del preset:", juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", "Mi preset");
    window->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (window);
    window->centreAroundComponent (this, window->getWidth(), window->getHeight());

    juce::Component::SafePointer<ReverseReverbEditor> safe (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int result)
    {
        window->setLookAndFeel (nullptr);

        if (safe == nullptr || result != 1)
            return;

        const auto name = juce::File::createLegalFileName (window->getTextEditorContents ("name").trim());
        juce::String error;

        if (safe->processor.presets.saveUser (name, safe->processor.getSettings(), error))
            safe->processor.setPresetName (name);

        safe->localError = error;
        safe->refreshPresetBox();
    }), true);
}
}
