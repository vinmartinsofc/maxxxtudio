#include "MxGlassDisplay.h"

#include "MxMetalPlate.h"
#include "MxSkinManager.h"

namespace mx
{
namespace
{
juce::Path makeCurvePath (juce::Rectangle<float> bounds,
                          const std::vector<float>& samples, float amplitude = 1.0f)
{
    juce::Path curve;
    if (bounds.isEmpty() || samples.empty())
        return curve;

    const auto sampleCount = static_cast<float> (samples.size() - 1);
    for (std::size_t index = 0; index < samples.size(); ++index)
    {
        const auto proportion = samples.size() > 1
            ? static_cast<float> (index) / sampleCount : 0.5f;
        const auto value = juce::jlimit (0.0f, 1.0f, samples[index]);
        const auto point = juce::Point<float> (
            bounds.getX() + proportion * bounds.getWidth(),
            bounds.getBottom() - value * bounds.getHeight() * amplitude);
        if (index == 0)
            curve.startNewSubPath (point);
        else
            curve.lineTo (point);
    }

    return curve;
}

juce::Path makeSpectrumFillPath (juce::Rectangle<float> bounds,
                                 const std::vector<float>& samples, float amplitude)
{
    auto area = makeCurvePath (bounds, samples, amplitude);
    if (area.isEmpty())
        return area;

    area.lineTo (bounds.getRight(), bounds.getBottom());
    area.lineTo (bounds.getX(), bounds.getBottom());
    area.closeSubPath();
    return area;
}

void addSubtleNoise (juce::Image& image, float scale)
{
    const auto inset = juce::roundToInt (5.0f * scale);
    const auto right = image.getWidth() - inset;
    const auto bottom = image.getHeight() - inset;
    juce::Random random (0x4c415641 + image.getWidth() * 31 + image.getHeight());
    juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readWrite);

    for (int y = inset; y < bottom; ++y)
        for (int x = inset; x < right; ++x)
        {
            const auto pixel = pixels.getPixelColour (x, y);
            if (pixel.getAlpha() == 0)
                continue;

            const auto offset = random.nextInt (3) - 1;
            pixels.setPixelColour (x, y, juce::Colour::fromRGBA (
                static_cast<juce::uint8> (juce::jlimit (0, 255, pixel.getRed() + offset)),
                static_cast<juce::uint8> (juce::jlimit (0, 255, pixel.getGreen() + offset)),
                static_cast<juce::uint8> (juce::jlimit (0, 255, pixel.getBlue() + offset)),
                pixel.getAlpha()));
        }
}
}

void drawLavaCurve (juce::Graphics& graphics, juce::Rectangle<float> bounds,
                    const std::vector<float>& samples, const MxSkin& skin,
                    float strokeWidth, float opacity)
{
    const auto curve = makeCurvePath (bounds, samples);
    if (curve.isEmpty())
        return;

    graphics.setColour (skin.lavaGlowToken.withAlpha (0.13f * opacity));
    graphics.strokePath (curve, juce::PathStrokeType (
        strokeWidth + 6.0f, juce::PathStrokeType::curved,
        juce::PathStrokeType::rounded));
    graphics.setColour (skin.lavaGlowToken.withAlpha (0.26f * opacity));
    graphics.strokePath (curve, juce::PathStrokeType (
        strokeWidth + 2.5f, juce::PathStrokeType::curved,
        juce::PathStrokeType::rounded));

    const auto start = curve.getPointAlongPath (0.0f);
    const auto end = curve.getPointAlongPath (curve.getLength());
    juce::ColourGradient heat (
        skin.lavaEmberToken.withAlpha (skin.lavaEmberToken.getFloatAlpha() * opacity),
        start.x, start.y,
        skin.lavaAmberToken.withAlpha (skin.lavaAmberToken.getFloatAlpha() * opacity),
        end.x, end.y, false);
    heat.addColour (
        0.52, skin.lavaOrangeToken.withAlpha (
            skin.lavaOrangeToken.getFloatAlpha() * opacity));
    graphics.setGradientFill (heat);
    graphics.strokePath (curve, juce::PathStrokeType (
        strokeWidth, juce::PathStrokeType::curved,
        juce::PathStrokeType::rounded));
    graphics.setColour (skin.lavaCoreToken.withAlpha (0.78f * opacity));
    graphics.strokePath (curve, juce::PathStrokeType (
        juce::jmax (0.65f, strokeWidth * 0.32f),
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void drawLavaSpectrum (juce::Graphics& graphics, juce::Rectangle<float> bounds,
                       const std::vector<float>& samples, const MxSkin& skin)
{
    if (bounds.isEmpty() || samples.empty())
        return;

    const auto backLayerBounds = bounds.translated (0.0f, 2.0f);
    const auto backLayer = makeSpectrumFillPath (backLayerBounds, samples, 1.0f);
    juce::ColourGradient depthFill (
        skin.lavaOrangeToken.withAlpha (0.16f), bounds.getCentreX(), bounds.getY(),
        juce::Colours::transparentBlack, bounds.getCentreX(), bounds.getBottom(), false);
    graphics.setGradientFill (depthFill);
    graphics.fillPath (backLayer);

    const auto area = makeSpectrumFillPath (bounds, samples, 1.0f);
    juce::ColourGradient fill (
        skin.lavaOrangeToken.withAlpha (0.33f), bounds.getCentreX(), bounds.getY(),
        juce::Colours::transparentBlack, bounds.getCentreX(), bounds.getBottom(), false);
    fill.addColour (0.52, skin.lavaOrangeToken.withAlpha (0.19f));
    graphics.setGradientFill (fill);
    graphics.fillPath (area);

    drawLavaCurve (graphics, bounds, samples, skin, 1.8f);
}

void drawLavaCurveDisplay (
    juce::Graphics& graphics, juce::Rectangle<float> bounds,
    const std::vector<float>& samples, const MxSkin& skin,
    std::optional<juce::Point<float>> marker, float opacity)
{
    if (bounds.isEmpty() || samples.empty())
        return;

    juce::Graphics::ScopedSaveState saveState (graphics);
    graphics.reduceClipRegion (bounds.toNearestInt());

    for (int step = 1; step < 4; ++step)
    {
        const auto y = bounds.getY()
                     + bounds.getHeight() * static_cast<float> (step) / 4.0f;
        graphics.setColour (skin.textSecondary.withAlpha (0.10f * opacity));
        graphics.drawHorizontalLine (juce::roundToInt (y),
                                     bounds.getX(), bounds.getRight());
    }
    for (int step = 1; step < 8; ++step)
    {
        const auto x = bounds.getX()
                     + bounds.getWidth() * static_cast<float> (step) / 8.0f;
        graphics.setColour (skin.textSecondary.withAlpha (0.07f * opacity));
        graphics.drawVerticalLine (juce::roundToInt (x),
                                   bounds.getY(), bounds.getBottom());
    }

    const auto backLayer = makeSpectrumFillPath (
        bounds.translated (0.0f, 2.0f), samples, 1.0f);
    juce::ColourGradient depthFill (
        skin.lavaEmberToken.withAlpha (0.14f * opacity),
        bounds.getCentreX(), bounds.getY(),
        juce::Colours::transparentBlack,
        bounds.getCentreX(), bounds.getBottom(), false);
    graphics.setGradientFill (depthFill);
    graphics.fillPath (backLayer);

    const auto area = makeSpectrumFillPath (bounds, samples, 1.0f);
    juce::ColourGradient fill (
        skin.lavaOrangeToken.withAlpha (0.25f * opacity),
        bounds.getCentreX(), bounds.getY(),
        juce::Colours::transparentBlack,
        bounds.getCentreX(), bounds.getBottom(), false);
    fill.addColour (0.52, skin.lavaEmberToken.withAlpha (0.12f * opacity));
    graphics.setGradientFill (fill);
    graphics.fillPath (area);
    drawLavaCurve (graphics, bounds, samples, skin, 1.8f, opacity);
    if (! marker || ! bounds.contains (*marker))
        return;

    graphics.setColour (skin.lavaGlowToken.withAlpha (0.16f * opacity));
    graphics.fillEllipse (juce::Rectangle<float> (*marker, *marker).expanded (9.0f));
    graphics.setColour (skin.lavaOrangeToken.withAlpha (0.30f * opacity));
    graphics.fillEllipse (juce::Rectangle<float> (*marker, *marker).expanded (5.0f));
    graphics.setColour (skin.lavaCoreToken.withAlpha (opacity));
    graphics.fillEllipse (juce::Rectangle<float> (*marker, *marker).expanded (2.0f));
}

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
    rebuildBackground (true);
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
    rebuildBackground();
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

void MxGlassDisplay::mouseDown (const juce::MouseEvent& event)
{
    if (onMouseDown)
        onMouseDown (event);
}

void MxGlassDisplay::mouseDrag (const juce::MouseEvent& event)
{
    if (onMouseDrag)
        onMouseDrag (event);
}

void MxGlassDisplay::mouseUp (const juce::MouseEvent& event)
{
    if (onMouseUp)
        onMouseUp (event);
}

void MxGlassDisplay::mouseWheelMove (const juce::MouseEvent& event,
                                     const juce::MouseWheelDetails& wheel)
{
    if (onMouseWheelMove)
        onMouseWheelMove (event, wheel);
}

void MxGlassDisplay::drawBackground (juce::Graphics& g,
                                     juce::Rectangle<float> bounds) const
{
    if (bounds.isEmpty())
        return;

    if (skin.isLava && skin.lavaDisplayScreenFrameImage.isValid())
    {
        drawNineSliceImage (
            g, skin.lavaDisplayScreenFrameImage, bounds,
            340.0f, 180.0f, { 12.0f, 12.0f, 12.0f, 12.0f });
        const auto surfaceBounds = bounds.reduced (12.0f);
        juce::Path surface;
        surface.addRoundedRectangle (surfaceBounds, 5.0f);
        juce::Graphics::ScopedSaveState saveState (g);
        g.reduceClipRegion (surface);

        constexpr float gridSpacing = 40.0f;
        g.setColour (skin.textPrimary.withAlpha (0.05f));
        for (int line = 1; line * gridSpacing < surfaceBounds.getWidth(); ++line)
        {
            const auto x = surfaceBounds.getX() + static_cast<float> (line) * gridSpacing;
            g.drawVerticalLine (juce::roundToInt (x),
                                surfaceBounds.getY(), surfaceBounds.getBottom());
        }
        for (int line = 1; line * gridSpacing < surfaceBounds.getHeight(); ++line)
        {
            const auto y = surfaceBounds.getY() + static_cast<float> (line) * gridSpacing;
            g.drawHorizontalLine (juce::roundToInt (y),
                                  surfaceBounds.getX(), surfaceBounds.getRight());
        }
        return;
    }

    if (skin.isLava)
        drawMetalPlate (g, bounds, skin, juce::Image());
    else
        drawMetalPlate (g, bounds, skin);

    const auto surfaceBounds = bounds.reduced (5.0f);
    if (surfaceBounds.isEmpty())
        return;

    juce::Path surface;
    surface.addRoundedRectangle (surfaceBounds, 7.0f);

    g.setColour (skin.grooveDark.withAlpha (skin.isSilver ? 0.94f : 0.7f));
    g.drawRoundedRectangle (surfaceBounds, 7.0f, 1.0f);

    if (skin.isLava)
    {
        g.setGradientFill (juce::ColourGradient (
            skin.meterWell.brighter (0.035f), surfaceBounds.getX(), surfaceBounds.getY(),
            skin.meterWell.darker (0.035f), surfaceBounds.getX(),
            surfaceBounds.getBottom(), false));
        g.fillPath (surface);
    }
    else
    {
        g.setColour (skin.meterWell);
        g.fillPath (surface);
    }
    g.setColour (skin.isSilver ? skin.grooveLight.withAlpha (0.50f)
                   : skin.isLava ? skin.lavaEmberToken.withAlpha (0.22f)
                                 : skin.rimLight.withAlpha (0.2f));
    g.drawRoundedRectangle (surfaceBounds.reduced (1.0f), 6.0f, 0.8f);

    juce::Graphics::ScopedSaveState saveState (g);
    g.reduceClipRegion (surface);

    const auto gridColour = skin.isLava ? juce::Colour (0x0dffffff)
                                        : skin.accentStart;
    const auto gridSpacing = skin.isLava ? 40.0f : 18.0f;
    for (int line = 1; line * gridSpacing < surfaceBounds.getWidth(); ++line)
    {
        const auto x = surfaceBounds.getX() + static_cast<float> (line) * gridSpacing;
        const auto alpha = skin.isLava ? 1.0f
            : line % 4 == 0 ? 0.12f : 0.055f;
        g.setColour (skin.isLava ? gridColour : gridColour.withAlpha (alpha));
        g.drawLine (x, surfaceBounds.getY(), x, surfaceBounds.getBottom(), 1.0f);
    }
    for (int line = 1; line * gridSpacing < surfaceBounds.getHeight(); ++line)
    {
        const auto y = surfaceBounds.getY() + static_cast<float> (line) * gridSpacing;
        const auto alpha = skin.isLava ? 1.0f
            : line % 4 == 0 ? 0.12f : 0.055f;
        g.setColour (skin.isLava ? gridColour : gridColour.withAlpha (alpha));
        g.drawLine (surfaceBounds.getX(), y, surfaceBounds.getRight(), y, 1.0f);
    }

    if (! skin.isLava)
    {
        const auto reflectionHeight = surfaceBounds.getHeight() * 0.35f;
        juce::ColourGradient reflection (
            skin.rimLight.withAlpha (0.06f), surfaceBounds.getX(), surfaceBounds.getY(),
            skin.rimLight.withAlpha (0.0f), surfaceBounds.getX(),
            surfaceBounds.getY() + reflectionHeight, false);
        g.setGradientFill (reflection);
        g.fillRect (surfaceBounds.getX(), surfaceBounds.getY(),
                    surfaceBounds.getWidth(), reflectionHeight);
    }
}

void MxGlassDisplay::rebuildBackground (bool force)
{
    const auto bounds = getLocalBounds();
    if (bounds.isEmpty())
    {
        backgroundCache = {};
        backgroundCacheKeyValid = false;
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    if (! force && backgroundCache.isValid() && backgroundCacheKeyValid
        && cachedWidth == bounds.getWidth()
        && cachedHeight == bounds.getHeight()
        && cachedScaleFactor == scale)
        return;

    const auto pixelWidth = juce::jmax (1, juce::roundToInt (bounds.getWidth() * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (bounds.getHeight() * scale));
    backgroundCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
    {
        juce::Graphics g (backgroundCache);
        g.addTransform (juce::AffineTransform::scale (scale));
        drawBackground (g, bounds.toFloat());
    }
    if (skin.isLava)
        addSubtleNoise (backgroundCache, scale);

    cachedWidth = bounds.getWidth();
    cachedHeight = bounds.getHeight();
    cachedScaleFactor = scale;
    backgroundCacheKeyValid = true;
}
}
