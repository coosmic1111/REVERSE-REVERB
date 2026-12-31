// Drives the real processor and editor without a DAW.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "TestUtils.h"

using namespace rr;

static bool waitIdle (ReverseReverbProcessor& p)
{
    for (int i = 0; i < 6000 && p.isBusy(); ++i)
        juce::Thread::sleep (10);
    return ! p.isBusy();
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("rr-plugin-tests", "");
    tmp.createDirectory();

    const double sr = 44100.0;
    const auto sample = tmp.getChildFile ("golpe.wav");
    juce::String error;
    check (AudioExporter::writeWav (sample, makeHit (sr, 2, 0.3, 1.5), sr, ExportFormat::pcm24, error), "crea la muestra");

    juce::MemoryBlock state;
    {
        ReverseReverbProcessor p;
        p.setExportFolder (tmp.getChildFile ("renders"));
        p.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> block (2, 512);
        juce::MidiBuffer midi;

        block.clear();
        block.setSample (0, 5, 0.25f);
        p.processBlock (block, midi);
        check (block.getSample (0, 5) == 0.25f, "la señal de la pista pasa intacta");

        p.loadSample (sample);
        check (waitIdle (p) && p.getSession() != nullptr && p.getError().isEmpty(), "carga, analiza y genera");

        const auto render50 = p.exportCurrent (error);
        check (render50.existsAsFile() && render50.getFileName().startsWith ("ReverseReverb_Processed_"), "WAV automático");

        p.parameters.getParameter ("mix")->setValueNotifyingHost (1.0f);
        const auto render100 = p.exportCurrent (error);
        juce::AudioBuffer<float> a, b;
        double ra = 0, rb = 0;
        const auto copy = tmp.getChildFile ("m100.wav");
        check (render100.copyFileTo (copy) && AudioExporter::load (copy, a, ra, error), "relee MIX 100");
        p.parameters.getParameter ("mix")->setValueNotifyingHost (0.0f);
        check (AudioExporter::load (p.exportCurrent (error), b, rb, error) && difference (a, b) > 0.05f,
               "MIX cambia el archivo exportado");
        check (ra == sr && a.getNumChannels() == 2, "conserva frecuencia y estéreo");

        p.parameters.getParameter ("mix")->setValueNotifyingHost (1.0f);
        p.togglePreview (ReverseReverbProcessor::Preview::result);
        float heard = 0.0f;
        for (int i = 0; i < 300; ++i)
        {
            block.clear();
            p.processBlock (block, midi);
            heard = juce::jmax (heard, block.getMagnitude (0, 512));
        }
        check (heard > 0.1f, "la preescucha suena");
        check (! p.isPlaying (ReverseReverbProcessor::Preview::result), "la preescucha se detiene al final");

        p.applyPreset (*p.presets.find ("Ambient Reverse"));
        check (waitIdle (p) && p.getSession()->render.used.decaySeconds > 3.0f, "el preset regenera el efecto");

        p.parameters.getParameter ("mix")->setValueNotifyingHost (0.73f);
        p.getStateInformation (state);

        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        check (editor != nullptr && editor->getWidth() == 960, "el editor se abre");
        if (argc > 1)
        {
            const juce::File png (argv[1]);
            png.deleteFile();
            juce::FileOutputStream stream (png);
            juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), stream);
        }
        editor.reset();
        editor.reset (p.createEditor());
        check (editor != nullptr, "el editor se cierra y reabre");
    }

    {
        ReverseReverbProcessor restored;
        restored.setStateInformation (state.getData(), (int) state.getSize());
        check (waitIdle (restored) && restored.getSession() != nullptr, "restaura la muestra del proyecto");
        check (restored.getPresetName() == "Ambient Reverse", "restaura el preset");
        check (juce::roundToInt (restored.getMix() * 100.0f) == 73, "restaura MIX");
        restored.loadSample (tmp.getChildFile ("no-existe.wav"));
        check (waitIdle (restored) && restored.getError().isNotEmpty() && restored.getSession() != nullptr,
               "archivo inexistente: error sin perder la sesión");
        restored.setStateInformation ("basura", 6);
        check (true, "estado corrupto ignorado");
        restored.regenerate();
    }   // destroyed while a job may be running

    check (true, "cierre durante un proceso sin bloqueo");
    tmp.deleteRecursively();
    return summary();
}
