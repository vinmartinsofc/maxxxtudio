#pragma once

#include "MxAssets.h"
#include <juce_graphics/juce_graphics.h>

namespace mx
{
struct MxSkin
{
    juce::Image capImage;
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
    juce::Colour shadowColour;
    juce::Colour panelTop;
    juce::Colour panelBottom;
    juce::Colour panelBorder;
    juce::Colour panelTint;
    juce::Colour panelGradientTop;
    juce::Colour panelGradientBottom;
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
    juce::Colour meterWell;
    juce::Colour meterScale;
    juce::Colour meterGreen;
    juce::Colour meterYellow;
    juce::Colour meterRed;
    juce::Colour meterSegmentOff;
    juce::Colour valueFieldBackground;
    juce::Colour valueFieldBorderDark;
    juce::Colour valueFieldBorderLight;
    float smallKnobFaceContrast = 1.0f;
    float textureOpacity = 0.15f;

    static MxSkin current (int imageWidth = 256, int imageHeight = 256,
                           float scaleFactor = 1.0f);
};
}
