#pragma once

#include "MxAssets.h"
#include <juce_graphics/juce_graphics.h>
#include <array>

namespace mx
{
struct MxSkin
{
    inline static const std::array<juce::Colour, 8> eqBandColors {{
        juce::Colour (0xfff4515e), juce::Colour (0xffff9a43),
        juce::Colour (0xffffd84a), juce::Colour (0xff52dd83),
        juce::Colour (0xff45d9d0), juce::Colour (0xff5b9cff),
        juce::Colour (0xffad7dff), juce::Colour (0xffff71bd)
    }};
    inline static const juce::Colour lavaEmber { 0xffb3200f };
    inline static const juce::Colour lavaOrange { 0xffff6a1a };
    inline static const juce::Colour lavaAmber { 0xffffc24a };
    inline static const juce::Colour lavaCore { 0xffffe2a8 };
    inline static const juce::Colour lavaClip { 0xffff3b1f };
    inline static const juce::Colour lavaTrack { 0xff2a1612 };
    inline static const juce::Colour lavaGlow = lavaOrange.withAlpha (0.55f);
    inline static constexpr float lavaKnobCapDiameterRatio = 0.72f;
    inline static constexpr float lavaArcTrackThickness = 1.0f;
    inline static constexpr std::array<float, 3> lavaArcGlowWidthIncrease { 8.0f, 5.0f, 2.0f };
    inline static constexpr std::array<float, 3> lavaArcGlowAlpha { 0.08f, 0.15f, 0.28f };

    juce::Image capImage;
    juce::Image bezelImage;
    juce::Image lavaKnobBackplateImage;
    juce::Image lavaMeterFillImage;
    juce::Image lavaMeterWellImage;
    juce::Image lavaMeterScaleImage;
    juce::Image lavaDisplayScreenFrameImage;
    juce::Image lavaPanelCardImage;
    juce::Image lavaHeaderBarImage;
    juce::Image lavaDropdownNormalImage;
    juce::Image lavaDropdownHoverImage;
    juce::Image lavaPushButtonNormalImage;
    juce::Image lavaPushButtonHoverImage;
    juce::Image lavaPushButtonActiveImage;
    juce::Image lavaPushButtonDisabledImage;
    juce::Image lavaToggleOffImage;
    juce::Image lavaToggleOnImage;
    juce::Image lavaModePillInactiveImage;
    juce::Image lavaModePillActiveImage;
    juce::Image lavaTabBarBackgroundImage;
    juce::Image lavaTabInactiveImage;
    juce::Image lavaTabHoverImage;
    juce::Image lavaTabActiveImage;
    juce::Image lavaTabDisabledImage;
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
    juce::Colour accent;
    juce::Colour accentStart;
    juce::Colour accentEnd;
    juce::Colour accentGlow;
    juce::Colour accentGradientStart;
    juce::Colour accentGradientEnd;
    juce::Colour accentActive;
    juce::Colour lavaEmberToken;
    juce::Colour lavaOrangeToken;
    juce::Colour lavaAmberToken;
    juce::Colour lavaCoreToken;
    juce::Colour lavaClipToken;
    juce::Colour lavaTrackToken;
    juce::Colour lavaGlowToken;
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
    bool isLava = false;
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

constexpr float lavaArcThicknessForDiameter (float diameter) noexcept
{
    return diameter * MxSkin::lavaKnobCapDiameterRatio * 0.09f;
}

constexpr float lavaKnobCapRadius (float diameter) noexcept
{
    return diameter * MxSkin::lavaKnobCapDiameterRatio * 0.5f;
}

constexpr float lavaKnobOuterRadius (float diameter) noexcept
{
    return diameter * 0.5f - 0.5f;
}

constexpr float lavaKnobArcRadius (float diameter) noexcept
{
    return (lavaKnobCapRadius (diameter) + lavaKnobOuterRadius (diameter)) * 0.5f;
}

constexpr float lavaArcGlowStrokeWidth (float diameter, std::size_t layer) noexcept
{
    if (layer >= MxSkin::lavaArcGlowWidthIncrease.size())
        return lavaArcThicknessForDiameter (diameter);

    const auto thickness = lavaArcThicknessForDiameter (diameter);
    const auto maxWidth = 2.0f * (lavaKnobOuterRadius (diameter)
                                  - lavaKnobArcRadius (diameter));
    const auto requestedIncrease = MxSkin::lavaArcGlowWidthIncrease[0]
                                 * (diameter / 72.0f);
    const auto availableIncrease = maxWidth - thickness;
    const auto scale = availableIncrease < requestedIncrease
        ? availableIncrease / requestedIncrease : 1.0f;
    return thickness + MxSkin::lavaArcGlowWidthIncrease[layer]
                     * (diameter / 72.0f) * scale;
}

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
