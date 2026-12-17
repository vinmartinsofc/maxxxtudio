#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>

class ChorusMasterProcessor;

namespace mx
{
class MxPluginShell;
class MxPresetController;
class MxPresetManager;
}

class ChorusMasterEditor final : public juce::AudioProcessorEditor,
                                 private juce::Timer,
                                 private juce::ChangeListener
{
public:
    explicit ChorusMasterEditor (ChorusMasterProcessor&);
    ~ChorusMasterEditor() override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void captureSnapshot (std::array<float, 10>& target) const;
    void applySnapshot (const std::array<float, 10>& source);
    void swapABState (bool toB);

    ChorusMasterProcessor& processor;
    class ChorusMasterControls;
    std::unique_ptr<ChorusMasterControls> controls;
    std::unique_ptr<mx::MxPluginShell> shell;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
    std::array<float, 10> snapshotA {}, snapshotB {};
    bool activeStateB = false;
};
