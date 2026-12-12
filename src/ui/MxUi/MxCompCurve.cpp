#include "MxCompCurve.h"

#include "Fonts.h"
#include "MxLayoutTokens.h"
#include "MxSkinManager.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace mx
{
namespace
{
constexpr float gridLabelWidth = 24.0f;
constexpr float bottomLabelHeight = 12.0f;
constexpr std::array<int, 5> axisValues { -48, -36, -24, -12, 0 };
constexpr std::array<float, 2> dashLengths { 3.0f, 3.0f };
}

MxCompCurve::MxCompCurve()
    : skin (MxSkin::current())
{
    setName ("mx_comp_curve");
    MxSkinManager::getInstance().addChangeListener (this);
    rebuildCurvePath();
}

MxCompCurve::~MxCompCurve()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxCompCurve::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildGridCache();
    repaint();
}

void MxCompCurve::setCurveParameters (float newThresholdDb, float newRatio,
                                      float newKneeDb)
{
    const auto boundedThreshold = juce::jlimit (-60.0f, 0.0f, newThresholdDb);
    const auto boundedRatio = juce::jmax (1.0f, newRatio);
    const auto boundedKnee = juce::jmax (0.0f, newKneeDb);
    if (std::abs (thresholdDb - boundedThreshold) < 0.001f
        && std::abs (ratio - boundedRatio) < 0.001f
        && std::abs (kneeDb - boundedKnee) < 0.001f)
        return;

    thresholdDb = boundedThreshold;
    ratio = boundedRatio;
    kneeDb = boundedKnee;
    rebuildCurvePath();
    repaint();
}

void MxCompCurve::setInputLevelDb (float newInputLevelDb)
{
    const auto bounded = juce::jlimit (minimumDb, maximumDb, newInputLevelDb);
    if (std::abs (inputLevelDb - bounded) < 0.05f)
        return;
    inputLevelDb = bounded;
    repaint();
}

float MxCompCurve::getOutputDbForInputDb (float inputDb) const noexcept
{
    if (kneeDb <= 0.0001f)
        return inputDb <= thresholdDb
            ? inputDb : thresholdDb + (inputDb - thresholdDb) / ratio;

    const auto kneeLower = thresholdDb - kneeDb * 0.5f;
    const auto kneeUpper = thresholdDb + kneeDb * 0.5f;
    if (inputDb <= kneeLower)
        return inputDb;
    if (inputDb >= kneeUpper)
        return thresholdDb + (inputDb - thresholdDb) / ratio;

    const auto offset = inputDb - kneeLower;
    return inputDb + (1.0f / ratio - 1.0f)
                   * offset * offset / (2.0f * kneeDb);
}

void MxCompCurve::paint (juce::Graphics& graphics)
{
    if (gridCache.isValid())
        graphics.drawImage (gridCache, getLocalBounds().toFloat());

    if (curvePath.isEmpty())
        return;

    graphics.setColour (skin.lavaCoreToken.withAlpha (0.22f));
    graphics.strokePath (curvePath, juce::PathStrokeType (4.0f));
    graphics.setColour (skin.lavaCoreToken);
    graphics.strokePath (curvePath, juce::PathStrokeType (2.0f));

    if (thresholdDb <= maximumDb)
    {
        const auto thresholdX = mapPoint (
            juce::jlimit (minimumDb, maximumDb, thresholdDb), minimumDb).x;
        graphics.setColour (skin.lavaCoreToken.withAlpha (0.8f));
        graphics.drawDashedLine (
            { thresholdX, plotBounds.getY(), thresholdX, plotBounds.getBottom() },
            dashLengths.data(), static_cast<int> (dashLengths.size()), 1.0f);
    }

    const auto dot = mapPoint (inputLevelDb, getOutputDbForInputDb (inputLevelDb));
    graphics.setColour (skin.lavaCoreToken.withAlpha (0.28f));
    graphics.fillEllipse (dot.x - 6.0f, dot.y - 6.0f, 12.0f, 12.0f);
    graphics.setColour (skin.lavaCoreToken);
    graphics.fillEllipse (dot.x - 3.5f, dot.y - 3.5f, 7.0f, 7.0f);
}

void MxCompCurve::resized()
{
    rebuildGridCache();
    rebuildCurvePath();
}

void MxCompCurve::mouseDown (const juce::MouseEvent& event)
{
    if (! plotBounds.contains (event.position))
        return;

    draggingThreshold = true;
    if (onThresholdDragStart)
        onThresholdDragStart();
    if (onThresholdChanged)
        onThresholdChanged (thresholdFromX (event.position.x));
}

void MxCompCurve::mouseDrag (const juce::MouseEvent& event)
{
    if (draggingThreshold && onThresholdChanged)
        onThresholdChanged (thresholdFromX (event.position.x));
}

void MxCompCurve::mouseUp (const juce::MouseEvent&)
{
    if (! draggingThreshold)
        return;
    draggingThreshold = false;
    if (onThresholdDragEnd)
        onThresholdDragEnd();
}

void MxCompCurve::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxCompCurve::rebuildGridCache()
{
    if (getWidth() <= 0 || getHeight() <= 0)
    {
        gridCache = {};
        plotBounds = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto width = juce::jmax (1, juce::roundToInt (getWidth() * scale));
    const auto height = juce::jmax (1, juce::roundToInt (getHeight() * scale));
    gridCache = juce::Image (juce::Image::ARGB, width, height, true);
    juce::Graphics graphics (gridCache);
    graphics.addTransform (juce::AffineTransform::scale (scale));

    plotBounds = getLocalBounds().toFloat()
        .withTrimmedLeft (gridLabelWidth)
        .withTrimmedBottom (bottomLabelHeight)
        .reduced (2.0f, 2.0f);
    if (plotBounds.isEmpty())
        return;

    for (const int db : axisValues)
    {
        const auto x = plotBounds.getX()
                     + (static_cast<float> (db) - minimumDb)
                       / (maximumDb - minimumDb) * plotBounds.getWidth();
        const auto y = plotBounds.getBottom()
                     - (static_cast<float> (db) - minimumDb)
                       / (maximumDb - minimumDb) * plotBounds.getHeight();
        graphics.setColour (skin.meterScale.withAlpha (db == 0 ? 0.32f : 0.2f));
        graphics.drawLine (x, plotBounds.getY(), x, plotBounds.getBottom(),
                           db == 0 ? 0.9f : 0.6f);
        graphics.drawLine (plotBounds.getX(), y, plotBounds.getRight(), y,
                           db == 0 ? 0.9f : 0.6f);

        graphics.setColour (skin.textSecondary.withAlpha (0.8f));
        graphics.setFont (Fonts::mono (Fonts::TextTokens::minimumText));
        graphics.drawText (juce::String (db),
            juce::Rectangle<int> (0, juce::roundToInt (y - 5.0f),
                                  juce::roundToInt (gridLabelWidth - 3.0f), 10),
            juce::Justification::centredRight, false);
        graphics.drawText (juce::String (db),
            juce::Rectangle<int> (juce::roundToInt (x - 12.0f),
                                  getHeight() - juce::roundToInt (bottomLabelHeight),
                                  24, juce::roundToInt (bottomLabelHeight)),
            juce::Justification::centred, false);
    }

    graphics.setColour (skin.textSecondary.withAlpha (0.52f));
    graphics.drawDashedLine (juce::Line<float> (
        plotBounds.getX(), plotBounds.getBottom(),
        plotBounds.getRight(), plotBounds.getY()),
        dashLengths.data(), static_cast<int> (dashLengths.size()), 1.0f);
}

void MxCompCurve::rebuildCurvePath()
{
    curvePath.clear();
    if (plotBounds.isEmpty())
        return;

    constexpr int pointCount = 128;
    for (int index = 0; index <= pointCount; ++index)
    {
        const auto inputDb = minimumDb
            + (maximumDb - minimumDb) * static_cast<float> (index) / pointCount;
        const auto point = mapPoint (inputDb, getOutputDbForInputDb (inputDb));
        if (index == 0)
            curvePath.startNewSubPath (point);
        else
            curvePath.lineTo (point);
    }
}

juce::Point<float> MxCompCurve::mapPoint (float inputDb, float outputDb) const noexcept
{
    const auto xProportion = (inputDb - minimumDb) / (maximumDb - minimumDb);
    const auto yProportion = (outputDb - minimumDb) / (maximumDb - minimumDb);
    return {
        plotBounds.getX() + xProportion * plotBounds.getWidth(),
        plotBounds.getBottom() - yProportion * plotBounds.getHeight()
    };
}

float MxCompCurve::thresholdFromX (float x) const noexcept
{
    const auto proportion = juce::jlimit (
        0.0f, 1.0f, (x - plotBounds.getX()) / plotBounds.getWidth());
    return minimumDb + proportion * (maximumDb - minimumDb);
}
}
