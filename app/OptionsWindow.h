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
                   std::function<void (theme::ThemeColors::Variant)> onThemeVariantChanged,
                   std::function<void (mx::MxTheme::PluginVariant)> onPluginThemeChanged);

    void closeButtonPressed() override;
};
