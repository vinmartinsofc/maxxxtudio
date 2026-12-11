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

void MxMeterBar::setDbRange (float newRange) noexcept
{
    dbRange = juce::jlimit (1.0f, 48.0f, newRange);
    repaint();
}

void MxMeterBar::setPeakHoldEnabled (bool shouldUsePeakHold) noexcept
{
    peakHoldEnabled = shouldUsePeakHold;
    peakHoldValue = 0.0f;
    peakHoldUntilMs = 0.0;
    repaint();
}

void MxMeterBar::setPeakHoldSeconds (float seconds) noexcept
{
    peakHoldSeconds = juce::jlimit (0.05f, 3.0f, seconds);
}

void MxMeterBar::paint (juce::Graphics& graphics)
{
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    if (bounds.isEmpty())
        return;

    auto meterBounds = bounds.withY (4.0f)
                            .withHeight (juce::jmax (0.0f, getHeight() - 8.0f));
    if (dbScaleVisible)
    {
        auto scaleBounds = bounds.removeFromLeft (
            static_cast<float> (dbScaleColumnWidth));
        drawDbScale (graphics, scaleBounds.reduced (0.0f, 4.0f));
        meterBounds.removeFromLeft (static_cast<float> (dbScaleGap));
        meterBounds.removeFromLeft (static_cast<float> (dbScaleColumnWidth));
    }

    constexpr float tubeWidth = 5.0f;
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

    if (peakHoldEnabled && peakHoldValue > 0.0f)
    {
        const float holdY = tube.getBottom()
                          - tube.getHeight() * juce::jlimit (0.0f, 1.0f, peakHoldValue);
        graphics.setColour (skin.lavaCoreToken);
        graphics.fillRect (tube.getX() - 1.0f, holdY - 0.5f,
                           tube.getWidth() + 2.0f, 1.0f);
    }
}

void MxMeterBar::drawDbScale (juce::Graphics& graphics,
                              juce::Rectangle<float> bounds) const
{
    if (bounds.isEmpty())
        return;

    juce::StringArray dbLabels;
    const int labelCount = dbRange <= 20.0f ? 5 : 9;
    for (int index = 0; index < labelCount; ++index)
    {
        const float db = -dbRange * static_cast<float> (index)
                       / static_cast<float> (labelCount - 1);
        dbLabels.add (index == 0 ? juce::String ("0")
                                 : juce::String (juce::roundToInt (db)));
    }
    graphics.setColour (skin.meterScale);
    graphics.setFont (Fonts::mono (Fonts::TextTokens::valueText));
    for (int index = 0; index < dbLabels.size(); ++index)
    {
        const auto proportion = static_cast<float> (index)
                              / static_cast<float> (dbLabels.size() - 1);
        const auto y = bounds.getY() + proportion * bounds.getHeight();
        const auto labelY = juce::roundToInt (y) - 6;
        graphics.drawText (dbLabels[index],
                           juce::roundToInt (bounds.getX()), labelY,
                           juce::jmax (20, juce::roundToInt (bounds.getWidth()) - 3),
                           12, juce::Justification::centredRight, false);
        graphics.fillRect (bounds.getRight() - 2.0f, std::round (y), 2.0f, 1.0f);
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

    if (peakHoldEnabled)
    {
        const double holdNow = juce::Time::getMillisecondCounterHiRes();
        if (target > peakHoldValue)
        {
            peakHoldValue = target;
            peakHoldUntilMs = holdNow + peakHoldSeconds * 1000.0;
            repaint();
        }
        else if (peakHoldUntilMs > 0.0 && holdNow >= peakHoldUntilMs)
        {
            peakHoldValue = juce::jmax (target, peakHoldValue * 0.92f);
            peakHoldUntilMs = peakHoldValue > target
                ? holdNow + peakHoldSeconds * 100.0 : 0.0;
            repaint();
        }
    }
}

void MxMeterBar::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}
}
