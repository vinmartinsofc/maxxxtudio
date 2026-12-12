#include "MxGrRing.h"

#include "MxKnob.h"
#include "MxSkinManager.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace mx
{
namespace
{
constexpr float maximumGainReductionDb = 24.0f;
constexpr float ringStroke = 3.0f;
}

MxGrRing::MxGrRing()
    : skin (MxSkin::current())
{
    setName ("mx_gr_ring");
    setInterceptsMouseClicks (false, false);
    lastUpdateMs = juce::Time::getMillisecondCounterHiRes();
    MxSkinManager::getInstance().addChangeListener (this);
    startTimerHz (30);
}

MxGrRing::~MxGrRing()
{
    stopTimer();
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxGrRing::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildTrackCache();
    repaint();
}

void MxGrRing::setGainReductionDb (float value) noexcept
{
    const auto bounded = juce::jlimit (0.0f, maximumGainReductionDb, value);
    targetGainReductionDb.store (bounded, std::memory_order_relaxed);
}

void MxGrRing::paint (juce::Graphics& graphics)
{
    if (trackCache.isValid())
        graphics.drawImage (trackCache, getLocalBounds().toFloat());

    const auto centre = getLocalBounds().toFloat().getCentre();
    const auto radius = juce::jmin (getWidth(), getHeight()) * 0.5f - 3.0f;
    const auto proportion = displayedGainReductionDb / maximumGainReductionDb;
    if (proportion <= 0.0001f)
        return;

    const auto activeArc = detail::knobValueArcPath (
        centre, radius, 1.0f - proportion, 1.0f);
    graphics.setColour (skin.lavaCoreToken);
    graphics.strokePath (activeArc, juce::PathStrokeType (
        ringStroke, juce::PathStrokeType::curved,
        juce::PathStrokeType::rounded));
}

void MxGrRing::resized()
{
    rebuildTrackCache();
}

void MxGrRing::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxGrRing::timerCallback()
{
    if (! isShowing())
        return;

    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto elapsed = static_cast<float> (
        std::clamp ((now - lastUpdateMs) / 1000.0, 0.0, 0.1));
    lastUpdateMs = now;
    const auto target = targetGainReductionDb.load (std::memory_order_relaxed);
    constexpr float attackSeconds = 0.01f;
    constexpr float releaseSeconds = 0.30f;
    const auto timeConstant = target > displayedGainReductionDb
        ? attackSeconds : releaseSeconds;
    const auto smoothing = 1.0f - std::exp (-elapsed / timeConstant);
    const auto next = displayedGainReductionDb
                    + (target - displayedGainReductionDb) * smoothing;
    if (std::abs (next - displayedGainReductionDb) > 0.02f)
    {
        displayedGainReductionDb = next;
        repaint();
    }
}

void MxGrRing::rebuildTrackCache()
{
    if (getWidth() <= 0 || getHeight() <= 0)
    {
        trackCache = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto width = juce::jmax (1, juce::roundToInt (getWidth() * scale));
    const auto height = juce::jmax (1, juce::roundToInt (getHeight() * scale));
    trackCache = juce::Image (juce::Image::ARGB, width, height, true);
    juce::Graphics graphics (trackCache);
    graphics.addTransform (juce::AffineTransform::scale (scale));

    const auto centre = getLocalBounds().toFloat().getCentre();
    const auto radius = juce::jmin (getWidth(), getHeight()) * 0.5f - 3.0f;
    const auto track = detail::knobValueArcPath (centre, radius, 1.0f);
    graphics.setColour (skin.lavaCoreToken.withAlpha (0.14f));
    graphics.strokePath (track, juce::PathStrokeType (
        ringStroke, juce::PathStrokeType::curved,
        juce::PathStrokeType::rounded));
}
}
