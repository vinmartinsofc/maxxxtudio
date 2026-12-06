#pragma once

#include "MxAssets.h"
#include <juce_graphics/juce_graphics.h>

namespace mx
{
struct MxSkin
{
    juce::Image capImage;
    juce::Image bezelImage;
    juce::Image panelTexture;
    juce::Image glassTexture;
    juce::Colour ringTop;
    juce::Colour ringBottom;
    juce::Colour ringOuterTop;
    juce::Colour ringOuterBottom;
    juce::Colour rimDark;
    juce::Colour rimLight;
    juce::Colour tickColour;
    juce::Colour indicatorColour;
    juce::Colour trackDim;
    juce::Colour shadowColour;
    juce::Colour panelTop;
    juce::Colour panelBottom;
    juce::Colour panelBorder;
    juce::Colour panelTint;
    juce::Colour panelGradientTop;
    juce::Colour panelGradientBottom;
    juce::Colour windowTextureTint;
    juce::Colour textPrimary;
    juce::Colour textSecondary;
    juce::Colour accentStart;
    juce::Colour accentEnd;
    juce::Colour accentGlow;
    juce::Colour meterWell;
    juce::Colour meterScale;
    juce::Colour meterRed;
    juce::Colour valueFieldBackground;
    juce::Colour valueFieldBorderDark;
    juce::Colour valueFieldBorderLight;
    float smallKnobFaceContrast = 1.0f;
    float textureOpacity = 0.15f;

    static MxSkin current (int imageWidth = 256, int imageHeight = 256,
                           float scaleFactor = 1.0f);
    static MxSkin silver (int imageWidth = 256, int imageHeight = 256,
                          float scaleFactor = 1.0f);
};
}
