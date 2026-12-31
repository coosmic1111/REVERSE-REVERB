#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace rr
{
class PluginLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PluginLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float position,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

/** Source of the native drag (OLE CF_HDROP on Windows) towards the DAW or Explorer. */
class DragHandle : public juce::Component
{
public:
    std::function<void()> onStartDrag;
    DragHandle() { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseDrag (const juce::MouseEvent& e) override;
private:
    bool started = false;
};

class ReverseReverbEditor : public juce::AudioProcessorEditor,
                            public juce::FileDragAndDropTarget,
                            public juce::DragAndDropContainer,
                            private juce::Timer
{
public:
    explicit ReverseReverbEditor (ReverseReverbProcessor&);
    ~ReverseReverbEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    void timerCallback() override;
    void refreshPresetBox();
    void chooseSample();
    void exportAs();
    void showInFolder();
    void startDrag();
    void showSettingsMenu();
    void askPresetName();
    void paintHeader (juce::Graphics&);
    void paintDropZone (juce::Graphics&);
    void paintGraph (juce::Graphics&);
    void rebuildPaths();

    ReverseReverbProcessor& processor;
    PluginLookAndFeel lookAndFeel;
    juce::ComboBox presetBox;
    juce::TextButton settingsButton, loadButton { "LOAD SAMPLE" }, playSource, playResult,
                     exportButton { "EXPORT WAV" }, folderButton { "SHOW IN FOLDER" };
    juce::Slider mixSlider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::AudioProcessorValueTreeState::SliderAttachment mixAttachment;
    DragHandle dragHandle;
    std::unique_ptr<juce::FileChooser> chooser;
    std::shared_ptr<const Session> shown;
    juce::Path sourcePath, dryPath, wetPath, envelopePath;
    juce::String shownPreset, localError;
    bool dragOver = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverseReverbEditor)
};
}
