#include "MxSkin.h"

#include "Theme.h"

namespace mx
{
MxSkin MxSkin::current (int imageWidth, int imageHeight, float scaleFactor)
{
    MxSkin skin;
    skin.ringTop = juce::Colour (0xff45484d);
    skin.ringBottom = juce::Colour (0xff17191d);
    skin.ringOuterTop = juce::Colour (0xff24262b);
    skin.ringOuterBottom = juce::Colour (0xff08090b);
    skin.rimDark = juce::Colour (0xff070809);
    skin.rimLight = juce::Colour (0xff888b91).withAlpha (0.72f);
    skin.tickColour = juce::Colour (0xffd1d3d7).withAlpha (0.8f);
    skin.indicatorColour = juce::Colour (0xffffb36b);
    skin.trackDim = juce::Colour (0xff3a1d18);
    skin.panelTop = juce::Colour (0xff15171a);
    skin.panelBottom = skin.panelTop;
    skin.panelBorder = juce::Colour (0xff2a2d33);
    skin.panelTint = juce::Colours::transparentBlack;
    skin.plateTopHighlight = juce::Colours::white.withAlpha (0.12f);
    skin.plateBottomShadow = juce::Colours::black.withAlpha (0.50f);
    skin.plateCornerGlow = juce::Colours::white.withAlpha (0.04f);
    skin.windowBackground = juce::Colour (0xff0a0b0d);
    skin.windowTextureTint = juce::Colours::white.withAlpha (0.05f);
    skin.actionBorderTop = juce::Colour (0xffb8bcc2).withAlpha (0.70f);
    skin.actionBorderBottom = juce::Colour (0xffb8bcc2).withAlpha (0.25f);
    skin.textPrimary = juce::Colour (0xfff0f0f2);
    skin.textSecondary = juce::Colour (0xffa1a4aa);
    skin.textureOpacity = 0.30f;
    skin.capImage = MxAssets::getImage (
        Asset::knobFaceBright, imageWidth, imageHeight, scaleFactor);
    skin.capRimTop = juce::Colours::white.withAlpha (0.55f);
    skin.capRimBottom = juce::Colours::white.withAlpha (0.08f);
    skin.buttonFaceImage = MxAssets::getOriginalImage (Asset::buttonFaceDark);
    skin.ledOffImage = MxAssets::getImage (Asset::ledOffDark, 16, 16, scaleFactor);
    skin.ledOnImage = MxAssets::getImage (Asset::ledOnDark, 16, 16, scaleFactor);
    skin.panelTexture = MxAssets::getOriginalImage (Asset::panelDark);
    skin.panelGradientTop = juce::Colour (0xff17191c);
    skin.panelGradientBottom = juce::Colour (0xff121316);

    const auto accent = theme::ThemeColors::accent_mxui;
    skin.accentStart = accent;
    skin.accentEnd = juce::Colour (0xffe0482a);
    skin.accentGlow = accent.withAlpha (0.82f);
    skin.meterWell = juce::Colour (0xff0e1013);
    skin.meterScale = juce::Colours::white.withAlpha (0.72f);
    skin.meterRed = juce::Colour (0xffd94a4a);
    skin.meterSegmentOff = juce::Colour (0xff1f2024);
    skin.valueFieldBackground = juce::Colours::black.withAlpha (0.28f);
    skin.valueFieldBorderDark = juce::Colours::black.withAlpha (0.42f);
    skin.valueFieldBorderLight = juce::Colours::white.withAlpha (0.16f);
    skin.shadowColour = juce::Colours::black.withAlpha (0.35f);
    return skin;
}
}
