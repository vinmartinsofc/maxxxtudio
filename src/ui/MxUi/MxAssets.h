#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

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
    lavaMeterWellHighRes,
    lavaMeterFill,
    lavaMeterWell,
    lavaDropdownNormal,
    lavaDropdownNormalHighRes,
    lavaDropdownHover,
    lavaDropdownHoverHighRes,
    lavaPushButtonNormal,
    lavaPushButtonNormalHighRes,
    lavaPushButtonHover,
    lavaPushButtonHoverHighRes,
    lavaPushButtonActive,
    lavaPushButtonActiveHighRes,
    lavaPushButtonDisabled,
    lavaPushButtonDisabledHighRes,
    lavaToggleOff,
    lavaToggleOffHighRes,
    lavaToggleOn,
    lavaToggleOnHighRes,
    lavaModePillInactive,
    lavaModePillInactiveHighRes,
    lavaModePillActive,
    lavaModePillActiveHighRes,
    lavaTabBarBackground,
    lavaTabBarBackgroundHighRes,
    lavaTabInactive,
    lavaTabInactiveHighRes,
    lavaTabHover,
    lavaTabHoverHighRes,
    lavaTabActive,
    lavaTabActiveHighRes,
    lavaTabDisabled,
    lavaTabDisabledHighRes,
    lavaMeterScaleDb,
    lavaMeterScaleDbHighRes,
    lavaDisplayScreenFrame,
    lavaDisplayScreenFrameHighRes,
    lavaHeaderBarBackground,
    lavaHeaderBarBackgroundHighRes,
    lavaPadEmpty,
    lavaPadEmptyHighRes,
    lavaPadLoaded,
    lavaPadLoadedHighRes,
    lavaPadHover,
    lavaPadHoverHighRes,
    lavaPadSelected,
    lavaPadSelectedHighRes,
    lavaPadPressed,
    lavaPadPressedHighRes,
    lavaPadSelectedRimMask,
    lavaPadSelectedRimMaskHighRes,
    lavaPadLedMask,
    lavaPadLedMaskHighRes
};

enum class MxSvgIcon
{
    previous,
    next,
    link,
    settings,
    select,
    magnet,
    pointToPoint,
    curveLinear,
    curveSmooth,
    curveSCurve,
    grid,
    undo,
    redo,
    trash,
    power,
    eqBell,
    eqHighShelf,
    eqLowShelf,
    lfoSaw,
    lfoSine,
    lfoSquare,
    lfoTriangle,
    stereoWidth
};

class MxAssets final
{
public:
    static juce::Image getOriginalImage (Asset asset);
    static juce::Image getImage (Asset asset, int width, int height,
                                 float scaleFactor = 1.0f);
    static std::unique_ptr<juce::Drawable> createSvgIcon (
        MxSvgIcon icon, juce::Colour colour, int size = 24);
    static juce::String getTextResource (const char* name);
    static void clearCache();
};
}
