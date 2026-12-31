#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cstdio>
#include <string>

inline int failures = 0, passes = 0;

inline void check (bool ok, const std::string& what)
{
    ok ? ++passes : ++failures;
    std::printf ("[%s] %s\n", ok ? " OK " : "FAIL", what.c_str());
}

inline int summary()
{
    std::printf ("\n%d correctas, %d fallidas\n", passes, failures);
    return failures == 0 ? 0 : 1;
}

/** Silence, then a decaying two-tone hit with a noise attack. */
inline juce::AudioBuffer<float> makeHit (double sr, int channels, double at, double length)
{
    juce::AudioBuffer<float> b (channels, (int) (sr * length));
    b.clear();
    juce::Random random (7);

    for (int i = (int) (sr * at); i < b.getNumSamples(); ++i)
    {
        const double t = i / sr - at;
        const float v = (float) (std::exp (-t * 6.0) * (0.4 * std::sin (6.283185307 * 440.0 * t + 1.3)
                                                        + 0.2 * std::sin (6.283185307 * 1234.0 * t))
                                 + std::exp (-t * 60.0) * 0.2 * (random.nextFloat() * 2.0 - 1.0));
        for (int c = 0; c < channels; ++c)
            b.setSample (c, i, v);
    }

    return b;
}

inline float difference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    if (a.getNumChannels() != b.getNumChannels() || a.getNumSamples() != b.getNumSamples())
        return 1.0e9f;

    float d = 0.0f;
    for (int c = 0; c < a.getNumChannels(); ++c)
        for (int i = 0; i < a.getNumSamples(); ++i)
            d = juce::jmax (d, std::abs (a.getSample (c, i) - b.getSample (c, i)));
    return d;
}
