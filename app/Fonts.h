#pragma once

#include <juce_graphics/juce_graphics.h>

namespace Fonts
{
struct TextTokens final
{
    static constexpr float minimumText = 10.0f;
    static constexpr float controlLabel = 11.0f;
    static constexpr float valueText = 11.0f;
    static constexpr float sectionTitle = 11.0f;
    static constexpr float secondaryText = 10.0f;
    static constexpr float normalTextContrast = 4.5f;
    static constexpr float secondaryTextContrast = 4.5f;

    static constexpr float atLeast (float size, float minimum) noexcept
    {
        return size < minimum ? minimum : size;
    }
};

void initialise();

juce::FontOptions body (float size);
juce::FontOptions label (float size);
juce::FontOptions heading (float size);
juce::FontOptions strong (float size);
juce::FontOptions mono (float size);
}
