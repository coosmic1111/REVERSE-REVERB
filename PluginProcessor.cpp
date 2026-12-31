#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace rr
{
juce::AudioProcessorValueTreeState::ParameterLayout ReverseReverbProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 }, "Mix", juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    return layout;
}

ReverseReverbProcessor::ReverseReverbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "REVERSEREVERB", createLayout())
{
    mixParam = parameters.getRawParameterValue ("mix");
    exportFolder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                     .getChildFile ("REVERSE REVERB/Renders");
    settings = presets.getPresets().front().settings;
    startTimerHz (10);
}

ReverseReverbProcessor::~ReverseReverbProcessor()
{
    stopTimer();
    ++generation;                        // cancels a running render
    pool.removeAllJobs (true, 30000);
}

bool ReverseReverbProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto out = layout.getMainOutputChannelSet();
    return out == layout.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void ReverseReverbProcessor::prepareToPlay (double sampleRate, int)
{
    hostRate = sampleRate;
    dryGain.reset (sampleRate, 0.02);
    wetGain.reset (sampleRate, 0.02);
    fade.reset (sampleRate, 0.008);
    fade.setCurrentAndTargetValue (0.0f);
}

/* The track signal passes through untouched; the preview is added on top.
   No locks that can block, no allocation, no disk access. */
void ReverseReverbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    const juce::SpinLock::ScopedTryLockType lock (audioLock);

    if (! lock.isLocked() || audioSession == nullptr)
        return;

    const auto& s = *audioSession;
    const bool result = previewKind.load() == Preview::result;
    const auto& dry = result ? s.render.dry : *s.source;
    const int length = dry.getNumSamples(), sourceChannels = dry.getNumChannels();

    if (rewind.exchange (false))
    {
        position = 0.0;
        fade.setCurrentAndTargetValue (0.0f);
    }

    fade.setTargetValue (playing.load() ? 1.0f : 0.0f);

    float d = 1.0f, w = 0.0f;

    if (result)
    {
        ReverseReverbEngine::mixGains (getMix(), d, w);
        d *= previewSafety.load();
        w *= previewSafety.load();
    }

    dryGain.setTargetValue (d);
    wetGain.setTargetValue (w);

    const double step = s.sampleRate / hostRate;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const float f = fade.getNextValue(), dg = dryGain.getNextValue(), wg = wetGain.getNextValue();

        if (f <= 0.0f && ! playing.load())
            break;

        const int index = (int) position;

        if (index >= length - 1)
        {
            playing = false;
            fade.setCurrentAndTargetValue (0.0f);
            break;
        }

        const float t = (float) (position - index);

        for (int c = 0; c < buffer.getNumChannels(); ++c)
        {
            const int sc = juce::jmin (c, sourceChannels - 1);
            float v = dg * (dry.getSample (sc, index) * (1.0f - t) + dry.getSample (sc, index + 1) * t);

            if (result)
                v += wg * (s.render.wet.getSample (sc, index) * (1.0f - t) + s.render.wet.getSample (sc, index + 1) * t);

            buffer.addSample (c, i, v * f);
        }

        position += step;
    }

    previewSeconds = position / s.sampleRate;
}

void ReverseReverbProcessor::togglePreview (Preview kind)
{
    if (getSession() == nullptr)
        return;

    if (isPlaying (kind))
    {
        playing = false;                                    // pause
        return;
    }

    const auto current = getSession();
    const auto length = kind == Preview::result ? current->render.dry.getNumSamples() : current->source->getNumSamples();

    if (previewKind.load() != kind || previewSeconds.load() * current->sampleRate >= length - 2)
    {
        rewind = true;
        previewSeconds = 0.0;
    }

    previewKind = kind;
    playing = true;
}

//==============================================================================
std::shared_ptr<const Session> ReverseReverbProcessor::getSession() const
{
    const juce::ScopedLock sl (stateLock);
    return session;
}

void ReverseReverbProcessor::publish (std::shared_ptr<const Session> next)
{
    previewSafety = ReverseReverbEngine::safetyGain (next->render, getMix());
    {
        const juce::ScopedLock sl (stateLock);
        session = next;
    }

    playing = false;
    rewind = true;
    previewSeconds = 0.0;

    // The old session leaves the lock inside 'next' and is freed here, not on the audio thread.
    const juce::SpinLock::ScopedLockType lock (audioLock);
    audioSession.swap (next);
}

void ReverseReverbProcessor::loadSample (const juce::File& file)
{
    {
        const juce::ScopedLock sl (stateLock);
        wantedFile = file;
    }
    startRenderJob();
}

void ReverseReverbProcessor::applyPreset (const Preset& preset)
{
    {
        const juce::ScopedLock sl (stateLock);
        settings = preset.settings;
        presetName = preset.name;
    }
    startRenderJob();
}

void ReverseReverbProcessor::regenerate() { startRenderJob(); }

void ReverseReverbProcessor::startRenderJob()
{
    juce::File file;
    ReverbSettings wanted;
    {
        const juce::ScopedLock sl (stateLock);
        file = wantedFile;
        wanted = settings;
        errorMessage.clear();
    }

    if (file == juce::File())
        return;

    const int mine = ++generation;       // newer requests make older jobs stop
    progress = 0.0f;
    ++pendingJobs;

    pool.addJob ([this, file, wanted, mine]
    {
        const juce::ScopeGuard done { [this] { --pendingJobs; } };
        auto report = [this, mine] (float from, float to)
        {
            return ProgressFn ([this, mine, from, to] (float p)
            {
                if (mine != generation.load())
                    return false;

                progress = from + (to - from) * p;
                return true;
            });
        };

        auto fail = [this, mine] (const juce::String& message)
        {
            if (mine != generation.load())
                return;

            const juce::ScopedLock sl (stateLock);
            errorMessage = message;

            if (session != nullptr)
                wantedFile = session->file;
        };

        try
        {
            auto next = std::make_shared<Session>();
            next->file = file;

            const auto previous = getSession();

            if (previous != nullptr && previous->file == file)      // only the settings changed
            {
                next->source = previous->source;
                next->sampleRate = previous->sampleRate;
                next->analysis = previous->analysis;
            }
            else
            {
                auto audio = std::make_shared<juce::AudioBuffer<float>>();
                juce::String error;

                if (! AudioExporter::load (file, *audio, next->sampleRate, error))
                    return fail (error);

                next->source = audio;
                next->analysis = AudioAnalyzer::analyse (*audio, next->sampleRate, report (0.1f, 0.5f));

                if (mine != generation.load())
                    return;

                if (! next->analysis.valid)
                    return fail (juce::String::fromUTF8 ("La muestra está vacía o en silencio."));
            }

            next->render = ReverseReverbEngine::render (*next->source, next->analysis, wanted, report (0.5f, 0.95f));

            if (mine != generation.load())
                return;

            if (! next->render.valid)
                return fail ("No se pudo generar el efecto.");

            publish (next);

            juce::String error;

            if (exportCurrent (error) == juce::File())
                fail (error);

            progress = 1.0f;
        }
        catch (const std::bad_alloc&)
        {
            fail ("Memoria insuficiente para esta muestra.");
        }
    });
}

//==============================================================================
juce::File ReverseReverbProcessor::exportCurrent (juce::String& error)
{
    const juce::ScopedLock exporting (exportLock);
    const auto current = getSession();

    if (current == nullptr)
    {
        error = "Carga una muestra primero.";
        return {};
    }

    const int mix = juce::roundToInt (getMix() * 100.0f);
    const auto format = getExportFormat();

    if (current == exportedSession && mix == exportedMix && format == exportedFormat && exportedFile.existsAsFile())
        return exportedFile;

    const auto file = AudioExporter::nextRenderFile (getExportFolder(), current->file.getFileNameWithoutExtension(), mix);

    if (! AudioExporter::writeWav (file, ReverseReverbEngine::mixdown (current->render, mix / 100.0f),
                                   current->sampleRate, format, error))
        return {};

    // Drop the previous automatic render if it was never handed to the DAW or the user.
    if (! exportedInUse && exportedFile != juce::File())
        exportedFile.deleteFile();

    exportedFile = file;
    exportedSession = current;
    exportedMix = mix;
    exportedFormat = format;
    exportedInUse = false;
    return file;
}

bool ReverseReverbProcessor::exportTo (const juce::File& target, juce::String& error)
{
    const auto current = getSession();

    if (current == nullptr)
    {
        error = "Carga una muestra primero.";
        return false;
    }

    return AudioExporter::writeWav (target, ReverseReverbEngine::mixdown (current->render, getMix()),
                                    current->sampleRate, getExportFormat(), error);
}

void ReverseReverbProcessor::markRenderInUse()
{
    const juce::ScopedLock exporting (exportLock);
    exportedInUse = true;
}

void ReverseReverbProcessor::timerCallback()
{
    const int mix = juce::roundToInt (getMix() * 100.0f);

    if (mix != lastSeenMix)
    {
        lastSeenMix = mix;
        mixStableTicks = 0;
        exportDirty = true;

        if (const auto current = getSession())
            previewSafety = ReverseReverbEngine::safetyGain (current->render, getMix());
    }
    else if (exportDirty && ++mixStableTicks >= 8 && ! isBusy() && getSession() != nullptr)
    {
        exportDirty = false;
        ++pendingJobs;
        pool.addJob ([this]
        {
            juce::String error;

            if (exportCurrent (error) == juce::File())
            {
                const juce::ScopedLock sl (stateLock);
                errorMessage = error;
            }

            --pendingJobs;
        });
    }
}

//==============================================================================
juce::String ReverseReverbProcessor::getError() const        { const juce::ScopedLock sl (stateLock); return errorMessage; }
juce::String ReverseReverbProcessor::getPresetName() const   { const juce::ScopedLock sl (stateLock); return presetName; }
void ReverseReverbProcessor::setPresetName (const juce::String& n) { const juce::ScopedLock sl (stateLock); presetName = n; }
ReverbSettings ReverseReverbProcessor::getSettings() const   { const juce::ScopedLock sl (stateLock); return settings; }
juce::File ReverseReverbProcessor::getExportFolder() const   { const juce::ScopedLock sl (stateLock); return exportFolder; }
void ReverseReverbProcessor::setExportFolder (const juce::File& f) { const juce::ScopedLock sl (stateLock); exportFolder = f; }
void ReverseReverbProcessor::setExportFormat (ExportFormat f) { exportFormat = f; exportDirty = true; mixStableTicks = 8; }

void ReverseReverbProcessor::getStateInformation (juce::MemoryBlock& data)
{
    auto state = parameters.copyState();
    {
        const juce::ScopedLock sl (stateLock);
        state.setProperty ("preset", presetName, nullptr);
        state.setProperty ("sample", wantedFile.getFullPathName(), nullptr);
        state.setProperty ("exportFolder", exportFolder.getFullPathName(), nullptr);
        state.setProperty ("format", (int) exportFormat.load(), nullptr);
        state.removeChild (state.getChildWithName ("SETTINGS"), nullptr);
        state.appendChild (PresetManager::toTree (settings), nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, data);
}

void ReverseReverbProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);

    if (xml == nullptr || ! xml->hasTagName (parameters.state.getType()))
        return;

    const auto state = juce::ValueTree::fromXml (*xml);
    parameters.replaceState (state);

    const juce::String sample = state.getProperty ("sample"), folder = state.getProperty ("exportFolder");
    {
        const juce::ScopedLock sl (stateLock);
        presetName = state.getProperty ("preset", presetName).toString();
        settings = PresetManager::fromTree (state.getChildWithName ("SETTINGS"));
        exportFormat = (int) state.getProperty ("format", 1) == 0 ? ExportFormat::pcm24 : ExportFormat::float32;

        if (juce::File::isAbsolutePath (folder))
            exportFolder = juce::File (folder);

        wantedFile = juce::File::isAbsolutePath (sample) ? juce::File (sample) : juce::File();
    }

    startRenderJob();
}

juce::AudioProcessorEditor* ReverseReverbProcessor::createEditor() { return new ReverseReverbEditor (*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new rr::ReverseReverbProcessor(); }
