#pragma once

#include "MxAssets.h"
#include <juce_graphics/juce_graphics.h>

namespace mx
{
struct MxSkin
{
    juce::Image capImage;
    juce::Image bezelImage;
    juce::Colour capRimTop;
    juce::Colour capRimBottom;
    juce::Image buttonFaceImage;
    juce::Image ledOffImage;
    juce::Image ledOnImage;
    juce::Image panelTexture;
    juce::Image sectionTexture;
    juce::Colour capTint;
    juce::Colour bgSurfaceHover;
    juce::Colour pillInactiveBg;
    juce::Colour pillInactiveBorder;
    juce::Colour pillInactiveFg;
    juce::Colour pillActiveBg;
    juce::Colour pillActiveBorder;
    juce::Colour pillActiveFg;
    juce::Colour ringTop;
    juce::Colour ringBottom;
    juce::Colour ringOuterTop;
    juce::Colour ringOuterBottom;
    juce::Colour rimDark;
    juce::Colour rimLight;
    juce::Colour tickColour;
    juce::Colour indicatorColour;
    juce::Colour metalKnobTickColour;
    juce::Colour metalKnobIndicatorColour;
    juce::Colour shadowColour;
    juce::Colour panelTop;
    juce::Colour panelBottom;
    juce::Colour panelBorder;
    juce::Colour panelTint;
    juce::Colour panelGradientTop;
    juce::Colour panelGradientBottom;
    juce::Colour sectionGradientTop;
    juce::Colour sectionGradientBottom;
    juce::Colour headerGradientTop;
    juce::Colour headerGradientBottom;
    juce::Colour plateTopHighlight;
    juce::Colour plateBottomShadow;
    juce::Colour plateCornerGlow;
    juce::Colour windowBackground;
    juce::Colour windowTextureTint;
    juce::Colour actionBorderTop;
    juce::Colour actionBorderBottom;
    juce::Colour textPrimary;
    juce::Colour textSecondary;
    juce::Colour accentStart;
    juce::Colour accentEnd;
    juce::Colour accentGlow;
    juce::Colour accentActive;
    juce::Colour accentWarning;
    juce::Colour accentClip;
    juce::Colour labelText;
    juce::Colour grooveDark;
    juce::Colour grooveLight;
    juce::Colour screwHead;
    juce::Colour screwSlot;
    juce::Colour meterWell;
    juce::Colour meterScale;
    juce::Colour meterGreen;
    juce::Colour meterYellow;
    juce::Colour meterRed;
    juce::Colour meterSegmentOff;
    juce::Colour valueFieldBackground;
    juce::Colour valueFieldBorderDark;
    juce::Colour valueFieldBorderLight;
    bool isSilver = false;
    bool showScrews = false;
    float smallKnobFaceContrast = 1.0f;
    float textureOpacity = 0.15f;

    juce::Colour inactiveButtonText() const noexcept
    {
        return isSilver ? pillActiveFg : pillInactiveFg;
    }

    juce::Colour inactiveTabText() const noexcept
    {
        return isSilver ? textSecondary.darker (0.20f) : textSecondary;
    }

    static MxSkin current (int imageWidth = 256, int imageHeight = 256,
                           float scaleFactor = 1.0f);
    static MxSkin currentAppTheme (int imageWidth = 256, int imageHeight = 256,
                                   float scaleFactor = 1.0f);
};

inline juce::ColourGradient meterFillGradient (
    const MxSkin& skin, juce::Point<float> start, juce::Point<float> end,
    float opacity = 1.0f)
{
    const auto applyOpacity = [opacity] (juce::Colour colour)
    {
        return colour.withMultipliedAlpha (opacity);
    };
    juce::ColourGradient gradient (
        applyOpacity (skin.meterGreen), start.x, start.y,
        applyOpacity (skin.meterRed), end.x, end.y, false);
    gradient.addColour (0.72, applyOpacity (skin.meterYellow));
    gradient.addColour (0.92, applyOpacity (skin.meterRed));
    return gradient;
}
}
