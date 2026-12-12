#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

class ChorusMasterProcessor;

namespace mx
{
class MxPluginShell;
class MxPresetController;
class MxPresetManager;
}

class ChorusMasterEditor final : public juce::AudioProcessorEditor,
                                 private juce::Timer
{
public:
    explicit ChorusMasterEditor (ChorusMasterProcessor&);
    ~ChorusMasterEditor() override;
    void resized() override;

private:
    void timerCallback() override;

    ChorusMasterProcessor& processor;
    class ChorusMasterControls;
    std::unique_ptr<ChorusMasterControls> controls;
    std::unique_ptr<mx::MxPluginShell> shell;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
};
