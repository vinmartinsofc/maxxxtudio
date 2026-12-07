#include "MxMeterBar.h"

#include "MxSkinManager.h"
#include <cmath>
#include <utility>

namespace mx
{
MxMeterBar::MxMeterBar()
    : skin (MxSkin::current())
{
    setSize (preferredWidth(), 100);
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

    graphics.setColour (skin.meterWell);
    graphics.fillRoundedRectangle (bounds, bounds.getWidth() * 0.5f);

    if (displayedValue <= 0.0f)
        return;

    const auto activeHeight = bounds.getHeight() * displayedValue;
    auto activeBounds = bounds.withY (bounds.getBottom() - activeHeight)
                          .withHeight (activeHeight);
    const auto gradientStart = activeBounds.getBottom();
    const auto gradientEnd = bounds.getY();
    juce::ColourGradient gradient (skin.meterGreen, bounds.getCentreX(), gradientStart,
                                   skin.meterRed, bounds.getCentreX(), gradientEnd, false);
    gradient.addColour (0.78, skin.meterYellow);
    graphics.setGradientFill (gradient);
    graphics.fillRoundedRectangle (activeBounds, bounds.getWidth() * 0.5f);
}

void MxMeterBar::timerCallback()
{
    if (! isShowing())
        return;

    const auto nextValue = targetValue.load (std::memory_order_relaxed);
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
