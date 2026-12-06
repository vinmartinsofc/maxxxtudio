#include "MxMetalPlate.h"

namespace mx
{
void drawMetalPlate (juce::Graphics& g, juce::Rectangle<float> bounds,
                     const MxSkin& skin)
{
    drawMetalPlate (g, bounds, skin, skin.panelTexture);
}

void drawMetalPlate (juce::Graphics& g, juce::Rectangle<float> bounds,
                     const MxSkin& skin, const juce::Image& texture)
{
    drawMetalPlate (g, bounds, skin, texture, {});
}

void drawMetalPlate (juce::Graphics& g, juce::Rectangle<float> bounds,
                     const MxSkin& skin, const juce::Image& texture,
                     juce::Point<int> textureAnchor)
{
    const auto surfaceBounds = bounds.reduced (4.0f);
    if (surfaceBounds.isEmpty())
        return;

    constexpr float cornerRadius = 8.0f;
    juce::Path surface;
    surface.addRoundedRectangle (surfaceBounds, cornerRadius);

    juce::DropShadow (skin.shadowColour, 8, { 0, 2 }).drawForPath (g, surface);

    g.setGradientFill (juce::ColourGradient (
        skin.panelGradientTop, surfaceBounds.getX(), surfaceBounds.getY(),
        skin.panelGradientBottom, surfaceBounds.getX(), surfaceBounds.getBottom(), false));
    g.fillPath (surface);

    if (texture.isValid())
    {
        juce::Graphics::ScopedSaveState saveState (g);
        g.reduceClipRegion (surface);
        g.setTiledImageFill (texture, textureAnchor.x, textureAnchor.y,
                             skin.textureOpacity);
        g.fillRect (surfaceBounds);
    }

    if (skin.panelTint.getAlpha() > 0)
    {
        juce::Graphics::ScopedSaveState saveState (g);
        g.reduceClipRegion (surface);
        g.setColour (skin.panelTint);
        g.fillPath (surface);
    }

    const juce::ColourGradient cornerGlow (
        skin.plateCornerGlow, surfaceBounds.getX(), surfaceBounds.getY(),
        juce::Colours::transparentBlack,
        surfaceBounds.getX() + surfaceBounds.getWidth() * 0.55f,
        surfaceBounds.getY() + surfaceBounds.getHeight() * 0.55f, true);
    g.setGradientFill (cornerGlow);
    g.fillPath (surface);

    g.setColour (skin.plateTopHighlight);
    g.drawLine (surfaceBounds.getX() + cornerRadius, surfaceBounds.getY() + 0.5f,
                surfaceBounds.getRight() - cornerRadius, surfaceBounds.getY() + 0.5f, 1.0f);
    g.setColour (skin.plateBottomShadow);
    g.drawLine (surfaceBounds.getX() + cornerRadius, surfaceBounds.getBottom() - 0.5f,
                surfaceBounds.getRight() - cornerRadius, surfaceBounds.getBottom() - 0.5f, 1.0f);
    g.setColour (skin.panelBorder);
    g.strokePath (surface, juce::PathStrokeType (1.0f));
}

void drawMetalPlate (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    drawMetalPlate (g, bounds, MxSkin::current());
}
}
