#include "../Source/AudioExporter.h"
#include "../Source/PresetManager.h"
#include "TestUtils.h"

using namespace rr;

int main()
{
    const auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory)
                        .getNonexistentChildFile ("rr-engine-tests", "");
    tmp.createDirectory();
    PresetManager presets (tmp.getChildFile ("presets"));
    check (presets.getPresets().size() == 7, "7 presets de fábrica");

    for (double sr : { 22050.0, 44100.0, 48000.0, 96000.0 })
        for (int channels : { 1, 2 })
        {
            const auto src = makeHit (sr, channels, 0.5, 1.5);
            const auto a = AudioAnalyzer::analyse (src, sr);
            const auto label = std::to_string ((int) sr) + " Hz, " + std::to_string (channels) + " ch: ";
            check (a.valid, label + "análisis válido");
            check (std::abs (a.referenceSample / sr - 0.5) < 0.012, label + "transitorio a 0.5 s (±12 ms)");
            check (std::abs (a.durationSeconds - 1.5) < 0.001, label + "duración");

            const auto r = ReverseReverbEngine::render (src, a, presets.getPresets()[0].settings);
            check (r.valid && r.wet.getNumChannels() == channels, label + "render y canales");
            check (r.dry.getNumSamples() == r.dryStartSample + src.getNumSamples(), label + "duración con pre-roll");
            check (r.referenceSample - r.dryStartSample == a.referenceSample, label + "alineación");

            const int ref = r.referenceSample, q = (int) (0.25 * sr);
            const float early = r.wet.getRMSLevel (0, ref - 4 * q, q);
            const float late  = r.wet.getRMSLevel (0, ref - q, q);
            check (late > early * 2.0f, label + "la reverb crece hacia el transitorio");
            check (r.wet.getMagnitude (ref + (int) (0.02 * sr), q) == 0.0f, label + "sin cola después del pico");
            check (std::abs (r.wet.getSample (0, 0)) < 1.0e-6f, label + "inicio sin clic");
            check (std::abs (r.wet.getMagnitude (0, r.wet.getNumSamples()) - a.peak) < 0.02f, label + "nivel wet = pico original");
        }

    const double sr = 48000.0;
    const auto src = makeHit (sr, 2, 0.2, 1.0);
    const auto a = AudioAnalyzer::analyse (src, sr);
    const auto r = ReverseReverbEngine::render (src, a, {});

    const auto m0 = ReverseReverbEngine::mixdown (r, 0.0f), m50 = ReverseReverbEngine::mixdown (r, 0.5f),
               m100 = ReverseReverbEngine::mixdown (r, 1.0f);
    check (difference (m0, r.dry) < 1.0e-6f, "MIX 0 % = señal original");
    check (difference (m100, r.wet) < 1.0e-6f, "MIX 100 % = solo efecto");
    check (difference (m50, m0) > 0.01f && difference (m50, m100) > 0.01f, "MIX 50 % modifica el audio");
    check (m50.getMagnitude (0, m50.getNumSamples()) <= 1.0f, "sin clipping");
    check (difference (r.wet, ReverseReverbEngine::render (src, a, {}).wet) == 0.0f, "render determinista");

    // Every factory preset must produce different audio.
    std::vector<juce::AudioBuffer<float>> renders;
    for (const auto& p : presets.getPresets())
        renders.push_back (ReverseReverbEngine::render (src, a, p.settings).wet);
    bool distinct = true;
    for (size_t i = 0; i < renders.size(); ++i)
        for (size_t j = i + 1; j < renders.size(); ++j)
            distinct = distinct && (renders[i].getNumSamples() != renders[j].getNumSamples()
                                    || difference (renders[i], renders[j]) > 0.001f);
    check (distinct, "los 7 presets suenan distinto");

    for (auto format : { ExportFormat::pcm24, ExportFormat::float32 })
    {
        const auto file = tmp.getChildFile (format == ExportFormat::pcm24 ? "a24.wav" : "a32.wav");
        juce::String error;
        check (AudioExporter::writeWav (file, m50, sr, format, error), std::string ("escribe ") + file.getFileName().toStdString());
        juce::AudioBuffer<float> back;
        double backRate = 0;
        check (AudioExporter::load (file, back, backRate, error) && backRate == sr
                 && back.getNumChannels() == 2 && back.getNumSamples() == m50.getNumSamples()
                 && difference (back, m50) < 1.0e-5f, std::string ("relee idéntico ") + file.getFileName().toStdString());
    }

    for (const juce::String ext : { "aiff", "flac" })
    {
        const auto file = tmp.getChildFile ("in." + ext);
        std::unique_ptr<juce::AudioFormat> f;
        if (ext == "aiff") f = std::make_unique<juce::AiffAudioFormat>();
        else               f = std::make_unique<juce::FlacAudioFormat>();
        {
            std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
            auto writer = f->createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (sr)
                                                          .withNumChannels (2).withBitsPerSample (24));
            check (writer != nullptr && writer->writeFromAudioSampleBuffer (src, 0, src.getNumSamples()), std::string ("crea ") + ext.toStdString());
        }
        juce::AudioBuffer<float> back;
        double backRate = 0;
        juce::String error;
        check (AudioExporter::load (file, back, backRate, error) && difference (back, src) < 1.0e-5f, std::string ("carga ") + ext.toStdString());
    }

    juce::AudioBuffer<float> silence (2, 4800);
    silence.clear();
    check (! AudioAnalyzer::analyse (silence, sr).valid, "silencio rechazado");
    check (! AudioAnalyzer::analyse ({}, sr).valid, "buffer vacío rechazado");
    const auto tiny = makeHit (sr, 1, 0.0, 0.01);
    check (ReverseReverbEngine::render (tiny, AudioAnalyzer::analyse (tiny, sr), {}).valid, "muestra de 10 ms");
    check (! AudioAnalyzer::analyse (src, sr, [] (float) { return false; }).valid, "cancelación");

    juce::String error;
    check (presets.saveUser ("Mi preset", { 3.3f }, error), "guarda preset de usuario");
    PresetManager reread (tmp.getChildFile ("presets"));
    check (reread.find ("Mi preset") != nullptr && std::abs (reread.find ("Mi preset")->settings.decaySeconds - 3.3f) < 1.0e-4f,
           "recupera preset de usuario");
    check (! presets.saveUser ("Default Reverse", {}, error), "no sobrescribe presets de fábrica");
    check (presets.removeUser ("Mi preset"), "borra preset de usuario");

    tmp.deleteRecursively();
    return summary();
}
