#pragma once
#include <juce_audio_formats/juce_audio_formats.h>

namespace rr
{
enum class ExportFormat { pcm24, float32 };

/** File loading and WAV writing. Never call from the audio thread. */
class AudioExporter
{
public:
    static bool load (const juce::File&, juce::AudioBuffer<float>&, double& sampleRate, juce::String& error);

    static bool writeWav (const juce::File&, const juce::AudioBuffer<float>&, double sampleRate,
                          ExportFormat, juce::String& error);

    /** A new, never-overwriting name: Ableton may keep referencing earlier renders. */
    static juce::File nextRenderFile (const juce::File& folder, const juce::String& sourceName, int mixPercent);
};
}
