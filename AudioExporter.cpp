#include "AudioExporter.h"
#include "ReverseReverbEngine.h"

namespace rr
{
bool AudioExporter::load (const juce::File& file, juce::AudioBuffer<float>& audio,
                          double& sampleRate, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    if (! file.existsAsFile())
    {
        error = juce::String::fromUTF8 ("No se encuentra el archivo.");
        return false;
    }

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
    {
        error = juce::String::fromUTF8 ("Formato no compatible o archivo dañado.");
        return false;
    }

    if ((double) reader->lengthInSamples / reader->sampleRate > ReverseReverbEngine::maxInputSeconds)
    {
        error = juce::String::fromUTF8 ("La muestra supera el máximo de 120 segundos.");
        return false;
    }

    const int channels = juce::jlimit (1, 2, (int) reader->numChannels);
    audio.setSize (channels, (int) reader->lengthInSamples);

    if (! reader->read (&audio, 0, audio.getNumSamples(), 0, true, channels > 1))
    {
        error = juce::String::fromUTF8 ("Error al leer el audio.");
        return false;
    }

    sampleRate = reader->sampleRate;
    return true;
}

bool AudioExporter::writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio,
                              double sampleRate, ExportFormat format, juce::String& error)
{
    const auto fail = [&error] (const char* message)
    {
        error = juce::String::fromUTF8 (message);
        return false;
    };

    if (audio.getNumSamples() == 0)
        return fail ("No hay audio que exportar.");

    if (! file.getParentDirectory().createDirectory())
        return fail ("No se pudo crear la carpeta de exportación.");

    // Write to a temporary file first so a failure never leaves a broken WAV.
    juce::TemporaryFile temp (file);

    {
        std::unique_ptr<juce::OutputStream> stream = temp.getFile().createOutputStream();

        if (stream == nullptr)
            return fail ("No se puede escribir en la carpeta de exportación.");

        using Options = juce::AudioFormatWriterOptions;
        const bool isFloat = format == ExportFormat::float32;
        juce::WavAudioFormat wav;
        auto writer = wav.createWriterFor (stream, Options().withSampleRate (sampleRate)
                                                            .withNumChannels (audio.getNumChannels())
                                                            .withBitsPerSample (isFloat ? 32 : 24)
                                                            .withSampleFormat (isFloat ? Options::SampleFormat::floatingPoint
                                                                                       : Options::SampleFormat::integral));

        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples()))
            return fail ("Error al escribir el WAV.");
    }

    return temp.overwriteTargetFileWithTemporary() || fail ("No se pudo guardar el WAV.");
}

juce::File AudioExporter::nextRenderFile (const juce::File& folder, const juce::String& sourceName, int mixPercent)
{
    const auto base = "ReverseReverb_Processed_"
                    + juce::File::createLegalFileName (sourceName).substring (0, 40)
                    + "_mix" + juce::String (mixPercent)
                    + "_" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S");

    return folder.getNonexistentChildFile (base, ".wav", false);
}
}
