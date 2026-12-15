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
                   bool boostWaveforms,
                   std::function<void (bool)> onCreateEdgeFadesChanged,
                   std::function<void (bool)> onBoostWaveformsChanged,
                   std::function<std::pair<float, float>()> audioInputLevelProvider,
                   std::function<void (theme::ThemeColors::Variant)> onThemeVariantChanged,
                   std::function<void (mx::MxTheme::PluginVariant)> onPluginThemeChanged,
                   bool showShortcuts = false);

    void showShortcutsPage();
    void closeButtonPressed() override;

private:
    juce::TabbedComponent* tabs = nullptr;
};
