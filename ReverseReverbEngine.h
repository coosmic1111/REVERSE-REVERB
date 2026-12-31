#pragma once
#include "AudioAnalyzer.h"

namespace rr
{
/** Every value changes the rendered audio; presets are sets of these. */
struct ReverbSettings
{
    float decaySeconds  = 2.0f;     // RT60 of the mid band
    float swellSeconds  = 1.5f;     // length of the rise before the onset
    float damping       = 0.55f;    // high-band RT60 as a fraction of the mid band
    float lowCutHz      = 120.0f;
    float highCutHz     = 11000.0f;
    float preDelayMs    = 0.0f;     // gap between the swell peak and the onset
    float width         = 1.0f;     // 0 = mono wet, 1 = fully decorrelated
    float shape         = 0.6f;     // extra rise curve: 0 = natural
    float sourceSeconds = 0.8f;     // how much of the sound after the onset feeds the reverb
    float wetGainDb     = 0.0f;     // relative to the original's peak
};

struct RenderResult
{
    bool valid = false;
    double sampleRate = 0.0;
    juce::AudioBuffer<float> dry;   // original, shifted by the pre-roll
    juce::AudioBuffer<float> wet;   // reverse reverb; same size as dry
    int dryStartSample = 0;         // where the original begins
    int referenceSample = 0;        // onset position in the output
    ReverbSettings used;            // settings after adaptation to the material
};

class ReverseReverbEngine
{
public:
    /** Longest input accepted, to bound memory use. */
    static constexpr double maxInputSeconds = 120.0;

    static ReverbSettings adapt (ReverbSettings, const AnalysisResult&);

    static RenderResult render (const juce::AudioBuffer<float>& source, const AnalysisResult&,
                                const ReverbSettings&, const ProgressFn& progress = {});

    /** Equal-power dry/wet gains for mix in 0..1. */
    static void mixGains (float mix, float& dryGain, float& wetGain);

    /** Gain (<= 1) that keeps the mixed signal below -0.1 dBFS. 1 when nothing would clip. */
    static float safetyGain (const RenderResult&, float mix);

    static juce::AudioBuffer<float> mixdown (const RenderResult&, float mix);

private:
    static juce::AudioBuffer<float> makeImpulse (const ReverbSettings&, double sampleRate, int channels);
    static std::vector<float> convolve (const float* a, int na, const float* b, int nb);
};
}
