#pragma once

#include "Theme.h"
#include <juce_data_structures/juce_data_structures.h>

namespace pluginInterfaceThemeSettings
{
inline constexpr const char* appThemePropertyKey = "themeVariant";

inline theme::ThemeColors::Variant loadAppColorTheme (
    const juce::PropertiesFile* settings)
{
    constexpr auto defaultVariant = theme::ThemeColors::Variant::neutralStudioGraphite;
    const int defaultIndex = theme::ThemeColors::variantIndex (defaultVariant);
    const int savedIndex = settings != nullptr
        ? settings->getIntValue (appThemePropertyKey, defaultIndex) : defaultIndex;
    return theme::ThemeColors::variantFromIndex (savedIndex);
}
}
