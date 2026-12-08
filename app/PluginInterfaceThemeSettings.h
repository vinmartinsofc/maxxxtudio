#pragma once

#include "Theme.h"
#include <juce_data_structures/juce_data_structures.h>

namespace pluginInterfaceThemeSettings
{
inline constexpr const char* propertyKey = "pluginInterfaceTheme";

inline theme::ThemeColors::Variant loadAppColorTheme (
    const juce::PropertiesFile* settings)
{
    constexpr auto defaultVariant = theme::ThemeColors::Variant::neutralStudioGraphite;
    const int defaultIndex = theme::ThemeColors::variantIndex (defaultVariant);
    const int savedIndex = settings != nullptr
        ? settings->getIntValue ("themeVariant", defaultIndex) : defaultIndex;
    return theme::ThemeColors::variantFromIndex (savedIndex);
}

inline mx::MxTheme::PluginVariant load (const juce::PropertiesFile* settings)
{
    const int savedIndex = settings != nullptr
        ? settings->getIntValue (propertyKey, 0) : 0;
    return mx::MxTheme::pluginVariantFromIndex (savedIndex);
}

inline bool save (juce::PropertiesFile* settings, mx::MxTheme::PluginVariant variant)
{
    if (settings == nullptr)
        return true;

    settings->setValue (propertyKey, mx::MxTheme::pluginVariantIndex (variant));
    return settings->saveIfNeeded();
}
}
