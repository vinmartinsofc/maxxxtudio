#include "ThemeBackground.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr std::uint32_t spotlightCentre = 0xe61b2027;     // Soft top-centred spotlight.
constexpr std::uint32_t spotlightEdge = 0x001b2027;       // Fully transparent spotlight edge.
}

ThemeBackground::ThemeBackground()
{
    setOpaque (true);
    setInterceptsMouseClicks (false, false);
}

void ThemeBackground::paint (juce::Graphics& g)
{
    if (backgroundImage.isNull())
    {
        g.fillAll (theme::background());
        return;
    }

    g.drawImage (backgroundImage, getLocalBounds().toFloat(),
                 juce::RectanglePlacement::stretchToFit, false);
}

void ThemeBackground::resized()
{
    rebuildImage();
}

void ThemeBackground::refresh()
{
    rebuildImage();
    repaint();
}

void ThemeBackground::rebuildImage()
{
    const auto bounds = getLocalBounds().toFloat();
    const int width = juce::roundToInt (bounds.getWidth());
    const int height = juce::roundToInt (bounds.getHeight());
    if (width <= 0 || height <= 0)
    {
        backgroundImage = juce::Image();
        return;
    }

    backgroundImage = juce::Image (juce::Image::RGB, width, height, true);
    juce::Graphics g (backgroundImage);
    g.setColour (theme::background());
    g.fillRect (bounds);
}
