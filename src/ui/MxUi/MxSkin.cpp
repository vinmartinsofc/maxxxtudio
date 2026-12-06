#include "MxSkin.h"

namespace
{
juce::Image softenSmallKnobFace (const juce::Image& image, float contrast)
{
    juce::Image softened (juce::Image::ARGB, image.getWidth(), image.getHeight(), true);
    for (int y = 0; y < image.getHeight(); ++y)
    {
        for (int x = 0; x < image.getWidth(); ++x)
        {
            const auto pixel = image.getPixelAt (x, y);
            const auto adjust = [contrast] (juce::uint8 channel)
            {
                constexpr float midpoint = 127.5f;
                return static_cast<juce::uint8> (juce::jlimit (
                    0, 255, juce::roundToInt (
                        midpoint + (static_cast<float> (channel) - midpoint) * contrast)));
            };
            softened.setPixelAt (x, y, juce::Colour::fromRGBA (
                adjust (pixel.getRed()), adjust (pixel.getGreen()),
                adjust (pixel.getBlue()), pixel.getAlpha()));
        }
    }

    return softened;
}

mx::MxSkin makeSilverSkin (int imageWidth, int imageHeight, float scaleFactor)
{
    mx::MxSkin skin;
    skin.ringTop = juce::Colour (0xffd7d9da);
    skin.ringBottom = juce::Colour (0xff777d81);
    skin.ringOuterTop = juce::Colour (0xff5a5e65);
    skin.ringOuterBottom = juce::Colour (0xff202227);
    skin.rimDark = juce::Colour (0xff555b5f);
    skin.rimLight = juce::Colour (0xfff4f5f5);
    skin.tickColour = juce::Colour (0xff33393d).withAlpha (0.72f);
    skin.indicatorColour = juce::Colour (0xff22272a);
    skin.trackDim = juce::Colour (0xff858b8e);
    skin.panelTop = juce::Colour (0xffd2d4d5);
    skin.panelBottom = juce::Colour (0xffa4a8aa);
    skin.panelBorder = juce::Colour (0xff777d80);
    skin.panelTint = juce::Colour (0xffecf4ff).withAlpha (0.42f);
    skin.panelGradientTop = juce::Colours::white.withAlpha (0.08f);
    skin.panelGradientBottom = juce::Colours::black.withAlpha (0.05f);
    skin.windowTextureTint = juce::Colours::black.withAlpha (0.30f);
    skin.textPrimary = juce::Colour (0xff272c2f);
    skin.textSecondary = juce::Colour (0xff464d51);
    skin.textureOpacity = 1.0f;

    skin.capImage = mx::MxAssets::getImage (
        mx::Asset::knobFaceSilver, imageWidth, imageHeight, scaleFactor);
    if (imageWidth == 40 && imageHeight == 40)
        skin.capImage = softenSmallKnobFace (skin.capImage, skin.smallKnobFaceContrast);
    skin.bezelImage = mx::MxAssets::getImage (
        mx::Asset::knobBezelSilver, imageWidth, imageHeight, scaleFactor);
    skin.panelTexture = mx::MxAssets::getOriginalImage (mx::Asset::panelSilver);
    skin.glassTexture = mx::MxAssets::getImage (
        mx::Asset::displayGlass, imageWidth, imageHeight, scaleFactor);

    skin.accentStart = juce::Colour (0xff39aeea);
    skin.accentEnd = juce::Colour (0xff176c9c);
    skin.accentGlow = juce::Colour (0xff55c5ff).withAlpha (0.56f);
    skin.meterWell = juce::Colour (0xff0e1217);
    skin.meterScale = juce::Colours::white.withAlpha (0.72f);
    skin.meterRed = juce::Colour (0xffd94a4a);
    skin.valueFieldBackground = juce::Colours::white.withAlpha (0.35f);
    skin.valueFieldBorderDark = juce::Colours::black.withAlpha (0.25f);
    skin.valueFieldBorderLight = juce::Colours::white.withAlpha (0.70f);
    skin.smallKnobFaceContrast = 0.78f;
    skin.shadowColour = juce::Colours::black.withAlpha (0.35f);
    return skin;
}
}

namespace mx
{
MxSkin MxSkin::current (int imageWidth, int imageHeight, float scaleFactor)
{
    return silver (imageWidth, imageHeight, scaleFactor);
}

MxSkin MxSkin::silver (int imageWidth, int imageHeight, float scaleFactor)
{
    return makeSilverSkin (imageWidth, imageHeight, scaleFactor);
}
}
