#include "MxGlassDisplay.h"

#include "MxMetalPlate.h"
#include "MxSkinManager.h"

namespace mx
{
MxGlassDisplay::MxGlassDisplay()
    : skin (MxSkin::current())
{
    MxSkinManager::getInstance().addChangeListener (this);
}

MxGlassDisplay::~MxGlassDisplay()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxGlassDisplay::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildBackground();
    repaint();
}

void MxGlassDisplay::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxGlassDisplay::setContentPainter (ContentPainter painter)
{
    contentPainter = std::move (painter);
    repaint();
}

juce::Rectangle<float> MxGlassDisplay::getContentBounds() const noexcept
{
    return getLocalBounds().toFloat().reduced (12.0f);
}

void MxGlassDisplay::paint (juce::Graphics& g)
{
    if (backgroundCache.isValid())
        g.drawImage (backgroundCache, getLocalBounds().toFloat());
    else
        drawBackground (g, getLocalBounds().toFloat());

    if (contentPainter)
    {
        const auto contentBounds = getContentBounds();
        juce::Graphics::ScopedSaveState saveState (g);
        g.reduceClipRegion (contentBounds.toNearestInt());
        contentPainter (g, contentBounds);
    }
}

void MxGlassDisplay::resized()
{
    rebuildBackground();
}

void MxGlassDisplay::drawBackground (juce::Graphics& g,
                                     juce::Rectangle<float> bounds) const
{
    if (bounds.isEmpty())
        return;

    drawMetalPlate (g, bounds, skin);

    const auto surfaceBounds = bounds.reduced (5.0f);
    if (surfaceBounds.isEmpty())
        return;

    juce::Path surface;
    surface.addRoundedRectangle (surfaceBounds, 7.0f);

    g.setColour (skin.grooveDark.withAlpha (skin.isSilver ? 0.94f : 0.7f));
    g.drawRoundedRectangle (surfaceBounds, 7.0f, 1.0f);

    g.setColour (skin.meterWell);
    g.fillPath (surface);
    g.setColour (skin.isSilver ? skin.grooveLight.withAlpha (0.50f)
                               : skin.rimLight.withAlpha (0.2f));
    g.drawRoundedRectangle (surfaceBounds.reduced (1.0f), 6.0f, 0.8f);

    juce::Graphics::ScopedSaveState saveState (g);
    g.reduceClipRegion (surface);

    const auto gridColour = skin.accentStart;
    constexpr float gridSpacing = 18.0f;
    for (int line = 1; line * gridSpacing < surfaceBounds.getWidth(); ++line)
    {
        const auto x = surfaceBounds.getX() + static_cast<float> (line) * gridSpacing;
        g.setColour (gridColour.withAlpha (line % 4 == 0 ? 0.12f : 0.055f));
        g.drawLine (x, surfaceBounds.getY(), x, surfaceBounds.getBottom(), 1.0f);
    }
    for (int line = 1; line * gridSpacing < surfaceBounds.getHeight(); ++line)
    {
        const auto y = surfaceBounds.getY() + static_cast<float> (line) * gridSpacing;
        g.setColour (gridColour.withAlpha (line % 4 == 0 ? 0.12f : 0.055f));
        g.drawLine (surfaceBounds.getX(), y, surfaceBounds.getRight(), y, 1.0f);
    }

    const auto reflectionHeight = surfaceBounds.getHeight() * 0.35f;
    juce::ColourGradient reflection (
        skin.rimLight.withAlpha (0.06f), surfaceBounds.getX(), surfaceBounds.getY(),
        skin.rimLight.withAlpha (0.0f), surfaceBounds.getX(),
        surfaceBounds.getY() + reflectionHeight, false);
    g.setGradientFill (reflection);
    g.fillRect (surfaceBounds.getX(), surfaceBounds.getY(),
                surfaceBounds.getWidth(), reflectionHeight);
}

void MxGlassDisplay::rebuildBackground()
{
    const auto bounds = getLocalBounds();
    if (bounds.isEmpty())
    {
        backgroundCache = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto pixelWidth = juce::jmax (1, juce::roundToInt (bounds.getWidth() * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (bounds.getHeight() * scale));
    backgroundCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
    juce::Graphics g (backgroundCache);
    g.addTransform (juce::AffineTransform::scale (scale));
    drawBackground (g, bounds.toFloat());
}
}
