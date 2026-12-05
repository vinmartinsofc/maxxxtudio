#include "StereoLevelMeter.h"

#include "Fonts.h"
#include "Theme.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr float meterMinDb = -60.0f;
constexpr float meterMaxDb = 0.0f;
constexpr float meterAttackSeconds = 0.06f;
constexpr float meterReleaseSeconds = 0.32f;
constexpr double peakHoldDurationMs = 1500.0;

juce::Colour colour (std::uint32_t argb)
{
    return juce::Colour (static_cast<juce::uint32> (argb));
}
}

StereoLevelMeter::StereoLevelMeter (Density meterDensity, bool scaleVisible,
                                    Orientation meterOrientation)
    : density (meterDensity), showScale (scaleVisible), orientation (meterOrientation)
{
    setInterceptsMouseClicks (true, false);
    lastTickMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

void StereoLevelMeter::setLevels (float left, float right)
{
    setLevels (left, right, left, right);
}

void StereoLevelMeter::setLevels (float left, float right, float leftRms, float rightRms)
{
    const std::array<float, 2> levels {
        std::max (0.0f, left), std::max (0.0f, right)
    };
    const std::array<float, 2> rmsLevels {
        std::max (0.0f, leftRms), std::max (0.0f, rightRms)
    };
    for (std::size_t i = 0; i < channels.size(); ++i)
    {
        auto& channel = channels[i];
        channel.targetDb = toDb (levels[i]);
        channel.rmsDb = toDb (rmsLevels[i]);
    }
}

void StereoLevelMeter::setInputLabelVisible (bool visible)
{
    if (showInputLabel != visible)
    {
        showInputLabel = visible;
        repaint();
    }
}

void StereoLevelMeter::resetPeakHold()
{
    for (auto& channel : channels)
    {
        channel.holdDb = channel.levelDb;
        channel.holdUntilMs = juce::Time::getMillisecondCounterHiRes() + peakHoldDurationMs;
    }
    repaint();
}

void StereoLevelMeter::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    if (bounds.isEmpty())
        return;

    if (orientation == Orientation::Horizontal)
    {
        const float rowGap = 1.0f;
        const float rowHeight = std::max (1.0f, (bounds.getHeight() - rowGap) * 0.5f);
        for (std::size_t i = 0; i < channels.size(); ++i)
        {
            const auto& channel = channels[i];
            const float y = bounds.getY() + static_cast<float> (i) * (rowHeight + rowGap);
            g.setColour (colour (0xff858592));
            g.setFont (theme::fontOptions (6.5f));
            g.drawText (i == 0 ? "L" : "R", juce::roundToInt (bounds.getX()),
                        juce::roundToInt (y - 1.0f), 9, juce::roundToInt (rowHeight + 2.0f),
                        juce::Justification::centred, false);

            const juce::Rectangle<float> rail (bounds.getX() + 10.0f, y,
                                                std::max (0.0f, bounds.getWidth() - 11.0f),
                                                rowHeight);
            g.setColour (colour (0xff16161a));
            g.fillRect (rail);
            g.setColour (colour (0xff24242b));
            g.drawRect (rail, 1.0f);

            const float amount = std::clamp ((channel.levelDb - meterMinDb)
                / (meterMaxDb - meterMinDb), 0.0f, 1.0f);
            const float fillWidth = rail.getWidth() * amount;
            const juce::Rectangle<float> fill (rail.getX(), rail.getY(), fillWidth,
                                                rail.getHeight());
            if (! fill.isEmpty())
            {
                const float rmsContribution = std::clamp (
                    (channel.rmsDb - meterMinDb)
                        / std::max (1.0f, channel.levelDb - meterMinDb),
                    0.0f, 1.0f);
                const float opacity = 0.72f + 0.18f * rmsContribution;
                juce::ColourGradient gradient (colourForDb (meterMinDb).withAlpha (opacity),
                    rail.getX(), rail.getCentreY(), colourForDb (meterMaxDb).withAlpha (opacity),
                    rail.getRight(), rail.getCentreY(), false);
                gradient.addColour (0.4, colourForDb (-36.0f).withAlpha (opacity));
                gradient.addColour (0.8, colourForDb (-12.0f).withAlpha (opacity));
                g.setGradientFill (gradient);
                g.fillRoundedRectangle (fill, std::min (1.0f, rowHeight * 0.5f));
            }

            if (channel.holdDb > meterMinDb)
            {
                const float holdAmount = std::clamp ((channel.holdDb - meterMinDb)
                    / (meterMaxDb - meterMinDb), 0.0f, 1.0f);
                const float holdX = rail.getX() + rail.getWidth() * holdAmount;
                g.setColour (colour (0xffc4c4ca).withAlpha (0.52f));
                g.fillRect (holdX - 0.5f, rail.getY(), 1.0f, rail.getHeight());
            }

            if (channel.clipped)
            {
                g.setColour (colour (0xffef4444));
                g.fillRect (rail.getRight() - 2.0f, rail.getY(), 2.0f, rail.getHeight());
            }
        }
        return;
    }

    const bool scope = density == Density::Scope;
    const bool detailed = density != Density::Compact;
    const float topInset = detailed ? 1.0f : 0.0f;
    const float clipHeight = detailed ? 4.0f : 3.0f;
    const float labelHeight = detailed ? 10.0f : 8.0f;
    const float labelsY = topInset + clipHeight;
    const float meterTop = labelsY + labelHeight;
    const float bottomInset = detailed ? 1.0f : 7.0f;
    const float meterHeight = std::max (1.0f, bounds.getBottom() - bottomInset - meterTop);

    float leftX = 0.0f;
    float rightX = 0.0f;
    float channelWidth = 0.0f;
    if (detailed && showScale)
    {
        const float scaleWidth = scope ? std::min (42.0f, bounds.getWidth() * 0.34f)
                                       : std::min (24.0f, bounds.getWidth() * 0.52f);
        leftX = scaleWidth + 2.0f;
        channelWidth = scope
            ? std::max (12.0f, (bounds.getWidth() - leftX - 3.0f) * 0.5f)
            : std::min (6.0f, std::max (2.0f, (bounds.getWidth() - leftX - 3.0f) * 0.5f));
        rightX = leftX + channelWidth + 3.0f;

        g.setFont (Fonts::mono (scope ? 10.0f : 8.5f));
        g.setColour (colour (0xff6e6e7a));
        constexpr std::array<int, 5> scaleDb { 0, -6, -12, -18, -24 };
        for (const int db : scaleDb)
        {
            const float y = dbToY (static_cast<float> (db), meterTop, meterHeight);
            const auto label = db == 0 ? juce::String ("0") : juce::String (db);
            g.drawText (label, 0, juce::roundToInt (y - 5.0f),
                        juce::roundToInt (scaleWidth - 3.0f), 10,
                        juce::Justification::centredRight, false);
            g.fillRect (scaleWidth - 2.0f, std::round (y), 2.0f, 1.0f);
        }
    }
    else
    {
        const float gap = detailed ? 3.0f : 2.0f;
        channelWidth = std::min (detailed ? 7.0f : 4.0f,
                                 std::max (1.0f, (bounds.getWidth() - gap) * 0.5f));
        const float totalWidth = channelWidth * 2.0f + gap;
        leftX = (bounds.getWidth() - totalWidth) * 0.5f;
        rightX = leftX + channelWidth + gap;
    }

    const float clipWidth = scope ? channelWidth : std::min (5.0f, channelWidth);
    for (std::size_t i = 0; i < channels.size(); ++i)
    {
        const float x = i == 0 ? leftX : rightX;
        const auto& channel = channels[i];
        g.setColour (channel.clipped ? colour (0xffef4444) : colour (0xff2a1618));
        g.fillRect (x + (channelWidth - clipWidth) * 0.5f, topInset,
                    clipWidth, clipHeight);
        if (channel.clipped)
        {
            g.setColour (colour (0xffef4444).withAlpha (0.22f));
            g.fillRect (x - 1.0f, topInset - 1.0f, channelWidth + 2.0f, clipHeight + 2.0f);
            g.setColour (colour (0xffef4444));
            g.fillRect (x + (channelWidth - clipWidth) * 0.5f, topInset,
                        clipWidth, clipHeight);
        }

        if (! (showInputLabel && ! detailed))
        {
            g.setColour (colour (0xff858592));
            g.setFont (theme::fontOptions (scope ? 10.0f : detailed ? 9.0f : 6.5f));
            g.drawText (i == 0 ? "L" : "R", juce::roundToInt (x),
                        juce::roundToInt (labelsY), juce::roundToInt (channelWidth),
                        juce::roundToInt (labelHeight), juce::Justification::centred, false);
        }

        drawChannel (g, channel, x, channelWidth, meterTop, meterHeight);
    }

    if (showInputLabel && ! detailed)
    {
        g.setColour (colour (0xff858592));
        g.setFont (theme::fontOptions (6.5f));
        g.drawText ("IN", getLocalBounds().withY (juce::roundToInt (labelsY))
                                         .withHeight (juce::roundToInt (labelHeight)),
                    juce::Justification::centred, false);
    }
}

void StereoLevelMeter::mouseDown (const juce::MouseEvent&)
{
    resetPeakHold();
    if (onReset)
        onReset();
}

void StereoLevelMeter::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float elapsedSeconds = static_cast<float> (
        std::clamp ((now - lastTickMs) / 1000.0, 0.0, 0.1));
    lastTickMs = now;
    bool changed = false;

    for (auto& channel : channels)
    {
        const float previousLevel = channel.levelDb;
        const float previousHold = channel.holdDb;
        const float currentGain = std::pow (10.0f, channel.levelDb / 20.0f);
        const float targetGain = std::pow (10.0f, channel.targetDb / 20.0f);
        const float timeConstant = targetGain > currentGain
            ? meterAttackSeconds : meterReleaseSeconds;
        const float smoothing = 1.0f - std::exp (-elapsedSeconds / timeConstant);
        channel.levelDb = toDb (currentGain + (targetGain - currentGain) * smoothing);

        if (channel.targetDb > channel.holdDb)
        {
            channel.holdDb = channel.targetDb;
            channel.holdUntilMs = now + peakHoldDurationMs;
        }
        else if (now >= channel.holdUntilMs)
        {
            channel.holdDb = std::max (channel.levelDb,
                channel.holdDb - 26.0f * elapsedSeconds);
        }
        const bool clippedNow = channel.targetDb >= 0.0f;
        changed |= channel.clipped != clippedNow;
        channel.clipped = clippedNow;
        changed |= std::abs (channel.levelDb - previousLevel) >= 0.25f
                || std::abs (channel.holdDb - previousHold) >= 0.25f;
    }

    if (changed)
        repaint();
}

float StereoLevelMeter::toDb (float gain)
{
    return gain > 0.000001f
        ? std::clamp (20.0f * std::log10 (gain), meterMinDb, 6.0f)
        : meterMinDb;
}

float StereoLevelMeter::dbToY (float db, float top, float height)
{
    const float amount = std::clamp ((db - meterMinDb) / (meterMaxDb - meterMinDb), 0.0f, 1.0f);
    return top + (1.0f - amount) * height;
}

juce::Colour StereoLevelMeter::colourForDb (float db)
{
    const auto cyanLow = colour (0xff256d8a);
    const auto cyanHigh = colour (0xff3194a6);
    const auto greenLow = colour (0xff438b68);
    const auto greenHigh = colour (0xff72a86c);
    const auto yellow = colour (0xffd9bb56);
    const auto amber = colour (0xffe1c15e);

    if (db < -36.0f)
        return cyanLow.interpolatedWith (cyanHigh,
            std::clamp ((db + 60.0f) / 24.0f, 0.0f, 1.0f));
    if (db < -12.0f)
        return greenLow.interpolatedWith (greenHigh,
            std::clamp ((db + 36.0f) / 24.0f, 0.0f, 1.0f));
    return yellow.interpolatedWith (amber,
        std::clamp ((db + 12.0f) / 12.0f, 0.0f, 1.0f));
}

void StereoLevelMeter::drawChannel (juce::Graphics& g, const Channel& channel, float x,
                                    float width, float top, float height)
{
    const juce::Rectangle<float> rail (x, top, width, height);
    g.setColour (colour (0xff16161a));
    g.fillRect (rail);
    g.setColour (colour (0xff24242b));
    g.drawRect (rail, 1.0f);

    const float innerWidth = std::max (0.0f, width - 2.0f);
    const float levelY = dbToY (channel.levelDb, top, height);
    const juce::Rectangle<float> fill (x + 1.0f, levelY, innerWidth,
                                       std::max (0.0f, top + height - levelY));
    if (! fill.isEmpty())
    {
        const float rmsContribution = std::clamp (
            (channel.rmsDb - meterMinDb) / std::max (1.0f, channel.levelDb - meterMinDb),
            0.0f, 1.0f);
        const float opacity = 0.72f + 0.18f * rmsContribution;
        juce::ColourGradient gradient (colourForDb (meterMinDb).withAlpha (opacity),
                                       fill.getCentreX(), top + height,
                                       colourForDb (meterMaxDb).withAlpha (opacity),
                                       fill.getCentreX(), top, false);
        gradient.addColour (0.4, colourForDb (-36.0f).withAlpha (opacity));
        gradient.addColour (0.8, colourForDb (-12.0f).withAlpha (opacity));
        g.setGradientFill (gradient);
        g.fillRoundedRectangle (fill, std::min (1.0f, innerWidth * 0.5f));
    }

    const float holdY = dbToY (channel.holdDb, top, height);
    if (channel.holdDb > meterMinDb)
    {
        const float widthPx = std::min (1.0f, width - 1.0f);
        g.setColour (colour (0xffc4c4ca).withAlpha (0.52f));
        g.fillRect (x + (width - widthPx) * 0.5f, holdY - 0.5f, widthPx, 1.0f);
    }
}
