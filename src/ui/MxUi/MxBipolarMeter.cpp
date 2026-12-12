#include "MxBipolarMeter.h"

#include "Fonts.h"
#include "MxSkinManager.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace mx
{
MxBipolarMeter::MxBipolarMeter()
    : skin (MxSkin::current())
{
    setInterceptsMouseClicks (false, false);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxBipolarMeter::~MxBipolarMeter()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxBipolarMeter::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    staticLayerDirty = true;
    rebuildStaticLayer();
    repaint();
}

void MxBipolarMeter::setValue (float newValue)
{
    value = std::isfinite (newValue) ? juce::jlimit (-1.0f, 1.0f, newValue) : 0.0f;
    repaint();
}

void MxBipolarMeter::setColourMode (ColourMode newMode)
{
    if (colourMode == newMode)
        return;

    colourMode = newMode;
    staticLayerDirty = true;
    rebuildStaticLayer();
    repaint();
}

void MxBipolarMeter::resized()
{
    staticLayerDirty = true;
    rebuildStaticLayer();
}

void MxBipolarMeter::rebuildStaticLayer()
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

void MxBipolarMeter::drawStaticLayer (juce::Graphics& graphics)
{
    const auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    if (bounds.isEmpty())
        return;

    graphics.setColour (skin.meterWell);
    graphics.fillRoundedRectangle (bounds, 4.0f);
    graphics.setColour (skin.rimDark.withAlpha (0.9f));
    graphics.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);

    const auto track = trackBounds();
    if (track.isEmpty())
        return;

    graphics.setColour (skin.meterScale.withAlpha (0.55f));
    graphics.fillRoundedRectangle (track, track.getHeight() * 0.5f);
    graphics.setColour (skin.meterScale);
    const auto centre = track.getCentreX();
    graphics.drawVerticalLine (juce::roundToInt (centre), track.getY() - 2.0f,
                               track.getBottom() + 2.0f);
    for (const auto proportion : { -0.5f, 0.5f })
    {
        const auto x = centre + proportion * track.getWidth() * 0.5f;
        graphics.drawVerticalLine (juce::roundToInt (x), track.getY(),
                                   track.getBottom());
    }

    graphics.setFont (Fonts::label (10.0f));
    graphics.setColour (skin.textSecondary);
    const auto labelY = juce::roundToInt (track.getBottom() + 2.0f);
    if (colourMode == ColourMode::balance)
    {
        graphics.drawText ("L", juce::roundToInt (track.getX() - 3.0f), labelY, 20, 11,
                           juce::Justification::centredLeft);
        graphics.drawText ("C", juce::roundToInt (centre - 10.0f), labelY, 20, 11,
                           juce::Justification::centred);
        graphics.drawText ("R", juce::roundToInt (track.getRight() - 17.0f), labelY, 20, 11,
                           juce::Justification::centredRight);
    }
    else
    {
        graphics.drawText ("-1", juce::roundToInt (track.getX() - 3.0f), labelY, 20, 11,
                           juce::Justification::centredLeft);
        graphics.drawText ("0", juce::roundToInt (centre - 10.0f), labelY, 20, 11,
                           juce::Justification::centred);
        graphics.drawText ("+1", juce::roundToInt (track.getRight() - 17.0f), labelY, 20, 11,
                           juce::Justification::centredRight);
    }
}

void MxBipolarMeter::paint (juce::Graphics& graphics)
{
    if (! staticLayer.isValid())
        return;

    graphics.drawImage (staticLayer, getLocalBounds().toFloat());
    const auto track = trackBounds();
    if (track.isEmpty())
        return;

    const auto centre = track.getCentreX();
    const auto marker = centre + value * track.getWidth() * 0.5f;
    const auto fillHeight = 3.0f;
    const auto fill = juce::Rectangle<float> (
        std::min (centre, marker), track.getCentreY() - fillHeight * 0.5f,
        std::abs (marker - centre), fillHeight);

    const auto colour = colourMode == ColourMode::balance
        ? skin.lavaAmberToken
        : std::abs (value) < 0.025f ? skin.meterScale
        : value < 0.0f ? skin.meterRed : skin.meterGreen;

    if (fill.getWidth() > 0.0f)
    {
        graphics.setColour (colour);
        graphics.fillRoundedRectangle (fill, fillHeight * 0.5f);
    }
    graphics.setColour (colour);
    graphics.fillEllipse (marker - 3.0f, track.getCentreY() - 3.0f, 6.0f, 6.0f);
}

juce::Rectangle<float> MxBipolarMeter::trackBounds() const
{
    const auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    const auto trackHeight = juce::jmin (8.0f, juce::jmax (4.0f,
        bounds.getHeight() * 0.24f));
    return bounds.withX (bounds.getX() + 5.0f)
                 .withWidth (juce::jmax (0.0f, bounds.getWidth() - 10.0f))
                 .withY (bounds.getY() + 3.0f)
                 .withHeight (trackHeight);
}

void MxBipolarMeter::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}
}
