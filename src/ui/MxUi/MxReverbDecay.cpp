#include "MxReverbDecay.h"

#include "Fonts.h"
#include "MxSkinManager.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace mx
{
namespace
{
constexpr float minimumRt60Seconds = 0.3f;
constexpr float maximumRt60Db = 60.0f;
constexpr float leftAxisWidth = 32.0f;
constexpr float bottomAxisHeight = 24.0f;
constexpr std::array<float, 4> dbMarks { 0.0f, 20.0f, 40.0f, 60.0f };
constexpr std::array<float, 2> dashLengths { 3.0f, 3.0f };

float timeTickStep (float timeRange)
{
    const auto target = timeRange / 4.0f;
    for (const auto step : { 1.0f, 2.0f, 5.0f, 10.0f, 20.0f })
        if (step >= target)
            return step;
    return 20.0f;
}
}

MxReverbDecay::MxReverbDecay()
    : skin (MxSkin::current())
{
    setName ("mx_reverb_decay");
    setInterceptsMouseClicks (false, false);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxReverbDecay::~MxReverbDecay()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxReverbDecay::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildCache();
    repaint();
}

void MxReverbDecay::setParameters (float newPredelayMs, float newRt60Seconds,
                                   float newSizePercent, float newDampingPercent)
{
    newPredelayMs = juce::jlimit (0.0f, 250.0f, newPredelayMs);
    newRt60Seconds = juce::jlimit (minimumRt60Seconds, 20.0f, newRt60Seconds);
    newSizePercent = juce::jlimit (0.0f, 100.0f, newSizePercent);
    newDampingPercent = juce::jlimit (0.0f, 100.0f, newDampingPercent);
    if (std::abs (predelayMs - newPredelayMs) < 0.001f
        && std::abs (rt60Seconds - newRt60Seconds) < 0.001f
        && std::abs (sizePercent - newSizePercent) < 0.001f
        && std::abs (dampingPercent - newDampingPercent) < 0.001f)
        return;

    predelayMs = newPredelayMs;
    rt60Seconds = newRt60Seconds;
    sizePercent = newSizePercent;
    dampingPercent = newDampingPercent;
    rebuildCache();
    repaint();
}

float MxReverbDecay::getTimeRangeSeconds() const noexcept
{
    return juce::jmax (1.0f, predelayMs * 0.001f + 1.25f * rt60Seconds);
}

float MxReverbDecay::getMidDbAt (float timeSeconds) const noexcept
{
    const auto elapsed = timeSeconds - predelayMs * 0.001f;
    if (elapsed <= 0.0f)
        return 0.0f;
    return -maximumRt60Db * juce::jlimit (0.0f, 1.0f, elapsed / rt60Seconds);
}

float MxReverbDecay::getHighDbAt (float timeSeconds) const noexcept
{
    const auto elapsed = timeSeconds - predelayMs * 0.001f;
    if (elapsed <= 0.0f)
        return 0.0f;
    return -maximumRt60Db
         * juce::jlimit (0.0f, 1.0f, elapsed / getHighRt60Seconds());
}

float MxReverbDecay::getLowDbAt (float timeSeconds) const noexcept
{
    const auto elapsed = timeSeconds - predelayMs * 0.001f;
    if (elapsed <= 0.0f)
        return 0.0f;
    return -maximumRt60Db
         * juce::jlimit (0.0f, 1.0f, elapsed / getLowRt60Seconds());
}

void MxReverbDecay::paint (juce::Graphics& graphics)
{
    if (cache.isValid())
        graphics.drawImage (cache, getLocalBounds().toFloat());
}

void MxReverbDecay::resized()
{
    rebuildCache();
}

void MxReverbDecay::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

float MxReverbDecay::getHighRt60Seconds() const noexcept
{
    const auto damping = dampingPercent * 0.01f;
    return juce::jmax (minimumRt60Seconds, rt60Seconds * (1.0f - 0.65f * damping));
}

float MxReverbDecay::getLowRt60Seconds() const noexcept
{
    const auto damping = dampingPercent * 0.01f;
    return rt60Seconds * (1.0f + 0.15f * (1.0f - damping));
}

void MxReverbDecay::rebuildCache()
{
    if (getWidth() <= 0 || getHeight() <= 0)
    {
        cache = {};
        plotBounds = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto width = juce::jmax (1, juce::roundToInt (getWidth() * scale));
    const auto height = juce::jmax (1, juce::roundToInt (getHeight() * scale));
    cache = juce::Image (juce::Image::ARGB, width, height, true);
    juce::Graphics graphics (cache);
    graphics.addTransform (juce::AffineTransform::scale (scale));

    const auto bounds = getLocalBounds().toFloat();
    graphics.setColour (skin.windowBackground.withAlpha (0.96f));
    graphics.fillRoundedRectangle (bounds, 6.0f);
    graphics.setColour (skin.panelBorder);
    graphics.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    plotBounds = bounds.reduced (5.0f)
        .withTrimmedLeft (leftAxisWidth)
        .withTrimmedBottom (bottomAxisHeight)
        .withTrimmedTop (14.0f);
    if (plotBounds.isEmpty())
        return;

    const auto timeRange = getTimeRangeSeconds();
    const auto preDelaySeconds = predelayMs * 0.001f;
    const auto xForTime = [this, timeRange] (float time)
    {
        return plotBounds.getX() + time / timeRange * plotBounds.getWidth();
    };
    const auto yForDb = [this] (float db)
    {
        return plotBounds.getY() + (-db / maximumRt60Db) * plotBounds.getHeight();
    };

    graphics.setFont (Fonts::mono (Fonts::TextTokens::minimumText));
    graphics.setColour (skin.textSecondary.withAlpha (0.82f));
    for (const auto mark : dbMarks)
    {
        const auto y = yForDb (-mark);
        graphics.setColour (skin.meterScale.withAlpha (mark == 0.0f ? 0.38f : 0.22f));
        graphics.drawLine (plotBounds.getX(), y, plotBounds.getRight(), y,
                           mark == 0.0f ? 0.8f : 0.6f);
        graphics.setColour (skin.textSecondary.withAlpha (0.82f));
        graphics.drawText (mark == 0.0f ? "0" : "-" + juce::String (juce::roundToInt (mark)),
            juce::Rectangle<int> (2, juce::roundToInt (y - 5.0f),
                                  juce::roundToInt (leftAxisWidth - 5.0f), 10),
            juce::Justification::centredRight, false);
    }

    const auto timeStep = timeTickStep (timeRange);
    for (auto time = 0.0f; time <= timeRange + 0.001f; time += timeStep)
    {
        const auto x = xForTime (time);
        graphics.setColour (skin.meterScale.withAlpha (0.16f));
        graphics.drawLine (x, plotBounds.getY(), x, plotBounds.getBottom(), 0.5f);
        if (x + 24.0f < plotBounds.getRight() - 34.0f)
        {
            const auto label = time < 0.001f
                ? juce::String ("0")
                : juce::String (juce::roundToInt (time)) + " s";
            graphics.setColour (skin.textSecondary.withAlpha (0.82f));
            graphics.drawText (label,
                juce::Rectangle<int> (juce::roundToInt (x - 12.0f),
                                      juce::roundToInt (plotBounds.getBottom() + 4.0f),
                                      32, 10),
                juce::Justification::centred, false);
        }
    }

    const auto dryX = xForTime (0.0f);
    graphics.setColour (skin.textSecondary.withAlpha (0.7f));
    graphics.drawDashedLine (juce::Line<float> (
        dryX, plotBounds.getY(), dryX, plotBounds.getBottom()),
        dashLengths.data(), static_cast<int> (dashLengths.size()), 1.0f);

    const auto preX = xForTime (preDelaySeconds);
    const auto reflectionSpacing = 0.035f + 0.0015f * sizePercent;
    const auto reflectionBaseY = yForDb (-44.0f);
    for (int index = 0; index < 6; ++index)
    {
        const auto reflectionTime = preDelaySeconds
                                  + reflectionSpacing * static_cast<float> (index + 1);
        if (reflectionTime >= timeRange)
            break;
        const auto reflectionDb = -8.0f - 5.2f * static_cast<float> (index);
        const auto x = xForTime (reflectionTime);
        graphics.setColour (skin.lavaCoreToken.withAlpha (0.78f - 0.08f * index));
        graphics.drawLine (x, yForDb (reflectionDb), x, reflectionBaseY, 1.0f);
    }

    const auto makeTailPath = [&] (float tailRt60)
    {
        juce::Path path;
        constexpr int points = 64;
        for (int index = 0; index <= points; ++index)
        {
            const auto elapsed = tailRt60 * static_cast<float> (index) / points;
            const auto time = preDelaySeconds + elapsed;
            const auto db = -maximumRt60Db * static_cast<float> (index) / points;
            const auto point = juce::Point<float> (xForTime (time), yForDb (db));
            if (index == 0)
                path.startNewSubPath (point);
            else
                path.lineTo (point);
        }
        return path;
    };

    const auto midPath = makeTailPath (rt60Seconds);
    juce::Path midFill;
    const auto midEndX = xForTime (preDelaySeconds + rt60Seconds);
    midFill.startNewSubPath (xForTime (preDelaySeconds), plotBounds.getY());
    constexpr int fillPoints = 64;
    for (int index = 1; index <= fillPoints; ++index)
    {
        const auto elapsed = rt60Seconds * static_cast<float> (index) / fillPoints;
        const auto db = -maximumRt60Db * static_cast<float> (index) / fillPoints;
        midFill.lineTo (xForTime (preDelaySeconds + elapsed), yForDb (db));
    }
    midFill.lineTo (midEndX, plotBounds.getBottom());
    midFill.lineTo (xForTime (preDelaySeconds), plotBounds.getBottom());
    midFill.closeSubPath();
    graphics.setColour (skin.lavaAmberToken.withAlpha (0.10f));
    graphics.fillPath (midFill);

    // The engine has one-pole damping rather than separate band RT60s; these outer curves are schematic.
    graphics.setColour (skin.textSecondary.withAlpha (0.52f));
    graphics.strokePath (makeTailPath (getLowRt60Seconds()),
                         juce::PathStrokeType (1.5f));
    graphics.setColour (skin.lavaAmberToken.withAlpha (0.72f));
    graphics.strokePath (makeTailPath (getHighRt60Seconds()),
                         juce::PathStrokeType (1.5f));
    graphics.setColour (skin.lavaCoreToken);
    graphics.strokePath (midPath, juce::PathStrokeType (2.5f));

    const juce::Rectangle<int> preLabelBounds (
        juce::roundToInt (juce::jmin (preX + 3.0f, plotBounds.getRight() - 72.0f)),
        juce::roundToInt (plotBounds.getY() + 1.0f), 72, 10);
    graphics.setColour (skin.windowBackground.withAlpha (0.88f));
    graphics.fillRoundedRectangle (preLabelBounds.toFloat().expanded (1.0f, 0.0f), 2.0f);
    graphics.setColour (skin.textSecondary.withAlpha (0.9f));
    graphics.drawText ("PRE " + juce::String (juce::roundToInt (predelayMs)) + " ms",
        preLabelBounds, juce::Justification::centredLeft, false);

    const auto rt60X = xForTime (preDelaySeconds + rt60Seconds);
    graphics.setColour (skin.lavaCoreToken.withAlpha (0.68f));
    graphics.drawDashedLine (juce::Line<float> (
        rt60X, plotBounds.getY(), rt60X, plotBounds.getBottom()),
        dashLengths.data(), static_cast<int> (dashLengths.size()), 0.8f);
    const auto rt60LabelX = juce::jlimit (
        plotBounds.getX() + 2.0f, plotBounds.getRight() - 78.0f, rt60X + 3.0f);
    graphics.setColour (skin.textSecondary);
    graphics.drawText ("RT60 " + juce::String (rt60Seconds, 1) + " s",
        juce::Rectangle<int> (juce::roundToInt (rt60LabelX),
                              juce::roundToInt (plotBounds.getY() + 1.0f), 76, 10),
        juce::Justification::centredLeft, false);

    const auto legendRight = juce::roundToInt (plotBounds.getRight() - 8.0f);
    const auto legendX = legendRight - 48;
    const auto legendY = juce::roundToInt (plotBounds.getY() + 16.0f);
    const auto drawLegendItem = [&] (const juce::String& label, juce::Colour colour,
                                    float lineWidth, int row)
    {
        graphics.setColour (colour);
        const auto y = legendY + row * 13;
        graphics.drawLine (static_cast<float> (legendX), static_cast<float> (y + 5),
                           static_cast<float> (legendX + 10), static_cast<float> (y + 5),
                           lineWidth);
        graphics.setColour (skin.textSecondary);
        graphics.drawText (label,
            juce::Rectangle<int> (legendX + 14, y, 34, 10),
            juce::Justification::centredRight, false);
    };
    drawLegendItem ("MID", skin.lavaCoreToken, 2.5f, 0);
    drawLegendItem ("HIGH", skin.lavaAmberToken.withAlpha (0.8f), 1.5f, 1);
    drawLegendItem ("LOW", skin.textSecondary.withAlpha (0.8f), 1.5f, 2);

    graphics.setColour (skin.textSecondary.withAlpha (0.76f));
    graphics.setFont (juce::Font (Fonts::label (10.0f)).withExtraKerningFactor (0.12f));
    graphics.drawText ("DECAY",
        juce::Rectangle<int> (getWidth() - 44, getHeight() - 13, 38, 10),
        juce::Justification::centredRight, false);
}
}
