#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "AudioExporter.h"
#include "PresetManager.h"

namespace rr
{
/** One analysed and rendered sample. Immutable once published. */
struct Session
{
    juce::File file;
    std::shared_ptr<const juce::AudioBuffer<float>> source;
    double sampleRate = 0.0;
    AnalysisResult analysis;
    RenderResult render;
};

class ReverseReverbProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    enum class Preview { original, result };

    ReverseReverbProcessor();
    ~ReverseReverbProcessor() override;

    // juce::AudioProcessor
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "REVERSE REVERB"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Sample handling (never call these from the audio thread)
    void loadSample (const juce::File&);
    void applyPreset (const Preset&);
    void regenerate();
    std::shared_ptr<const Session> getSession() const;
    juce::File exportCurrent (juce::String& error);             // WAV matching the current MIX
    bool exportTo (const juce::File&, juce::String& error);
    void markRenderInUse();                                     // it was dragged or revealed

    // Status for the editor
    bool isBusy() const { return pendingJobs.load() > 0; }
    float getProgress() const { return progress.load(); }
    juce::String getError() const;
    juce::String getPresetName() const;
    void setPresetName (const juce::String&);
    ReverbSettings getSettings() const;
    juce::File getExportFolder() const;
    void setExportFolder (const juce::File&);
    ExportFormat getExportFormat() const { return exportFormat.load(); }
    void setExportFormat (ExportFormat);
    float getMix() const { return mixParam->load() / 100.0f; }  // 0..1

    // Preview transport
    void togglePreview (Preview);
    void stopPreview() { playing = false; }
    bool isPlaying (Preview p) const { return playing.load() && previewKind.load() == p; }
    double getPreviewSeconds() const { return previewSeconds.load(); }

    juce::AudioProcessorValueTreeState parameters;
    PresetManager presets;

private:
    void timerCallback() override;
    void startRenderJob();
    void publish (std::shared_ptr<const Session>);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float>* mixParam = nullptr;

    mutable juce::CriticalSection stateLock;    // strings, settings, session (not used by audio)
    juce::File wantedFile, exportFolder, exportedFile;
    juce::String presetName { "Default Reverse" }, errorMessage;
    ReverbSettings settings;
    std::shared_ptr<const Session> session;

    juce::CriticalSection exportLock;
    std::shared_ptr<const Session> exportedSession;
    int exportedMix = -1;
    ExportFormat exportedFormat = ExportFormat::float32;
    bool exportedInUse = false;
    std::atomic<ExportFormat> exportFormat { ExportFormat::float32 };

    // Audio thread hand-over
    juce::SpinLock audioLock;
    std::shared_ptr<const Session> audioSession;
    std::atomic<float> previewSafety { 1.0f };
    std::atomic<bool> playing { false }, rewind { false };
    std::atomic<Preview> previewKind { Preview::original };
    std::atomic<double> previewSeconds { 0.0 };
    double position = 0.0, hostRate = 44100.0;
    juce::SmoothedValue<float> dryGain, wetGain, fade;

    std::atomic<int> generation { 0 }, pendingJobs { 0 };
    std::atomic<float> progress { 0.0f };
    int lastSeenMix = 50, mixStableTicks = 0;
    bool exportDirty = false;

    juce::ThreadPool pool { juce::ThreadPoolOptions().withNumberOfThreads (1) };   // destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverseReverbProcessor)
};
}
