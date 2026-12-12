#include "MxGrMeter.h"

#include "Fonts.h"
#include "MxLayoutTokens.h"
#include "MxSkinManager.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace mx
{
namespace
{
constexpr float grRangeDb = 24.0f;
constexpr int scaleWidth = 28;
constexpr int meterTop = 13;
constexpr int meterBottomInset = 28;
constexpr int barWidth = 12;

juce::Rectangle<float> meterBoundsFor (juce::Rectangle<float> bounds, bool linked, int index)
{
    const auto top = bounds.getY() + static_cast<float> (meterTop);
    const auto bottom = bounds.getBottom() - static_cast<float> (meterBottomInset);
    const auto height = juce::jmax (0.0f, bottom - top);
    const auto availableWidth = bounds.getWidth() - static_cast<float> (scaleWidth);
    if (linked)
        return { bounds.getX() + static_cast<float> (scaleWidth)
                     + (availableWidth - static_cast<float> (barWidth)) * 0.5f,
                 top, static_cast<float> (barWidth), height };

    constexpr float gap = 7.0f;
    const auto total = static_cast<float> (barWidth * 2) + gap;
    const auto start = bounds.getX() + static_cast<float> (scaleWidth)
                     + (availableWidth - total) * 0.5f;
    return { start + static_cast<float> (index) * (barWidth + gap),
             top, static_cast<float> (barWidth), height };
}
}

MxGrMeter::MxGrMeter()
    : skin (MxSkin::current())
{
    setName ("mx_gr_meter");
    setInterceptsMouseClicks (false, false);
    lastUpdateMs = juce::Time::getMillisecondCounterHiRes();
    MxSkinManager::getInstance().addChangeListener (this);
    startTimerHz (30);
}

MxGrMeter::~MxGrMeter()
{
    stopTimer();
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxGrMeter::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildStaticCache();
    repaint();
}

void MxGrMeter::setGainReductionDb (float leftDb, float rightDb) noexcept
{
    targetLeftDb.store (juce::jlimit (0.0f, grRangeDb, std::abs (leftDb)),
                        std::memory_order_relaxed);
    targetRightDb.store (juce::jlimit (0.0f, grRangeDb, std::abs (rightDb)),
                         std::memory_order_relaxed);
}

void MxGrMeter::setLinked (bool shouldBeLinked)
{
    if (linked == shouldBeLinked)
        return;
    linked = shouldBeLinked;
    rebuildStaticCache();
    repaint();
}

float MxGrMeter::getGainReductionDb (int channel) const noexcept
{
    return channel <= 0 ? targetLeftDb.load (std::memory_order_relaxed)
                        : targetRightDb.load (std::memory_order_relaxed);
}

void MxGrMeter::paint (juce::Graphics& graphics)
{
    if (staticCache.isValid())
        graphics.drawImage (staticCache, getLocalBounds().toFloat());

    auto content = getLocalBounds().toFloat().reduced (5.0f);
    const auto drawBar = [&] (int index, float value)
    {
        const auto bounds = meterBoundsFor (content, linked, index);
        const auto fillHeight = bounds.getHeight()
                              * juce::jlimit (0.0f, 1.0f, value / grRangeDb);
        if (fillHeight <= 0.0f)
            return;

        const auto fill = bounds.withHeight (fillHeight);
        graphics.setColour (skin.lavaCoreToken.withAlpha (0.92f));
        graphics.fillRoundedRectangle (fill.reduced (1.0f, 0.0f), 2.0f);
    };

    drawBar (0, displayedLeftDb);
    if (! linked)
        drawBar (1, displayedRightDb);

    const auto readout = linked ? displayedLeftDb
                                : juce::jmax (displayedLeftDb, displayedRightDb);
    const auto readoutText = readout < 0.05f
        ? juce::String ("0.0 dB")
        : "-" + juce::String (readout, 1) + " dB";
    graphics.setColour (skin.textPrimary);
    graphics.setFont (Fonts::mono (Fonts::TextTokens::valueText));
    graphics.drawText (readoutText,
        juce::Rectangle<int> (2, getHeight() - 16, getWidth() - 4, 12),
        juce::Justification::centred, false);
}

void MxGrMeter::resized()
{
    rebuildStaticCache();
}

void MxGrMeter::timerCallback()
{
    if (! isShowing())
        return;

    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto elapsed = static_cast<float> (
        std::clamp ((now - lastUpdateMs) / 1000.0, 0.0, 0.1));
    lastUpdateMs = now;
    constexpr float attackSeconds = 0.01f;
    constexpr float releaseSeconds = 0.30f;
    const auto update = [elapsed] (float target, float current)
    {
        const auto timeConstant = target > current ? attackSeconds : releaseSeconds;
        const auto coefficient = 1.0f - std::exp (-elapsed / timeConstant);
        return current + (target - current) * coefficient;
    };

    const auto left = update (targetLeftDb.load (std::memory_order_relaxed),
                              displayedLeftDb);
    const auto right = update (targetRightDb.load (std::memory_order_relaxed),
                               displayedRightDb);
    if (std::abs (left - displayedLeftDb) > 0.02f
        || std::abs (right - displayedRightDb) > 0.02f)
    {
        displayedLeftDb = left;
        displayedRightDb = right;
        repaint();
    }
}

void MxGrMeter::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxGrMeter::rebuildStaticCache()
{
    if (getWidth() <= 0 || getHeight() <= 0)
    {
        staticCache = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto width = juce::jmax (1, juce::roundToInt (getWidth() * scale));
    const auto height = juce::jmax (1, juce::roundToInt (getHeight() * scale));
    staticCache = juce::Image (juce::Image::ARGB, width, height, true);
    juce::Graphics graphics (staticCache);
    graphics.addTransform (juce::AffineTransform::scale (scale));
    const auto bounds = getLocalBounds().toFloat();

    graphics.setColour (skin.windowBackground.withAlpha (0.96f));
    graphics.fillRoundedRectangle (bounds, 6.0f);
    graphics.setColour (skin.panelBorder);
    graphics.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    auto content = bounds.reduced (5.0f);
    const auto leftBar = meterBoundsFor (content, linked, 0);
    const auto rightBar = meterBoundsFor (content, linked, 1);
    const auto gridLeft = linked ? leftBar.getX() - 10.0f : leftBar.getX() - 4.0f;
    const auto gridRight = linked ? leftBar.getRight() + 10.0f
                                  : rightBar.getRight() + 4.0f;
    for (const int db : { 0, -6, -12, -18, -24 })
    {
        const auto proportion = static_cast<float> (-db) / grRangeDb;
        const auto y = leftBar.getY() + proportion * leftBar.getHeight();
        graphics.setColour (skin.meterScale.withAlpha (db == 0 ? 0.42f : 0.24f));
        graphics.drawLine (gridLeft, y, gridRight, y, db == 0 ? 1.0f : 0.6f);
    }

    graphics.setColour (skin.textSecondary);
    graphics.setFont (Fonts::mono (Fonts::TextTokens::valueText));
    for (const int db : { 0, -10, -20 })
    {
        const auto y = leftBar.getY()
                     + static_cast<float> (-db) / grRangeDb * leftBar.getHeight();
        graphics.drawText (juce::String (db),
            juce::Rectangle<int> (2, juce::roundToInt (y) - 6,
                                  scaleWidth - 5, 12),
            juce::Justification::centredRight, false);
    }

    const auto drawTrack = [&graphics] (juce::Rectangle<float> bar)
    {
        graphics.setColour (juce::Colours::black.withAlpha (0.36f));
        graphics.fillRoundedRectangle (bar, 2.0f);
        graphics.setColour (juce::Colours::white.withAlpha (0.08f));
        graphics.drawRoundedRectangle (bar, 2.0f, 0.7f);
    };
    drawTrack (leftBar);
    if (! linked)
        drawTrack (rightBar);

    graphics.setColour (skin.textSecondary);
    graphics.setFont (Fonts::label (Fonts::TextTokens::minimumText));
    if (linked)
    {
        graphics.drawText ("GR",
            juce::Rectangle<int> (juce::roundToInt (leftBar.getX() - 5.0f),
                                  getHeight() - 28, juce::roundToInt (leftBar.getWidth() + 10.0f),
                                  10),
            juce::Justification::centred, false);
    }
    else
    {
        for (int index = 0; index < 2; ++index)
        {
            const auto bar = index == 0 ? leftBar : rightBar;
            graphics.drawText (index == 0 ? "L" : "R",
                juce::Rectangle<int> (juce::roundToInt (bar.getX() - 4.0f),
                                      getHeight() - 28,
                                      juce::roundToInt (bar.getWidth() + 8.0f), 10),
                juce::Justification::centred, false);
        }
    }
}
}
