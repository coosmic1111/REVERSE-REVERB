#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <functional>
#include <vector>

namespace rr
{
/** Receives progress in 0..1. Returning false cancels the job. */
using ProgressFn = std::function<bool (float)>;

struct AnalysisResult
{
    bool valid = false;                 // false for empty/silent input or cancellation
    double sampleRate = 0.0;
    double durationSeconds = 0.0;
    float peak = 0.0f, rms = 0.0f, crestDb = 0.0f;
    float spectralCentroidHz = 0.0f;    // energy-weighted "brightness"
    double envelopeHopSeconds = 0.005;
    std::vector<float> envelope;        // RMS per hop (all channels)
    std::vector<int> transients;        // sample positions of onsets
    std::vector<int> peaks;             // sample positions of the main peaks
    int referenceSample = 0;            // onset the reverse swell leads into
    int maxEnergySample = 0;            // centre of the most energetic 50 ms
    double activeSeconds = 0.0;         // time above -40 dB relative to the loudest hop
    bool percussive = false;
};

class AudioAnalyzer
{
public:
    static AnalysisResult analyse (const juce::AudioBuffer<float>& audio, double sampleRate,
                                   const ProgressFn& progress = {});
};
}
