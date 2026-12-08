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
    sectionGraphite,
    panelDarkSeamless,
    sectionGraphiteSeamless,
    lavaKnobBackplate36,
    lavaKnobBackplate36HighRes,
    lavaKnobBackplate48,
    lavaKnobBackplate48HighRes,
    lavaKnobBackplate72,
    lavaKnobBackplate72HighRes,
    lavaKnobCap36,
    lavaKnobCap36HighRes,
    lavaKnobCap48,
    lavaKnobCap48HighRes,
    lavaKnobCap72,
    lavaKnobCap72HighRes,
    lavaCarbonWeave,
    lavaPanelCard,
    lavaPanelCardHighRes,
    lavaMeterFillHighRes,
    lavaMeterWellHighRes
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
