#include "MxMetalPlate.h"

#include <array>

namespace mx
{
void drawNineSliceImage (juce::Graphics& graphics, const juce::Image& image,
                         juce::Rectangle<float> destination,
                         float sourceLogicalWidth, float sourceLogicalHeight,
                         MxNineSliceInsets insets)
{
    if (! image.isValid() || destination.isEmpty()
        || sourceLogicalWidth <= 0.0f || sourceLogicalHeight <= 0.0f)
        return;

    const auto sourceScaleX = static_cast<float> (image.getWidth())
                            / sourceLogicalWidth;
    const auto sourceScaleY = static_cast<float> (image.getHeight())
                            / sourceLogicalHeight;
    const auto destinationInsetX = juce::jmin (
        insets.left + insets.right > 0.0f
            ? destination.getWidth() * insets.left / (insets.left + insets.right)
            : 0.0f,
        insets.left);
    const auto destinationInsetRight = juce::jmin (
        insets.right, destination.getWidth() - destinationInsetX);
    const auto destinationInsetY = juce::jmin (
        insets.top + insets.bottom > 0.0f
            ? destination.getHeight() * insets.top / (insets.top + insets.bottom)
            : 0.0f,
        insets.top);
    const auto destinationInsetBottom = juce::jmin (
        insets.bottom, destination.getHeight() - destinationInsetY);

    const std::array<float, 4> sourceX {
        0.0f, insets.left * sourceScaleX,
        static_cast<float> (image.getWidth()) - insets.right * sourceScaleX,
        static_cast<float> (image.getWidth())
    };
    const std::array<float, 4> sourceY {
        0.0f, insets.top * sourceScaleY,
        static_cast<float> (image.getHeight()) - insets.bottom * sourceScaleY,
        static_cast<float> (image.getHeight())
    };
    const std::array<float, 4> destinationX {
        destination.getX(), destination.getX() + destinationInsetX,
        destination.getRight() - destinationInsetRight, destination.getRight()
    };
    const std::array<float, 4> destinationY {
        destination.getY(), destination.getY() + destinationInsetY,
        destination.getBottom() - destinationInsetBottom, destination.getBottom()
    };

    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
        {
            const auto source = juce::Rectangle<float> (
                sourceX[static_cast<std::size_t> (column)],
                sourceY[static_cast<std::size_t> (row)],
                sourceX[static_cast<std::size_t> (column + 1)]
                    - sourceX[static_cast<std::size_t> (column)],
                sourceY[static_cast<std::size_t> (row + 1)]
                    - sourceY[static_cast<std::size_t> (row)]);
            const auto target = juce::Rectangle<float> (
                destinationX[static_cast<std::size_t> (column)],
                destinationY[static_cast<std::size_t> (row)],
                destinationX[static_cast<std::size_t> (column + 1)]
                    - destinationX[static_cast<std::size_t> (column)],
                destinationY[static_cast<std::size_t> (row + 1)]
                    - destinationY[static_cast<std::size_t> (row)]);
            if (source.isEmpty() || target.isEmpty())
                continue;

            const auto sourcePixels = source.toNearestInt();
            const auto targetPixels = target.toNearestInt();
            graphics.drawImage (
                image, targetPixels.getX(), targetPixels.getY(),
                targetPixels.getWidth(), targetPixels.getHeight(),
                sourcePixels.getX(), sourcePixels.getY(),
                sourcePixels.getWidth(), sourcePixels.getHeight());
        }
}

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
    drawMetalPlate (g, bounds, skin, texture, textureAnchor, false, false);
}

void drawMetalPlate (juce::Graphics& g, juce::Rectangle<float> bounds,
                     const MxSkin& skin, const juce::Image& texture,
                     juce::Point<int> textureAnchor, bool inset, bool drawScrews)
{
    const auto surfaceBounds = bounds.reduced (4.0f);
    if (surfaceBounds.isEmpty())
        return;

    constexpr float cornerRadius = 8.0f;
    juce::Path surface;
    surface.addRoundedRectangle (surfaceBounds, cornerRadius);

    if (! (skin.isSilver && inset))
        juce::DropShadow (skin.shadowColour, 8, { 0, 2 }).drawForPath (g, surface);

    const auto gradientTop = inset ? skin.sectionGradientTop : skin.panelGradientTop;
    const auto gradientBottom = inset ? skin.sectionGradientBottom : skin.panelGradientBottom;
    g.setGradientFill (juce::ColourGradient (
        gradientTop, surfaceBounds.getX(), surfaceBounds.getY(),
        gradientBottom, surfaceBounds.getX(), surfaceBounds.getBottom(), false));
    g.fillPath (surface);

    if (texture.isValid())
    {
        juce::Graphics::ScopedSaveState saveState (g);
        g.reduceClipRegion (surface);
        const auto textureOpacity = skin.isLava
            ? juce::jlimit (0.15f, 0.25f, skin.textureOpacity)
            : skin.textureOpacity;
        g.setTiledImageFill (texture, textureAnchor.x, textureAnchor.y,
                             textureOpacity);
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

    const auto topLeftBevel = skin.isSilver && inset
        ? skin.grooveDark.withAlpha (0.75f) : skin.plateTopHighlight;
    const auto bottomRightBevel = skin.isSilver && inset
        ? skin.grooveLight : skin.plateBottomShadow;
    g.setColour (topLeftBevel);
    g.drawLine (surfaceBounds.getX() + cornerRadius, surfaceBounds.getY() + 0.5f,
                surfaceBounds.getRight() - cornerRadius, surfaceBounds.getY() + 0.5f, 1.0f);
    g.drawLine (surfaceBounds.getX() + 0.5f, surfaceBounds.getY() + cornerRadius,
                surfaceBounds.getX() + 0.5f, surfaceBounds.getBottom() - cornerRadius, 1.0f);
    g.setColour (bottomRightBevel);
    g.drawLine (surfaceBounds.getX() + cornerRadius, surfaceBounds.getBottom() - 0.5f,
                surfaceBounds.getRight() - cornerRadius, surfaceBounds.getBottom() - 0.5f, 1.0f);
    g.drawLine (surfaceBounds.getRight() - 0.5f, surfaceBounds.getY() + cornerRadius,
                surfaceBounds.getRight() - 0.5f, surfaceBounds.getBottom() - cornerRadius, 1.0f);
    g.setColour (skin.panelBorder);
    g.strokePath (surface, juce::PathStrokeType (1.0f));

    if (skin.isSilver)
    {
        juce::Path darkGroove;
        darkGroove.addRoundedRectangle (surfaceBounds.reduced (1.0f), cornerRadius - 1.0f);
        g.setColour (skin.grooveDark.withAlpha (inset ? 0.72f : 0.52f));
        g.strokePath (darkGroove, juce::PathStrokeType (1.0f));
        g.setColour (skin.grooveLight.withAlpha (inset ? 0.72f : 0.55f));
        g.drawRoundedRectangle (surfaceBounds.reduced (2.0f), cornerRadius - 2.0f, 1.0f);

        if (drawScrews && skin.showScrews)
        {
            const auto drawScrew = [&] (float x, float y)
            {
                const juce::Rectangle<float> screw (x - 4.0f, y - 4.0f, 8.0f, 8.0f);
                g.setColour (skin.grooveDark.withAlpha (0.82f));
                g.fillEllipse (screw);
                g.setGradientFill (juce::ColourGradient (
                    skin.screwHead.brighter (0.16f), screw.getCentreX(), screw.getY(),
                    skin.screwHead.darker (0.12f), screw.getCentreX(), screw.getBottom(),
                    false));
                g.fillEllipse (screw.reduced (1.0f));
                g.setColour (skin.screwSlot);
                g.drawLine (screw.getCentreX() - 2.0f, screw.getCentreY() + 1.0f,
                            screw.getCentreX() + 2.0f, screw.getCentreY() - 1.0f, 1.0f);
                g.setColour (skin.grooveLight.withAlpha (0.8f));
                g.drawEllipse (screw.reduced (0.5f), 0.6f);
            };
            const auto screwInset = 12.0f;
            const auto left = surfaceBounds.getX() + screwInset;
            const auto right = surfaceBounds.getRight() - screwInset;
            const auto top = surfaceBounds.getY() + screwInset;
            const auto bottom = surfaceBounds.getBottom() - screwInset;
            drawScrew (left, top);
            drawScrew (right, top);
            drawScrew (left, bottom);
            drawScrew (right, bottom);
        }
    }
}

void drawMetalPlate (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    drawMetalPlate (g, bounds, MxSkin::current());
}
}
