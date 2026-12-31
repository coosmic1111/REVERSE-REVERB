#pragma once
#include "ReverseReverbEngine.h"
#include <juce_data_structures/juce_data_structures.h>

namespace rr
{
struct Preset
{
    juce::String name;
    ReverbSettings settings;
    bool factory = false;
};

/** Factory presets plus user presets stored as XML files. Message thread only. */
class PresetManager
{
public:
    explicit PresetManager (juce::File userFolder);
    PresetManager() : PresetManager (defaultFolder()) {}

    static juce::File defaultFolder();
    static juce::ValueTree toTree (const ReverbSettings&);
    static ReverbSettings fromTree (const juce::ValueTree&);   // clamps to safe ranges

    void refresh();
    const std::vector<Preset>& getPresets() const { return presets; }
    const Preset* find (const juce::String& name) const;
    bool saveUser (const juce::String& name, const ReverbSettings&, juce::String& error);
    bool removeUser (const juce::String& name);
    juce::File getFolder() const { return folder; }

private:
    juce::File fileFor (const juce::String& name) const;
    juce::File folder;
    std::vector<Preset> presets;
};
}
