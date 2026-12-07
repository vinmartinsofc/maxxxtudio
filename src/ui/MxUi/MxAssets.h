#pragma once

#include <juce_graphics/juce_graphics.h>

namespace mx
{
enum class Asset
{
    buttonFaceDark,
    knobFaceBright,
    knobFaceSilver,
    knobBezelSilver,
    knobCapDark,
    ledOffDark,
    ledOnDark,
    panelDark,
    panelSilver,
    panelSilverSoft,
    sectionGraphite
};

class MxAssets final
{
public:
    static juce::Image getOriginalImage (Asset asset);
    static juce::Image getImage (Asset asset, int width, int height,
                                 float scaleFactor = 1.0f);
    static void clearCache();
};
}
