#include "AudioAnalyzer.h"
#include <algorithm>
#include <cmath>

namespace rr
{
AnalysisResult AudioAnalyzer::analyse (const juce::AudioBuffer<float>& audio, double sampleRate,
                                       const ProgressFn& progress)
{
    AnalysisResult r;
    const int n = audio.getNumSamples(), channels = audio.getNumChannels();

    if (n <= 0 || channels <= 0 || sampleRate <= 0.0)
        return r;

    auto report = [&] (float p) { return progress == nullptr || progress (p); };

    r.sampleRate = sampleRate;
    r.durationSeconds = n / sampleRate;

    const int hop = juce::jmax (1, (int) std::lround (sampleRate * 0.005));
    r.envelopeHopSeconds = hop / sampleRate;

    double total = 0.0;

    for (int start = 0; start < n; start += hop)
    {
        const int len = juce::jmin (hop, n - start);
        double sum = 0.0;

        for (int c = 0; c < channels; ++c)
        {
            const float* d = audio.getReadPointer (c) + start;

            for (int i = 0; i < len; ++i)
            {
                const float v = std::isfinite (d[i]) ? d[i] : 0.0f;
                sum += (double) v * v;
                r.peak = juce::jmax (r.peak, std::abs (v));
            }
        }

        total += sum;
        r.envelope.push_back ((float) std::sqrt (sum / (len * channels)));
    }

    if (r.peak < 1.0e-5f || ! report (0.25f))
        return r;

    r.rms = (float) std::sqrt (total / ((double) n * channels));
    r.crestDb = juce::Decibels::gainToDecibels (r.peak / juce::jmax (r.rms, 1.0e-9f));

    const float maxEnv = *std::max_element (r.envelope.begin(), r.envelope.end());
    const int hops = (int) r.envelope.size();

    int activeHops = 0;
    for (float e : r.envelope)
        if (e > maxEnv * 0.01f)
            ++activeHops;

    r.activeSeconds = activeHops * r.envelopeHopSeconds;

    // Onsets: a hop that is clearly louder than the recent past (mean of 4 hops).
    const int minGap = juce::jmax (1, (int) (0.08 / r.envelopeHopSeconds));
    int lastOnset = -minGap;

    for (int i = 0; i < hops; ++i)
    {
        float past = 0.0f;
        for (int k = 1; k <= 4; ++k)
            past += i - k >= 0 ? r.envelope[(size_t) (i - k)] : 0.0f;
        past *= 0.25f;

        const float now = r.envelope[(size_t) i];

        if (now > maxEnv * 0.1f && now > past * 1.8f && i - lastOnset >= minGap)
        {
            // Refine to the first sample that reaches 25 % of the local peak.
            const int from = juce::jmax (0, (i - 1) * hop), to = juce::jmin (n, (i + 2) * hop);
            const float threshold = 0.25f * audio.getMagnitude (from, to - from);
            int position = from;

            for (bool found = false; position < to - 1 && ! found; )
            {
                for (int c = 0; c < channels; ++c)
                    found = found || std::abs (audio.getSample (c, position)) >= threshold;

                if (! found)
                    ++position;
            }

            r.transients.push_back (position);
            lastOnset = i;
        }
    }

    if (! report (0.5f))
        return r;

    // Main peaks: the loudest envelope hops, at least 100 ms apart (max. 8).
    std::vector<int> order ((size_t) hops);
    for (int i = 0; i < hops; ++i)
        order[(size_t) i] = i;

    std::stable_sort (order.begin(), order.end(),
                      [&] (int a, int b) { return r.envelope[(size_t) a] > r.envelope[(size_t) b]; });

    const int peakGap = juce::jmax (1, (int) (0.1 / r.envelopeHopSeconds));

    for (int i : order)
    {
        if ((int) r.peaks.size() >= 8 || r.envelope[(size_t) i] < maxEnv * 0.25f)
            break;

        const int position = juce::jmin (n - 1, i * hop);

        if (std::none_of (r.peaks.begin(), r.peaks.end(),
                          [&] (int p) { return std::abs (p - position) < peakGap * hop; }))
            r.peaks.push_back (position);
    }

    // Most energetic 50 ms window.
    const int window = 10;
    double running = 0.0, best = -1.0;

    for (int i = 0; i < hops; ++i)
    {
        running += std::pow ((double) r.envelope[(size_t) i], 2.0);

        if (i >= window)
            running -= std::pow ((double) r.envelope[(size_t) (i - window)], 2.0);

        if (running > best)
        {
            best = running;
            r.maxEnergySample = juce::jlimit (0, n - 1, (i - window / 2) * hop);
        }
    }

    // Reference point: the first onset that is reasonably strong, else first audible sample.
    bool haveReference = false;

    for (int t : r.transients)
    {
        const int h = juce::jlimit (0, hops - 1, t / hop);
        float local = 0.0f;

        for (int k = h; k < juce::jmin (hops, h + 8); ++k)
            local = juce::jmax (local, r.envelope[(size_t) k]);

        if (local >= maxEnv * 0.35f)
        {
            r.referenceSample = t;
            haveReference = true;
            break;
        }
    }

    if (! haveReference)
        for (int i = 0; i < hops; ++i)
            if (r.envelope[(size_t) i] > maxEnv * 0.1f)
            {
                r.referenceSample = juce::jmin (n - 1, i * hop);
                break;
            }

    // Spectral centroid from Hann-windowed 2048-point frames.
    constexpr int order2 = 11, size = 1 << order2;
    juce::dsp::FFT fft (order2);
    juce::dsp::WindowingFunction<float> hann (size, juce::dsp::WindowingFunction<float>::hann);
    std::vector<float> frame (size * 2);
    double weighted = 0.0, magnitude = 0.0;

    for (int start = 0; start < n; start += size)
    {
        std::fill (frame.begin(), frame.end(), 0.0f);

        for (int i = 0; i < juce::jmin (size, n - start); ++i)
        {
            float mono = 0.0f;
            for (int c = 0; c < channels; ++c)
                mono += audio.getSample (c, start + i);

            frame[(size_t) i] = std::isfinite (mono) ? mono / (float) channels : 0.0f;
        }

        hann.multiplyWithWindowingTable (frame.data(), size);
        fft.performFrequencyOnlyForwardTransform (frame.data());

        for (int bin = 1; bin < size / 2; ++bin)
        {
            const double power = (double) frame[(size_t) bin] * frame[(size_t) bin];
            weighted += power * bin * sampleRate / size;
            magnitude += power;
        }

        if (! report (0.5f + 0.5f * (float) start / (float) n))
            return r;
    }

    r.spectralCentroidHz = magnitude > 0.0 ? (float) (weighted / magnitude) : 0.0f;
    r.percussive = r.crestDb > 12.0f && r.activeSeconds < 0.8;
    r.valid = report (1.0f);
    return r;
}
}
