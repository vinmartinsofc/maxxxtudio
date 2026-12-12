#include "MxDynamicRangeMeter.h"

#include "Fonts.h"
#include "MxSkinManager.h"
#include "MxTheme.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace mx
{
MxDynamicRangeMeter::MxDynamicRangeMeter()
    : skin (MxSkin::current())
{
    setInterceptsMouseClicks (false, false);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxDynamicRangeMeter::~MxDynamicRangeMeter()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxDynamicRangeMeter::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    staticLayerDirty = true;
    rebuildStaticLayer();
    repaint();
}

void MxDynamicRangeMeter::setValues (float newLeftDb, float newRightDb)
{
    leftDb = std::isfinite (newLeftDb) ? juce::jlimit (0.0f, 12.0f, newLeftDb) : 0.0f;
    rightDb = std::isfinite (newRightDb) ? juce::jlimit (0.0f, 12.0f, newRightDb) : 0.0f;
    repaint();
}

void MxDynamicRangeMeter::resized()
{
    staticLayerDirty = true;
    rebuildStaticLayer();
}

void MxDynamicRangeMeter::rebuildStaticLayer()
{
    const auto width = getWidth();
    const auto height = getHeight();
    if (width <= 0 || height <= 0)
    {
        staticLayer = {};
        cachedWidth = cachedHeight = 0;
        cachedScaleFactor = 0.0f;
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    if (! staticLayerDirty && staticLayer.isValid() && cachedWidth == width
        && cachedHeight == height && cachedScaleFactor == scale)
        return;

    const auto pixelWidth = juce::jmax (1, juce::roundToInt (width * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (height * scale));
    staticLayer = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
    juce::Graphics graphics (staticLayer);
    graphics.addTransform (juce::AffineTransform::scale (scale));
    drawStaticLayer (graphics);
    cachedWidth = width;
    cachedHeight = height;
    cachedScaleFactor = scale;
    staticLayerDirty = false;
}

void MxDynamicRangeMeter::drawStaticLayer (juce::Graphics& graphics)
{
    const auto left = barBounds (false);
    const auto right = barBounds (true);
    if (left.isEmpty() || right.isEmpty())
        return;

    for (const auto bounds : { left, right })
    {
        graphics.setColour (skin.rimDark);
        graphics.fillRoundedRectangle (bounds, 3.0f);
        graphics.setColour (skin.meterWell);
        graphics.fillRoundedRectangle (bounds.reduced (1.0f), 2.0f);
    }

    const auto top = left.getY();
    const auto bottom = left.getBottom();
    graphics.setFont (Fonts::label (9.0f));
    for (int tick = 0; tick <= 2; ++tick)
    {
        const auto proportion = static_cast<float> (tick) / 2.0f;
        const auto y = top + (bottom - top) * proportion;
        graphics.setColour (skin.meterScale.withAlpha (0.40f));
        graphics.drawHorizontalLine (juce::roundToInt (y), left.getX() - 3.0f,
                                     right.getRight() + 3.0f);
        graphics.setColour (skin.textSecondary);
        graphics.drawText (juce::String (12 - tick * 6),
                           0, juce::roundToInt (y) - 5, 20, 10,
                           juce::Justification::centredRight);
    }

    graphics.setColour (skin.textSecondary);
    graphics.setFont (Fonts::label (10.0f));
    graphics.drawText ("L", juce::roundToInt (left.getX()), juce::roundToInt (bottom + 2.0f),
                       juce::roundToInt (left.getWidth()), 12,
                       juce::Justification::centred);
    graphics.drawText ("R", juce::roundToInt (right.getX()), juce::roundToInt (bottom + 2.0f),
                       juce::roundToInt (right.getWidth()), 12,
                       juce::Justification::centred);
}

void MxDynamicRangeMeter::paint (juce::Graphics& graphics)
{
    if (! staticLayer.isValid())
        return;

    graphics.drawImage (staticLayer, getLocalBounds().toFloat());
    const auto values = std::array<float, 2> { leftDb, rightDb };
    for (int channel = 0; channel < 2; ++channel)
    {
        const auto bounds = barBounds (channel == 1);
        const auto fillHeight = bounds.getHeight() * values[static_cast<std::size_t> (channel)]
                              / 12.0f;
        if (fillHeight <= 0.0f)
            continue;

        graphics.setColour (MxTheme::state_active);
        graphics.fillRoundedRectangle (
            bounds.reduced (1.0f).withY (bounds.getBottom() - fillHeight)
                 .withHeight (fillHeight),
            2.0f);
    }
}

juce::Rectangle<float> MxDynamicRangeMeter::barBounds (bool rightChannel) const
{
    const auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    const auto barWidth = juce::jmin (12.0f, juce::jmax (8.0f, bounds.getWidth() * 0.08f));
    constexpr float channelGap = 18.0f;
    constexpr float labelWidth = 22.0f;
    constexpr float rightInset = 6.0f;
    const auto availableWidth = juce::jmax (
        0.0f, bounds.getWidth() - labelWidth - rightInset);
    const auto pairWidth = barWidth * 2.0f + channelGap;
    const auto x = bounds.getX() + labelWidth
                 + juce::jmax (0.0f, (availableWidth - pairWidth) * 0.5f)
                 + (rightChannel ? barWidth + channelGap : 0.0f);
    const auto y = bounds.getY() + 6.0f;
    const auto height = juce::jmax (0.0f, bounds.getHeight() - 26.0f);
    return { x, y, barWidth, height };
}

void MxDynamicRangeMeter::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}
}
