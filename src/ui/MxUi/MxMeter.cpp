#include "MxMeter.h"

#include "Fonts.h"
#include "MxSkinManager.h"
#include <array>

namespace mx
{
MxMeter::MxMeter (int numberOfSegments)
    : skin (MxSkin::current()),
      segmentCount (juce::jmax (1, numberOfSegments))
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
    repaint();
}

void MxMeter::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxMeter::setValue (float newValue)
{
    const auto previousActive = activeSegmentCount();
    value = juce::jlimit (0.0f, 1.0f, newValue);
    const auto currentActive = activeSegmentCount();
    if (previousActive == currentActive)
        return;

    for (int index = 0; index < segmentCount; ++index)
        if ((index < previousActive) != (index < currentActive))
            repaint (segmentBounds (index).expanded (1));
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
    g.setFont (Fonts::label (8.0f));
    constexpr std::array<const char*, 6> dbLabels { "0", "-6", "-12", "-18", "-30", "-60" };
    for (int index = 0; index < static_cast<int> (dbLabels.size()); ++index)
    {
        const auto proportion = static_cast<float> (index)
                              / static_cast<float> (dbLabels.size() - 1);
        const auto y = static_cast<float> (area.getY())
                     + proportion * static_cast<float> (area.getHeight());
        g.drawText (dbLabels[index],
                    area.getX() + 3, juce::roundToInt (y) - 5,
                    juce::jmax (20, area.getWidth() / 4), 10,
                    juce::Justification::centredLeft);
    }

    const auto active = activeSegmentCount();
    for (int index = 0; index < segmentCount; ++index)
    {
        const auto segment = segmentBounds (index);
        if (segment.isEmpty())
            continue;

        if (index < active)
        {
            const auto amount = static_cast<float> (index + 1)
                              / static_cast<float> (segmentCount);
            g.setColour (amount >= (11.0f / static_cast<float> (segmentCount))
                             ? skin.meterRed
                             : skin.accentStart);
        }
        else
        {
            g.setColour (skin.trackDim.withAlpha (0.28f));
        }
        g.fillRect (segment);
    }
}

juce::Rectangle<int> MxMeter::segmentBounds (int index) const
{
    auto area = getLocalBounds().reduced (4);
    if (area.isEmpty())
        return {};

    constexpr int gap = 1;
    const auto segmentHeight = 3;
    const auto segmentWidth = juce::jmax (1, juce::jmin (18, area.getWidth()));
    const auto x = area.getCentreX() - segmentWidth / 2;
    const auto y = area.getBottom() - (index + 1) * segmentHeight - index * gap;
    return juce::Rectangle<int> (x, y, segmentWidth, segmentHeight).getIntersection (area);
}

int MxMeter::activeSegmentCount() const noexcept
{
    return juce::jlimit (0, segmentCount, juce::roundToInt (value * segmentCount));
}
}
