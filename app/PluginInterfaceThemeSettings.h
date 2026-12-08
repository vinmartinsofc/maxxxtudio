#pragma once

#include "Theme.h"
#include <juce_data_structures/juce_data_structures.h>

namespace pluginInterfaceThemeSettings
{
inline constexpr const char* propertyKey = "pluginInterfaceTheme";

inline mx::MxTheme::PluginVariant load (
    const juce::PropertiesFile* settings, theme::ThemeColors::Variant appVariant)
{
    const int fallback = appVariant == theme::ThemeColors::Variant::silver ? 1 : 0;
    const int savedIndex = settings != nullptr
        ? settings->getIntValue (propertyKey, fallback) : fallback;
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
