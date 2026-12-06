#include "MxMeter.h"

#include "Fonts.h"
#include "MxSkinManager.h"
#include <array>

namespace mx
{
MxMeter::MxMeter (int numberOfSegments, Mode meterMode)
    : skin (MxSkin::current()),
      segmentCount (juce::jmax (1, numberOfSegments)),
      mode (meterMode)
{
    MxSkinManager::getInstance().addChangeListener (this);
}

MxMeter::~MxMeter()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxMeter::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildGlowCache();
    repaint();
}

void MxMeter::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxMeter::setValue (float newValue)
{
    setStereoLevels (newValue, newValue);
}

void MxMeter::setStereoLevels (float left, float right)
{
    const auto previousLeftActive = activeSegmentCount (leftValue);
    const auto previousRightActive = activeSegmentCount (rightValue);
    leftValue = juce::jlimit (0.0f, 1.0f, left);
    rightValue = juce::jlimit (0.0f, 1.0f, right);
    const auto currentLeftActive = activeSegmentCount (leftValue);
    const auto currentRightActive = activeSegmentCount (rightValue);

    if (currentLeftActive != previousLeftActive
        || currentRightActive != previousRightActive)
        rebuildGlowCache();

    for (int index = 0; index < segmentCount; ++index)
    {
        if ((index < previousLeftActive) != (index < currentLeftActive))
            repaint (segmentBounds (false, index).expanded (4));
        if ((index < previousRightActive) != (index < currentRightActive))
            repaint (segmentBounds (true, index).expanded (4));
    }
}

void MxMeter::setChannelLabelsVisible (bool visible)
{
    channelLabelsVisible = visible;
    repaint();
}

void MxMeter::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().reduced (2);
    if (bounds.isEmpty())
        return;

    g.setColour (skin.meterWell);
    g.fillRoundedRectangle (bounds.toFloat(), 4.0f);
    g.setColour (skin.rimDark.withAlpha (0.90f));
    g.drawRoundedRectangle (bounds.toFloat(), 4.0f, 1.0f);
    g.setColour (skin.rimDark);
    g.drawLine (bounds.getX() + 3.0f, bounds.getY() + 1.0f,
                bounds.getRight() - 3.0f, bounds.getY() + 1.0f, 1.0f);
    g.setColour (skin.rimLight.withAlpha (0.35f));
    g.drawLine (bounds.getX() + 3.0f, bounds.getBottom() - 1.0f,
                bounds.getRight() - 3.0f, bounds.getBottom() - 1.0f, 1.0f);

    const auto area = bounds.reduced (4);
    if (area.isEmpty())
        return;

    g.setColour (skin.meterScale);
    g.setFont (Fonts::label (10.0f));
    constexpr std::array<const char*, 6> dbLabels { "0", "-6", "-12", "-18", "-30", "-60" };
    const auto sideLabelWidth = juce::jmin (24, juce::jmax (10, area.getWidth() / 4));
    for (int index = 0; index < static_cast<int> (dbLabels.size()); ++index)
    {
        const auto proportion = static_cast<float> (index)
                              / static_cast<float> (dbLabels.size() - 1);
        const auto y = static_cast<float> (area.getY())
                     + proportion * static_cast<float> (area.getHeight());
        const auto labelY = juce::roundToInt (y) - 5;
        if (mode == Mode::stereo)
        {
            g.drawText (dbLabels[index], area.getX() + 1, labelY,
                        sideLabelWidth, 10, juce::Justification::centredLeft);
            g.drawText (dbLabels[index], area.getRight() - sideLabelWidth - 1, labelY,
                        sideLabelWidth, 10, juce::Justification::centredRight);
        }
        else
        {
            g.drawText (dbLabels[index],
                        area.getX() + 3, labelY,
                        juce::jmax (20, area.getWidth() / 4), 10,
                        juce::Justification::centredLeft);
        }
    }

    const auto drawChannel = [&] (bool rightChannel, float value)
    {
        const auto active = activeSegmentCount (value);
        for (int index = 0; index < segmentCount; ++index)
        {
            const auto segment = segmentBounds (rightChannel, index);
            if (segment.isEmpty())
                continue;

            if (index < active)
                g.setColour (segmentColour (index));
            else
                g.setColour (skin.meterSegmentOff);
            g.fillRect (segment);
        }
    };

    if (mode == Mode::stereo)
    {
        const auto leftBar = segmentBounds (false, 0);
        const auto rightBar = segmentBounds (true, 0);
        if (channelLabelsVisible)
        {
            g.setColour (skin.meterScale);
            g.drawText ("L", leftBar.getX(), area.getY(), leftBar.getWidth(), 9,
                        juce::Justification::centred);
            g.drawText ("R", rightBar.getX(), area.getY(), rightBar.getWidth(), 9,
                        juce::Justification::centred);
        }
        if (glowCache.isValid())
            g.drawImageAt (glowCache, 0, 0);
        drawChannel (false, leftValue);
        drawChannel (true, rightValue);
    }
    else
    {
        if (glowCache.isValid())
            g.drawImageAt (glowCache, 0, 0);
        drawChannel (false, leftValue);
    }
}

void MxMeter::resized()
{
    rebuildGlowCache();
}

juce::Rectangle<int> MxMeter::segmentBounds (bool rightChannel, int index) const
{
    auto area = getLocalBounds().reduced (4);
    if (area.isEmpty())
        return {};

    constexpr int gap = 1;
    constexpr int segmentHeight = 3;
    int segmentWidth = juce::jmax (1, juce::jmin (18, area.getWidth()));
    auto x = area.getCentreX() - segmentWidth / 2;
    if (mode == Mode::stereo)
    {
        const auto labelWidth = juce::jmin (24, juce::jmax (10, area.getWidth() / 4));
        const auto channelGap = 2;
        const auto channelAreaWidth = area.getWidth() - 2 * labelWidth - 4;
        segmentWidth = juce::jmax (1, juce::jmin (8, (channelAreaWidth - channelGap) / 2));
        const auto pairWidth = segmentWidth * 2 + channelGap;
        x = area.getCentreX() - pairWidth / 2
          + (rightChannel ? segmentWidth + channelGap : 0);
    }

    const auto y = area.getBottom() - (index + 1) * segmentHeight - index * gap;
    return juce::Rectangle<int> (x, y, segmentWidth, segmentHeight).getIntersection (area);
}

int MxMeter::activeSegmentCount (float value) const noexcept
{
    return juce::jlimit (0, segmentCount, juce::roundToInt (value * segmentCount));
}

juce::Colour MxMeter::segmentColour (int index) const noexcept
{
    const auto amount = static_cast<float> (index + 1)
                      / static_cast<float> (segmentCount);
    if (amount >= 0.92f)
        return skin.meterRed;
    if (amount >= 0.72f)
        return skin.meterYellow;
    return skin.meterGreen;
}

void MxMeter::rebuildGlowCache()
{
    const auto bounds = getLocalBounds();
    if (bounds.isEmpty())
    {
        glowCache = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto pixelWidth = juce::jmax (1, juce::roundToInt (bounds.getWidth() * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (bounds.getHeight() * scale));
    glowCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
    juce::Graphics g (glowCache);
    g.addTransform (juce::AffineTransform::scale (scale));

    const auto drawChannelGlow = [&] (bool rightChannel, float value)
    {
        const auto active = activeSegmentCount (value);
        for (int index = 0; index < active; ++index)
        {
            const auto segment = segmentBounds (rightChannel, index).toFloat();
            juce::Path shape;
            shape.addRectangle (segment);
            juce::DropShadow (segmentColour (index).withAlpha (0.38f), 4, { 0, 0 })
                .drawForPath (g, shape);
        }
    };

    drawChannelGlow (false, leftValue);
    if (mode == Mode::stereo)
        drawChannelGlow (true, rightValue);
}
}
