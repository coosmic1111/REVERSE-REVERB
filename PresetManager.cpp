#include "PresetManager.h"

namespace rr
{
namespace
{
    struct Field { const char* id; float ReverbSettings::* member; float min, max; };

    const Field fields[] = {
        { "decay",    &ReverbSettings::decaySeconds,  0.2f, 10.0f },
        { "swell",    &ReverbSettings::swellSeconds,  0.1f, 10.0f },
        { "damping",  &ReverbSettings::damping,       0.1f, 1.0f },
        { "lowCut",   &ReverbSettings::lowCutHz,      20.0f, 1000.0f },
        { "highCut",  &ReverbSettings::highCutHz,     1000.0f, 20000.0f },
        { "preDelay", &ReverbSettings::preDelayMs,    0.0f, 500.0f },
        { "width",    &ReverbSettings::width,         0.0f, 1.0f },
        { "shape",    &ReverbSettings::shape,         0.0f, 3.0f },
        { "source",   &ReverbSettings::sourceSeconds, 0.05f, 4.0f },
        { "wetGain",  &ReverbSettings::wetGainDb,     -24.0f, 6.0f }
    };

    //                        decay swell damp  lowCut highCut  preD width shape src  wet
    const std::vector<Preset> factoryPresets {
        { "Default Reverse",    { 2.0f, 1.5f, 0.55f, 120, 11000,  0, 1.0f, 0.6f, 0.8f,  0 }, true },
        { "Vocal Reverse",      { 2.2f, 1.6f, 0.50f, 220,  9000,  0, 0.8f, 0.8f, 0.6f, -2 }, true },
        { "Ambient Reverse",    { 5.0f, 3.5f, 0.65f, 150,  9000,  0, 1.0f, 0.3f, 1.5f,  0 }, true },
        { "Short Reverse",      { 0.9f, 0.6f, 0.60f, 120, 13000,  0, 0.8f, 0.5f, 0.4f,  0 }, true },
        { "Long Reverse",       { 4.5f, 4.0f, 0.55f, 120, 10000,  0, 1.0f, 0.6f, 1.2f,  0 }, true },
        { "Percussion Reverse", { 1.2f, 0.9f, 0.70f, 180, 14000,  0, 0.9f, 1.0f, 0.3f,  0 }, true },
        { "Cinematic Reverse",  { 7.0f, 5.0f, 0.45f,  60,  8000, 60, 1.0f, 1.2f, 2.0f,  1 }, true }
    };
}

PresetManager::PresetManager (juce::File userFolder) : folder (std::move (userFolder))
{
    refresh();
}

juce::File PresetManager::defaultFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
             .getChildFile ("Independent Audio Tools/REVERSE REVERB/Presets");
}

juce::ValueTree PresetManager::toTree (const ReverbSettings& s)
{
    juce::ValueTree tree ("SETTINGS");

    for (const auto& f : fields)
        tree.setProperty (f.id, s.*(f.member), nullptr);

    return tree;
}

ReverbSettings PresetManager::fromTree (const juce::ValueTree& tree)
{
    ReverbSettings s;

    for (const auto& f : fields)
    {
        const float v = (float) tree.getProperty (f.id, s.*(f.member));

        if (std::isfinite (v))
            s.*(f.member) = juce::jlimit (f.min, f.max, v);
    }

    return s;
}

juce::File PresetManager::fileFor (const juce::String& name) const
{
    return folder.getChildFile (juce::File::createLegalFileName (name) + ".rrpreset");
}

void PresetManager::refresh()
{
    presets = factoryPresets;

    for (const auto& file : folder.findChildFiles (juce::File::findFiles, false, "*.rrpreset"))
        if (auto xml = juce::parseXML (file))
        {
            const auto tree = juce::ValueTree::fromXml (*xml);
            const auto name = file.getFileNameWithoutExtension();

            if (tree.hasType ("SETTINGS") && find (name) == nullptr)
                presets.push_back ({ name, fromTree (tree), false });
        }
}

const Preset* PresetManager::find (const juce::String& name) const
{
    for (const auto& p : presets)
        if (p.name.equalsIgnoreCase (name))
            return &p;

    return nullptr;
}

bool PresetManager::saveUser (const juce::String& rawName, const ReverbSettings& s, juce::String& error)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    const auto* existing = find (name);

    if (name.isEmpty() || (existing != nullptr && existing->factory))
    {
        error = juce::String::fromUTF8 ("Elige un nombre distinto de los presets de fábrica.");
        return false;
    }

    auto xml = toTree (s).createXml();

    if (! folder.createDirectory() || xml == nullptr || ! xml->writeTo (fileFor (name)))
    {
        error = "No se pudo guardar el preset.";
        return false;
    }

    refresh();
    return true;
}

bool PresetManager::removeUser (const juce::String& name)
{
    const auto* p = find (name);

    if (p == nullptr || p->factory || ! fileFor (name).deleteFile())
        return false;

    refresh();
    return true;
}
}
