#pragma once

#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace favoriteColorPalette
{
inline const auto& colors = theme::ThemeColors::browser_folder_colors;

inline constexpr std::array<const char*, 7> names {
    "Red", "Orange", "Yellow", "Green", "Blue", "Purple", "Gray"
};
}
