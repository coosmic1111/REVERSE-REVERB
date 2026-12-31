#include "ReverseReverbEngine.h"
#include <algorithm>
#include <cmath>

namespace rr
{
ReverbSettings ReverseReverbEngine::adapt (ReverbSettings s, const AnalysisResult& a)
{
    if (a.percussive)
    {
        s.sourceSeconds = juce::jmin (s.sourceSeconds, 0.35f);
        s.decaySeconds *= 0.85f;
    }
    else if (a.activeSeconds > 4.0)     // sustained material: a slightly shorter tail stays clear
    {
        s.decaySeconds *= 0.9f;
    }

    if (a.spectralCentroidHz > 4000.0f)         // bright source: tame the top
        s.highCutHz *= 0.75f;
    else if (a.spectralCentroidHz < 600.0f)     // dark / bass source: keep the wet out of the lows
        s.lowCutHz = juce::jmax (s.lowCutHz, 180.0f);

    return s;
}

/* Synthetic room: decorrelated noise split into three bands, each with its own RT60,
   preceded by a soft 12 ms build-up and filtered by the low/high cut. Deterministic. */
juce::AudioBuffer<float> ReverseReverbEngine::makeImpulse (const ReverbSettings& s, double sr, int channels)
{
    const int length = juce::jmax (64, (int) (sr * juce::jmax (s.decaySeconds, s.swellSeconds)));
    juce::AudioBuffer<float> ir (channels, length);

    auto pole = [sr] (double hz)
    {
        return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jmin (hz, sr * 0.45) / sr));
    };

    const float splitLow = pole (400.0), splitHigh = pole (4000.0);
    const float lowCut = pole (s.lowCutHz), highCut = pole (s.highCutHz);

    for (int c = 0; c < channels; ++c)
    {
        juce::Random shared (0x5eed), own (0x1234 + c);
        float lp1 = 0, lp2 = 0, hc1 = 0, hc2 = 0, lc1 = 0, lc2 = 0;
        float* out = ir.getWritePointer (c);

        for (int i = 0; i < length; ++i)
        {
            const float common = shared.nextFloat() * 2.0f - 1.0f;
            const float unique = own.nextFloat() * 2.0f - 1.0f;
            const float noise = common * std::sqrt (1.0f - s.width) + unique * std::sqrt (s.width);

            lp1 += splitLow * (noise - lp1);
            lp2 += splitHigh * (noise - lp2);

            const double t = i / sr;
            auto decay = [t] (double rt60) { return (float) std::pow (10.0, -3.0 * t / rt60); };

            float v = lp1 * decay (s.decaySeconds * 1.1)
                    + (lp2 - lp1) * decay (s.decaySeconds)
                    + (noise - lp2) * decay (s.decaySeconds * s.damping);

            v *= (float) juce::jmin (1.0, t / 0.012);

            hc1 += highCut * (v - hc1);
            hc2 += highCut * (hc1 - hc2);
            lc1 += lowCut * (hc2 - lc1);
            const float high1 = hc2 - lc1;
            lc2 += lowCut * (high1 - lc2);
            out[i] = high1 - lc2;
        }
    }

    return ir;
}

std::vector<float> ReverseReverbEngine::convolve (const float* a, int na, const float* b, int nb)
{
    const int result = na + nb - 1;
    int order = 1;
    while ((1 << order) < result)
        ++order;

    const size_t size = (size_t) 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> x (size * 2, 0.0f), y (size * 2, 0.0f);
    std::copy (a, a + na, x.begin());
    std::copy (b, b + nb, y.begin());
    fft.performRealOnlyForwardTransform (x.data());
    fft.performRealOnlyForwardTransform (y.data());

    for (size_t k = 0; k < size; ++k)
    {
        const float re = x[2 * k] * y[2 * k] - x[2 * k + 1] * y[2 * k + 1];
        const float im = x[2 * k] * y[2 * k + 1] + x[2 * k + 1] * y[2 * k];
        x[2 * k] = re;
        x[2 * k + 1] = im;
    }

    fft.performRealOnlyInverseTransform (x.data());
    x.resize ((size_t) result);
    return x;
}

RenderResult ReverseReverbEngine::render (const juce::AudioBuffer<float>& source, const AnalysisResult& a,
                                          const ReverbSettings& requested, const ProgressFn& progress)
{
    RenderResult out;
    const int n = source.getNumSamples(), channels = juce::jmin (2, source.getNumChannels());
    const double sr = a.sampleRate;

    if (! a.valid || n <= 0 || channels <= 0 || a.durationSeconds > maxInputSeconds)
        return out;

    auto report = [&] (float p) { return progress == nullptr || progress (p); };

    const auto s = adapt (requested, a);
    const int ref = juce::jlimit (0, n - 1, a.referenceSample);
    const int swell = juce::jmax (64, (int) (s.swellSeconds * sr));
    const int gap = juce::jmax (0, (int) (s.preDelayMs * 0.001 * sr));
    const int window = juce::jlimit (1, n - ref, (int) (s.sourceSeconds * sr));

    // The pre-roll makes room for the swell in front of the onset.
    const int preRoll = juce::jmax (0, swell + gap - ref);
    const int refOut = preRoll + ref;
    const int total = preRoll + n;
    const int swellEnd = refOut - gap;                 // the swell peaks here
    const int swellStart = swellEnd - swell;

    out.dry.setSize (channels, total);
    out.dry.clear();
    out.wet.setSize (channels, total);
    out.wet.clear();

    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < n; ++i)
        {
            const float v = source.getSample (c, i);
            out.dry.setSample (c, preRoll + i, std::isfinite (v) ? v : 0.0f);
        }

    const auto ir = makeImpulse (s, sr, channels);
    const int windowFade = juce::jmin (window / 4, (int) (0.02 * sr));
    const int release = (int) (0.015 * sr);            // tail-off after the peak

    for (int c = 0; c < channels; ++c)
    {
        // 1) take the sound after the onset, 2) reverse it in time
        std::vector<float> reversed ((size_t) window);

        for (int i = 0; i < window; ++i)
            reversed[(size_t) i] = out.dry.getSample (c, refOut + i);

        for (int i = 0; i < windowFade; ++i)           // fade the cut end of the window
            reversed[(size_t) (window - 1 - i)] *= (float) i / (float) windowFade;

        std::reverse (reversed.begin(), reversed.end());

        if (! report (0.1f + 0.4f * (float) c))
            return out;

        // 3) reverberate, 4) reverse back: index window-1 of the reverb output is the onset
        const auto tail = convolve (reversed.data(), window, ir.getReadPointer (c), ir.getNumSamples());

        for (int i = swellStart; i < juce::jmin (total, swellEnd + release); ++i)
        {
            const int k = window - 1 + (swellEnd - i); // position in the un-reversed tail

            if (i >= 0 && k >= 0 && k < (int) tail.size())
                out.wet.setSample (c, i, tail[(size_t) k]);
        }
    }

    // 5) envelope: fade in, optional extra curve, short release after the peak (no clicks)
    const int fadeIn = juce::jmin (swell / 4, (int) (0.05 * sr));

    for (int i = juce::jmax (0, swellStart); i < juce::jmin (total, swellEnd + release); ++i)
    {
        float g = 1.0f;

        if (i < swellEnd)
        {
            const float x = (float) (i - swellStart) / (float) swell;
            g = std::pow (juce::jmax (0.0f, x), s.shape);

            if (i - swellStart < fadeIn)
                g *= (float) (i - swellStart) / (float) fadeIn;
        }
        else
        {
            g = 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (i - swellEnd) / (float) release);
        }

        for (int c = 0; c < channels; ++c)
            out.wet.setSample (c, i, out.wet.getSample (c, i) * g);
    }

    // Wet level: match the original's peak (the output itself is never normalised).
    const float wetPeak = out.wet.getMagnitude (0, total);

    if (wetPeak > 1.0e-9f)
        out.wet.applyGain (a.peak / wetPeak * juce::Decibels::decibelsToGain (s.wetGainDb));

    // 2 ms de-click at both ends of the file.
    const int edge = juce::jmin (total / 2, juce::jmax (1, (int) (0.002 * sr)));

    for (auto* b : { &out.dry, &out.wet })
    {
        b->applyGainRamp (0, edge, 0.0f, 1.0f);
        b->applyGainRamp (total - edge, edge, 1.0f, 0.0f);
    }

    out.sampleRate = sr;
    out.dryStartSample = preRoll;
    out.referenceSample = refOut;
    out.used = s;
    out.valid = report (1.0f);
    return out;
}

void ReverseReverbEngine::mixGains (float mix, float& dryGain, float& wetGain)
{
    mix = juce::jlimit (0.0f, 1.0f, mix);
    dryGain = mix >= 1.0f ? 0.0f : std::cos (mix * juce::MathConstants<float>::halfPi);
    wetGain = mix <= 0.0f ? 0.0f : std::sin (mix * juce::MathConstants<float>::halfPi);
}

float ReverseReverbEngine::safetyGain (const RenderResult& r, float mix)
{
    float d = 0, w = 0, peak = 0;
    mixGains (mix, d, w);

    for (int c = 0; c < r.dry.getNumChannels(); ++c)
        for (int i = 0; i < r.dry.getNumSamples(); ++i)
            peak = juce::jmax (peak, std::abs (d * r.dry.getSample (c, i) + w * r.wet.getSample (c, i)));

    const float ceiling = juce::Decibels::decibelsToGain (-0.1f);
    return peak > ceiling ? ceiling / peak : 1.0f;
}

juce::AudioBuffer<float> ReverseReverbEngine::mixdown (const RenderResult& r, float mix)
{
    float d = 0, w = 0;
    mixGains (mix, d, w);
    const float g = safetyGain (r, mix);

    juce::AudioBuffer<float> out (r.dry.getNumChannels(), r.dry.getNumSamples());
    out.clear();

    for (int c = 0; c < out.getNumChannels(); ++c)
    {
        out.addFrom (c, 0, r.dry, c, 0, out.getNumSamples(), d * g);
        out.addFrom (c, 0, r.wet, c, 0, out.getNumSamples(), w * g);
    }

    return out;
}
}
