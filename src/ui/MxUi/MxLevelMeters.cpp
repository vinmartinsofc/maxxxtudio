#include "MxLevelMeters.h"

#include "Fonts.h"
#include "MxSkinManager.h"

#include <cmath>
#include <utility>

namespace mx
{
namespace
{
constexpr float scaleWidth = 25.0f;
constexpr float topInset = 12.0f;
constexpr float bottomInset = 27.0f;
constexpr float barWidth = 13.0f;
constexpr float barGap = 9.0f;
constexpr float sampleIntervalSeconds = 1.0f / 30.0f;
constexpr float attackSeconds = 0.01f;
constexpr float releaseSeconds = 0.30f;
}

MxLevelMeters::MxLevelMeters()
    : skin (MxSkin::current())
{
    setName ("mx_level_meters");
    setInterceptsMouseClicks (false, false);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxLevelMeters::~MxLevelMeters()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxLevelMeters::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildStaticCache();
    repaint();
}

void MxLevelMeters::setLevels (float inputPeak, float wetPeak)
{
    const auto update = [] (float current, float target)
    {
        const auto timeConstant = target > current ? attackSeconds : releaseSeconds;
        const auto coefficient = 1.0f - std::exp (-sampleIntervalSeconds / timeConstant);
        return current + (target - current) * coefficient;
    };
    const auto nextInput = update (inputLevelDb, peakToDb (inputPeak));
    const auto nextWet = update (wetLevelDb, peakToDb (wetPeak));
    if (std::abs (nextInput - inputLevelDb) > 0.02f
        || std::abs (nextWet - wetLevelDb) > 0.02f)
    {
        inputLevelDb = nextInput;
        wetLevelDb = nextWet;
        repaint();
    }
}

void MxLevelMeters::paint (juce::Graphics& graphics)
{
    if (staticCache.isValid())
        graphics.drawImage (staticCache, getLocalBounds().toFloat());

    const auto top = topInset;
    const auto bottom = static_cast<float> (getHeight()) - bottomInset;
    const auto height = juce::jmax (0.0f, bottom - top);
    const auto totalBarWidth = barWidth * 2.0f + barGap;
    const auto startX = scaleWidth + (getWidth() - scaleWidth - totalBarWidth) * 0.5f;
    const auto drawBar = [&] (float x, float levelDb, juce::Colour colour)
    {
        const juce::Rectangle<float> bounds (x, top, barWidth, height);
        const auto proportion = juce::jlimit (
            0.0f, 1.0f, (levelDb + meterRangeDb) / meterRangeDb);
        const auto fillHeight = height * proportion;
        if (fillHeight <= 0.0f)
            return;
        graphics.setColour (colour.withAlpha (0.92f));
        graphics.fillRoundedRectangle (
            { x + 1.0f, bottom - fillHeight, barWidth - 2.0f, fillHeight }, 2.0f);
    };
    drawBar (startX, inputLevelDb, skin.lavaCoreToken);
    drawBar (startX + barWidth + barGap, wetLevelDb, skin.lavaAmberToken);
}

void MxLevelMeters::resized()
{
    rebuildStaticCache();
}

void MxLevelMeters::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

float MxLevelMeters::peakToDb (float peak) noexcept
{
    if (! std::isfinite (peak))
        return -meterRangeDb;
    return juce::jlimit (-meterRangeDb, 0.0f,
                         peak > 0.0f ? 20.0f * std::log10 (peak) : -meterRangeDb);
}

void MxLevelMeters::rebuildStaticCache()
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

    const auto top = topInset;
    const auto bottom = static_cast<float> (getHeight()) - bottomInset;
    const auto barHeight = juce::jmax (0.0f, bottom - top);
    const auto totalBarWidth = barWidth * 2.0f + barGap;
    const auto startX = scaleWidth + (getWidth() - scaleWidth - totalBarWidth) * 0.5f;
    const auto gridLeft = startX - 4.0f;
    const auto gridRight = startX + totalBarWidth + 4.0f;
    graphics.setFont (Fonts::mono (Fonts::TextTokens::minimumText));
    for (const auto db : { 0, -20, -40, -60 })
    {
        const auto y = top + static_cast<float> (-db) / meterRangeDb * barHeight;
        graphics.setColour (skin.meterScale.withAlpha (db == 0 ? 0.40f : 0.24f));
        graphics.drawLine (gridLeft, y, gridRight, y, db == 0 ? 0.8f : 0.6f);
        if (db != -60)
        {
            graphics.setColour (skin.textSecondary);
            graphics.drawText (juce::String (db),
                juce::Rectangle<int> (1, juce::roundToInt (y - 5.0f),
                                      juce::roundToInt (scaleWidth - 4.0f), 10),
                juce::Justification::centredRight, false);
        }
    }

    const juce::Rectangle<float> leftBar (startX, top, barWidth, barHeight);
    const juce::Rectangle<float> rightBar (
        startX + barWidth + barGap, top, barWidth, barHeight);
    const auto drawTrack = [&graphics] (juce::Rectangle<float> bar)
    {
        graphics.setColour (juce::Colours::black.withAlpha (0.36f));
        graphics.fillRoundedRectangle (bar, 2.0f);
        graphics.setColour (juce::Colours::white.withAlpha (0.08f));
        graphics.drawRoundedRectangle (bar, 2.0f, 0.7f);
    };
    drawTrack (leftBar);
    drawTrack (rightBar);
    graphics.setColour (skin.textSecondary);
    graphics.setFont (Fonts::label (Fonts::TextTokens::minimumText));
    graphics.drawText ("IN",
        juce::Rectangle<int> (juce::roundToInt (leftBar.getX() - 3.0f),
                              getHeight() - 24, juce::roundToInt (barWidth + 6.0f), 10),
        juce::Justification::centred, false);
    graphics.drawText ("WET",
        juce::Rectangle<int> (juce::roundToInt (rightBar.getX() - 5.0f),
                              getHeight() - 24, juce::roundToInt (barWidth + 10.0f), 10),
        juce::Justification::centred, false);
}
}
