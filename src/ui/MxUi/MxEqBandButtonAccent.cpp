#include "MxEqBandButtonAccent.h"

namespace mx
{
MxEqBandButtonAccent::MxEqBandButtonAccent (juce::Colour colour)
    : accentColour (colour)
{
    setInterceptsMouseClicks (false, false);
}

void MxEqBandButtonAccent::setAccentColour (juce::Colour colour)
{
    if (accentColour == colour)
        return;
    accentColour = colour;
    repaint();
}

void MxEqBandButtonAccent::setSelected (bool shouldBeSelected)
{
    if (selected == shouldBeSelected)
        return;
    selected = shouldBeSelected;
    repaint();
}

void MxEqBandButtonAccent::paint (juce::Graphics& graphics)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    if (selected)
    {
        graphics.setColour (accentColour.withAlpha (0.09f));
        graphics.fillRoundedRectangle (bounds, 4.0f);
        graphics.setColour (accentColour.withAlpha (0.65f));
        graphics.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }

    graphics.setColour (accentColour);
    graphics.fillRect (getLocalBounds().removeFromBottom (3));
}
}
