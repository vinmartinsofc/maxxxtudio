#include "MxMeterBar.h"

#include "MxSkinManager.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace
{
constexpr float meterAttackSeconds = 0.06f;
constexpr float meterReleaseSeconds = 0.32f;
}

namespace mx
{
MxMeterBar::MxMeterBar()
    : skin (MxSkin::current())
{
    setSize (preferredWidth(), 100);
    lastUpdateMs = juce::Time::getMillisecondCounterHiRes();
    MxSkinManager::getInstance().addChangeListener (this);
    startTimerHz (30);
}

MxMeterBar::~MxMeterBar()
{
    stopTimer();
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxMeterBar::setValue (float value) noexcept
{
    targetValue.store (juce::jlimit (0.0f, 1.0f, value), std::memory_order_relaxed);
}

void MxMeterBar::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    repaint();
}

void MxMeterBar::setDbScaleVisible (bool shouldShow)
{
    if (dbScaleVisible == shouldShow)
        return;

    dbScaleVisible = shouldShow;
    repaint();
}

void MxMeterBar::setDbScaleZeroVisible (bool shouldShow)
{
    if (dbScaleZeroVisible == shouldShow)
        return;

    dbScaleZeroVisible = shouldShow;
    repaint();
}

void MxMeterBar::setScaleLabel (const juce::String& label)
{
    if (scaleLabel == label)
        return;

    scaleLabel = label;
    repaint();
}

void MxMeterBar::paint (juce::Graphics& graphics)
{
    auto bounds = getLocalBounds().toFloat();
    if (bounds.isEmpty())
        return;

    auto meterBounds = bounds;
    if (dbScaleVisible)
    {
        auto scaleBounds = meterBounds.removeFromLeft (
            static_cast<float> (dbScaleColumnWidth));
        drawDbScale (graphics, scaleBounds);
        meterBounds.removeFromLeft (static_cast<float> (dbScaleGap));
        if (scaleLabel.isNotEmpty())
            meterBounds.removeFromTop (dbScaleHeaderHeight);
    }

    const auto tubeWidth = skin.isLava ? 9.0f : 5.0f;
    const auto tube = meterBounds.withWidth (juce::jmin (tubeWidth, meterBounds.getWidth()))
                             .withX (meterBounds.getCentreX()
                                     - juce::jmin (tubeWidth, meterBounds.getWidth()) * 0.5f);
    if (skin.isLava && skin.lavaMeterWellImage.isValid())
        graphics.drawImage (skin.lavaMeterWellImage, tube);
    else
    {
        graphics.setColour (skin.meterWell);
        graphics.fillRoundedRectangle (tube, tube.getWidth() * 0.5f);
    }

    const auto fillHeight = tube.getHeight() * displayedValue;
    if (fillHeight > 0.0f)
    {
        const auto fillBounds = tube.withY (tube.getBottom() - fillHeight)
                                    .withHeight (fillHeight)
                                    .reduced (1.0f, 0.0f);
        if (skin.isLava && skin.lavaMeterFillImage.isValid())
        {
            const auto& fill = skin.lavaMeterFillImage;
            const auto sourceHeight = juce::jmax (
                1, juce::roundToInt (fill.getHeight()
                                      * fillHeight / tube.getHeight()));
            const auto sourceY = fill.getHeight() - sourceHeight;
            const auto destinationPixels = fillBounds.toNearestInt();
            graphics.drawImage (
                fill, destinationPixels.getX(), destinationPixels.getY(),
                destinationPixels.getWidth(), destinationPixels.getHeight(),
                0, sourceY, fill.getWidth(), sourceHeight);
        }
        else
        {
            const auto gradient = meterFillGradient (
                skin, { tube.getCentreX(), tube.getBottom() },
                { tube.getCentreX(), tube.getY() });
            graphics.setGradientFill (gradient);
            graphics.fillRoundedRectangle (
                fillBounds, juce::jmin (fillBounds.getWidth() * 0.5f,
                                        fillBounds.getHeight() * 0.5f));
        }
    }
}

void MxMeterBar::drawDbScale (juce::Graphics& graphics,
                              juce::Rectangle<float> bounds) const
{
    if (bounds.isEmpty())
        return;

    const auto reservedHeaderHeight = scaleLabel.isNotEmpty()
        ? dbScaleHeaderHeight : 0.0f;
    const auto scaleBounds = bounds.withTrimmedTop (
        juce::jmin (reservedHeaderHeight, bounds.getHeight()));
    if (scaleLabel.isNotEmpty())
    {
        graphics.setColour (skin.meterScale);
        graphics.setFont (Fonts::label (11.0f));
        graphics.drawFittedText (scaleLabel.toUpperCase(),
                                 bounds.toNearestInt().removeFromTop (
                                     juce::roundToInt (dbScaleHeaderHeight)),
                                 juce::Justification::centred, 1);
    }

    const auto drawZeroMark = [&]
    {
        const auto y = scaleBounds.getY();
        const auto textY = juce::jlimit (
            scaleBounds.getY(), scaleBounds.getBottom() - 12.0f, y - 6.0f);
        graphics.setColour (skin.meterScale);
        graphics.setFont (Fonts::mono (11.0f));
        graphics.drawText ("0", juce::roundToInt (bounds.getX()),
                           juce::roundToInt (textY),
                           juce::roundToInt (bounds.getWidth() - 6.0f), 12,
                           juce::Justification::centredRight, false);
        graphics.drawHorizontalLine (
            juce::roundToInt (y), bounds.getRight() - 5.0f,
            bounds.getRight() - 1.0f);
    };

    if (skin.isLava && skin.lavaMeterScaleImage.isValid())
    {
        const auto imageBounds = scaleBounds.reduced (0.0f, 3.0f);
        graphics.drawImage (skin.lavaMeterScaleImage, imageBounds);
        if (dbScaleZeroVisible)
            drawZeroMark();
        return;
    }

    if (dbScaleZeroVisible)
        drawZeroMark();

    constexpr std::array<std::pair<const char*, float>, 4> marks {{
        { "-6", 0.125f }, { "-12", 0.25f }, { "-24", 0.5f }, { "-48", 1.0f }
    }};
    graphics.setColour (skin.meterScale);
    graphics.setFont (Fonts::mono (11.0f));
    for (const auto& mark : marks)
    {
        const auto y = scaleBounds.getY() + mark.second * scaleBounds.getHeight();
        const auto textY = juce::jlimit (
            scaleBounds.getY(), scaleBounds.getBottom() - 12.0f, y - 6.0f);
        graphics.drawText (mark.first, juce::roundToInt (bounds.getX()),
                           juce::roundToInt (textY),
                           juce::roundToInt (bounds.getWidth() - 6.0f), 12,
                           juce::Justification::centredRight, false);
        graphics.drawHorizontalLine (
            juce::roundToInt (y), bounds.getRight() - 5.0f,
            bounds.getRight() - 1.0f);
    }
}

void MxMeterBar::timerCallback()
{
    if (! isShowing())
        return;

    const double now = juce::Time::getMillisecondCounterHiRes();
    const float elapsedSeconds = static_cast<float> (
        std::clamp ((now - lastUpdateMs) / 1000.0, 0.0, 0.1));
    lastUpdateMs = now;

    const auto target = targetValue.load (std::memory_order_relaxed);
    const auto timeConstant = target > displayedValue
        ? meterAttackSeconds : meterReleaseSeconds;
    const auto smoothing = 1.0f - std::exp (-elapsedSeconds / timeConstant);
    const auto nextValue = displayedValue + (target - displayedValue) * smoothing;
    if (std::abs (nextValue - displayedValue) >= 0.002f)
    {
        displayedValue = nextValue;
        repaint();
    }
}

void MxMeterBar::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (getPreferredWidth(), 256, getDesktopScaleFactor()));
}
}
