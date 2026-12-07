#include "MxMeterBar.h"

#include "MxSkinManager.h"
#include <algorithm>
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

void MxMeterBar::paint (juce::Graphics& graphics)
{
    auto bounds = getLocalBounds().toFloat();
    if (bounds.isEmpty())
        return;

    constexpr float tubeWidth = 5.0f;
    const auto tube = bounds.withWidth (juce::jmin (tubeWidth, bounds.getWidth()))
                        .withX (bounds.getCentreX()
                                - juce::jmin (tubeWidth, bounds.getWidth()) * 0.5f);
    graphics.setColour (skin.meterWell);
    graphics.fillRoundedRectangle (tube, tube.getWidth() * 0.5f);

    const auto fillHeight = tube.getHeight() * displayedValue;
    if (fillHeight > 0.0f)
    {
        const auto fillBounds = tube.withY (tube.getBottom() - fillHeight)
                                    .withHeight (fillHeight)
                                    .reduced (1.0f, 0.0f);
        const auto gradient = meterFillGradient (
            skin, { tube.getCentreX(), tube.getBottom() },
            { tube.getCentreX(), tube.getY() });
        graphics.setGradientFill (gradient);
        graphics.fillRoundedRectangle (
            fillBounds, juce::jmin (fillBounds.getWidth() * 0.5f,
                                    fillBounds.getHeight() * 0.5f));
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
    setSkin (MxSkin::current (preferredWidth(), 256, getDesktopScaleFactor()));
}
}
