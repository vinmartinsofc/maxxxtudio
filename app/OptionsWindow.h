#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginScanner.h"
#include "Theme.h"
#include <functional>
#include <utility>

class OptionsWindow final : public juce::DocumentWindow
{
public:
    OptionsWindow (juce::AudioDeviceManager&, PluginScanner&, bool createEdgeFades,
                   std::function<void (bool)> onCreateEdgeFadesChanged,
                   std::function<std::pair<float, float>()> audioInputLevelProvider,
                   bool showShortcuts = false);

    void showShortcutsPage();
    bool keyPressed (const juce::KeyPress&) override;
    void closeButtonPressed() override;

private:
    juce::TabbedComponent* tabs = nullptr;
};
