#include "StereoLevelMeter.h"

#include "Fonts.h"
#include "MxSkinManager.h"
#include "Theme.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr float meterMinDb = -60.0f;
constexpr float meterMaxDb = 0.0f;
constexpr float meterAttackSeconds = 0.004f;
constexpr float meterReleaseSeconds = 0.30f;
constexpr double peakHoldDurationMs = 1500.0;
constexpr double clipHoldDurationMs = 2500.0;

}

StereoLevelMeter::StereoLevelMeter (Density meterDensity, bool scaleVisible,
                                    Orientation meterOrientation)
    : density (meterDensity), showScale (scaleVisible), orientation (meterOrientation),
      skin (mx::MxSkin::currentAppTheme())
{
    setInterceptsMouseClicks (true, false);
    lastTickMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
    mx::MxSkinManager::getInstance().addChangeListener (this);
}

StereoLevelMeter::~StereoLevelMeter()
{
    mx::MxSkinManager::getInstance().removeChangeListener (this);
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
        if (levels[i] > 1.0f)
        {
            channel.clipTriggerPending = true;
        }
    }
}

void StereoLevelMeter::setChannelCount (int count)
{
    const auto boundedCount = juce::jlimit (1, static_cast<int> (channels.size()), count);
    if (channelCount != boundedCount)
    {
        channelCount = boundedCount;
        repaint();
    }
}

void StereoLevelMeter::setOrientation (Orientation newOrientation)
{
    if (orientation != newOrientation)
    {
        orientation = newOrientation;
        repaint();
    }
}

void StereoLevelMeter::setChannelLabel (int channel, juce::String label)
{
    if (channel < 0 || channel >= static_cast<int> (channelLabels.size()))
        return;

    channelLabels[static_cast<std::size_t> (channel)] = std::move (label);
    repaint();
}

void StereoLevelMeter::setInputLabelVisible (bool visible)
{
    if (showInputLabel != visible)
    {
        showInputLabel = visible;
        repaint();
    }
}

void StereoLevelMeter::changeListenerCallback (juce::ChangeBroadcaster*)
{
    skin = mx::MxSkin::currentAppTheme (juce::jmax (1, getWidth()),
                                        juce::jmax (1, getHeight()),
                                        getDesktopScaleFactor());
    repaint();
}

void StereoLevelMeter::resetPeakHold()
{
    for (auto& channel : channels)
    {
        channel.holdDb = channel.levelDb;
        channel.holdUntilMs = juce::Time::getMillisecondCounterHiRes() + peakHoldDurationMs;
        channel.clipHoldUntilMs = 0.0;
        channel.clipTriggerPending = false;
        channel.clipped = false;
        channel.lastPaintedHoldDb = channel.holdDb;
        channel.lastPaintedClipped = false;
    }
    repaint();
}

void StereoLevelMeter::clearClipIndicators()
{
    bool changed = false;
    for (auto& channel : channels)
    {
        changed |= channel.clipped || channel.clipTriggerPending;
        channel.clipped = false;
        channel.clipTriggerPending = false;
        channel.clipHoldUntilMs = 0.0;
        channel.lastPaintedClipped = false;
    }

    if (changed)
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
        const float rowHeight = std::max (1.0f, (bounds.getHeight()
            - rowGap * static_cast<float> (channelCount - 1))
            / static_cast<float> (channelCount));
        for (int i = 0; i < channelCount; ++i)
        {
            const auto index = static_cast<std::size_t> (i);
            const auto& channel = channels[index];
            const float y = bounds.getY() + static_cast<float> (i) * (rowHeight + rowGap);
            g.setColour (skin.meterScale);
            g.setFont (theme::fontOptions (7.5f));
            g.drawText (channelLabels[index], juce::roundToInt (bounds.getX()),
                        juce::roundToInt (y - 1.0f), 12, juce::roundToInt (rowHeight + 2.0f),
                        juce::Justification::centred, false);

            const juce::Rectangle<float> rail (bounds.getX() + 13.0f, y,
                                                std::max (0.0f, bounds.getWidth() - 14.0f),
                                                rowHeight);
            g.setColour (skin.meterWell);
            g.fillRect (rail);
            g.setColour (skin.rimDark);
            g.drawRect (rail, 1.0f);

            if (rail.getWidth() >= 3.0f)
            {
                constexpr float segmentWidth = 3.0f;
                constexpr float segmentGap = 1.0f;
                constexpr float segmentStep = segmentWidth + segmentGap;
                const int segmentCount = std::max (1, static_cast<int> (
                    std::floor ((rail.getWidth() + segmentGap) / segmentStep)));
                const float levelAmount = std::clamp ((channel.levelDb - meterMinDb)
                    / (meterMaxDb - meterMinDb), 0.0f, 1.0f);
                const int litSegmentCount = juce::jlimit (0, segmentCount,
                    static_cast<int> (std::floor (levelAmount * static_cast<float> (segmentCount))));
                const float rmsContribution = std::clamp (
                    (channel.rmsDb - meterMinDb)
                        / std::max (1.0f, channel.levelDb - meterMinDb),
                    0.0f, 1.0f);
                const float litOpacity = 0.72f + 0.18f * rmsContribution;
                const float holdAmount = std::clamp ((channel.holdDb - meterMinDb)
                    / (meterMaxDb - meterMinDb), 0.0f, 1.0f);
                const int holdSegment = juce::jlimit (0, segmentCount - 1,
                    static_cast<int> (std::floor (holdAmount * static_cast<float> (segmentCount))));
                const float segmentHeight = std::max (1.0f, rail.getHeight() - 1.0f);
                const float segmentY = rail.getY() + (rail.getHeight() - segmentHeight) * 0.5f;

                for (int segment = 0; segment < segmentCount; ++segment)
                {
                    const float segmentX = rail.getX() + static_cast<float> (segment) * segmentStep;
                    const juce::Rectangle<float> segmentBounds (
                        segmentX, segmentY, segmentWidth, segmentHeight);
                    g.setColour (skin.meterSegmentOff);
                    g.fillRect (segmentBounds);

                    const float segmentDb = meterMinDb
                        + (static_cast<float> (segment) + 1.0f)
                            * (meterMaxDb - meterMinDb) / static_cast<float> (segmentCount);
                    const auto segmentColour = segmentDb <= -12.0f
                        ? skin.meterGreen
                        : segmentDb <= -3.0f
                            ? skin.meterGreen.interpolatedWith (skin.meterYellow, (segmentDb + 12.0f) / 9.0f)
                            : skin.meterYellow.interpolatedWith (skin.meterRed, (segmentDb + 3.0f) / 3.0f);

                    if (segment < litSegmentCount)
                    {
                        g.setColour (segmentColour.withMultipliedAlpha (litOpacity));
                        g.fillRect (segmentBounds);
                    }
                    else if (channel.holdDb > meterMinDb + 0.05f && segment == holdSegment)
                    {
                        g.setColour (segmentColour.withMultipliedAlpha (0.85f));
                        g.fillRect (segmentBounds);
                    }
                }
            }

            if (channel.clipped)
            {
                g.setColour (skin.meterRed);
                g.fillRect (rail.getRight() - 2.0f, rail.getY(), 2.0f, rail.getHeight());
            }
        }
        return;
    }

    const bool scope = density == Density::Scope;
    const bool detailed = density != Density::Compact;
    const float topInset = detailed ? 1.0f : 0.0f;
    const float clipHeight = detailed ? 6.0f : 3.0f;
    const float labelHeight = 12.0f;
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
                                       : std::min (24.0f, bounds.getWidth() * 0.60f);
        leftX = scaleWidth + 2.0f;
        constexpr float channelGap = 2.0f;
        channelWidth = std::min (6.0f, std::max (
            1.0f, (bounds.getWidth() - leftX - channelGap
                   * static_cast<float> (channelCount - 1))
                    / static_cast<float> (channelCount)));
        rightX = leftX + channelWidth + channelGap;

        const float scaleLabelWidth = std::max (1.0f, scaleWidth - 3.0f);
        const float scaleFontHeight = std::max (11.0f,
            std::min (Fonts::TextTokens::valueText, scaleLabelWidth * 0.6f));
        g.setFont (Fonts::mono (Fonts::TextTokens::valueText).withHeight (scaleFontHeight));
        g.setColour (skin.meterScale);
        constexpr std::array<int, 11> scaleDb {
            0, -6, -12, -18, -24, -30,
            -36, -42, -48, -54, -60
        };
        constexpr int scaleLabelHeight = 11;
        std::array<int, scaleDb.size()> labelY {};
        std::array<bool, scaleDb.size()> showLabel {};
        for (std::size_t i = 0; i < scaleDb.size(); ++i)
        {
            const float y = dbToY (static_cast<float> (scaleDb[i]), meterTop, meterHeight);
            labelY[i] = juce::jlimit (
                0, juce::jmax (0, getHeight() - scaleLabelHeight),
                juce::roundToInt (y - static_cast<float> (scaleLabelHeight) * 0.5f));
            showLabel[i] = scaleDb[i] == 0 || scaleDb[i] == static_cast<int> (meterMinDb);
        }
        if (std::abs (labelY.front() - labelY.back()) < 14)
        {
            labelY.front() = 0;
            labelY.back() = juce::jmax (0, getHeight() - scaleLabelHeight);
        }
        for (std::size_t i = 0; i < scaleDb.size(); ++i)
        {
            if (showLabel[i])
                continue;
            bool spaced = true;
            for (std::size_t previous = 0; previous < scaleDb.size(); ++previous)
                if (showLabel[previous])
                    spaced = spaced
                        && std::abs (labelY[i] - labelY[previous]) >= 14;
            if (spaced)
                showLabel[i] = true;
        }

        for (std::size_t i = 0; i < scaleDb.size(); ++i)
        {
            const int db = scaleDb[i];
            const float y = dbToY (static_cast<float> (db), meterTop, meterHeight);
            if (showLabel[i])
            {
                const auto label = db == 0 ? juce::String ("0") : juce::String (db);
                g.drawText (label, 0, labelY[i],
                        juce::roundToInt (scaleWidth - 3.0f), scaleLabelHeight,
                        juce::Justification::centredRight, false);
            }
            g.fillRect (scaleWidth - 2.0f, std::round (y), 2.0f, 1.0f);
        }
    }
    else
    {
        constexpr float gap = 2.0f;
        channelWidth = std::min (6.0f, std::max (
            1.0f, (bounds.getWidth() - gap * static_cast<float> (channelCount - 1))
                    / static_cast<float> (channelCount)));
        const float totalWidth = channelWidth * static_cast<float> (channelCount)
                               + gap * static_cast<float> (channelCount - 1);
        leftX = (bounds.getWidth() - totalWidth) * 0.5f;
        rightX = leftX + channelWidth + gap;
    }

    const float clipWidth = scope ? channelWidth : std::min (6.0f, channelWidth);
    for (int i = 0; i < channelCount; ++i)
    {
        const auto index = static_cast<std::size_t> (i);
        const float x = i == 0 ? leftX : rightX
            + static_cast<float> (i - 1) * (channelWidth + 2.0f);
        const auto& channel = channels[index];
        g.setColour (channel.clipped ? skin.meterRed : skin.meterSegmentOff);
        g.fillRect (x + (channelWidth - clipWidth) * 0.5f, topInset,
                    clipWidth, clipHeight);
        g.setColour (skin.rimDark);
        g.drawRect (x + (channelWidth - clipWidth) * 0.5f, topInset,
                    clipWidth, clipHeight, 0.75f);

        if (! (showInputLabel && ! detailed) && channelLabels[index].isNotEmpty())
        {
            g.setColour (skin.meterScale);
            const auto font = theme::fontOptions (
                scope ? 10.0f : detailed ? 9.0f : 6.5f);
            g.setFont (font);
            const auto channelLabelWidth = channelLabels[index].length() <= 1
                ? 8 : juce::jmax (8, channelLabels[index].length() * 7);
            const auto labelX = juce::roundToInt (
                x + (channelWidth - static_cast<float> (channelLabelWidth)) * 0.5f);
            g.drawText (channelLabels[index], labelX,
                        juce::roundToInt (labelsY), channelLabelWidth,
                        juce::roundToInt (labelHeight), juce::Justification::centred, false);
        }

        drawChannel (g, channel, x, channelWidth, meterTop, meterHeight);
    }

    if (showInputLabel && ! detailed)
    {
        g.setColour (skin.meterScale);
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
        const float currentGain = channel.levelDb <= meterMinDb
            ? 0.0f : std::pow (10.0f, channel.levelDb / 20.0f);
        const float targetGain = channel.targetDb <= meterMinDb
            ? 0.0f : std::pow (10.0f, channel.targetDb / 20.0f);
        const float timeConstant = targetGain > currentGain
            ? meterAttackSeconds : meterReleaseSeconds;
        const float smoothing = 1.0f - std::exp (-elapsedSeconds / timeConstant);
        channel.levelDb = toDb (currentGain + (targetGain - currentGain) * smoothing);
        if (channel.targetDb <= meterMinDb && channel.levelDb <= meterMinDb + 0.05f)
            channel.levelDb = meterMinDb;

        if (channel.targetDb > channel.holdDb)
        {
            channel.holdDb = channel.targetDb;
            channel.holdUntilMs = now + peakHoldDurationMs;
        }
        else if (now >= channel.holdUntilMs)
        {
            channel.holdDb = std::max (channel.levelDb,
                channel.holdDb - 26.0f * elapsedSeconds);
            if (channel.levelDb <= meterMinDb && channel.holdDb <= meterMinDb + 0.05f)
                channel.holdDb = meterMinDb;
        }
        if (channel.clipTriggerPending)
        {
            channel.clipped = true;
            channel.clipTriggerPending = false;
            channel.clipHoldUntilMs = now + clipHoldDurationMs;
        }
        else if (channel.clipped && now >= channel.clipHoldUntilMs)
        {
            channel.clipped = false;
        }

        const bool levelCleared = channel.levelDb <= meterMinDb
            && channel.lastPaintedLevelDb > meterMinDb;
        const bool holdCleared = channel.holdDb <= meterMinDb
            && channel.lastPaintedHoldDb > meterMinDb;
        changed |= std::abs (channel.levelDb - channel.lastPaintedLevelDb) >= 0.25f
                || std::abs (channel.holdDb - channel.lastPaintedHoldDb) >= 0.25f
                || levelCleared || holdCleared
                || channel.clipped != channel.lastPaintedClipped;
    }

    if (changed)
    {
        for (auto& channel : channels)
        {
            channel.lastPaintedLevelDb = channel.levelDb;
            channel.lastPaintedHoldDb = channel.holdDb;
            channel.lastPaintedClipped = channel.clipped;
        }
        repaint();
    }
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

void StereoLevelMeter::drawChannel (juce::Graphics& g, const Channel& channel, float x,
                                    float width, float top, float height)
{
    const juce::Rectangle<float> rail (x, top, width, height);
    g.setColour (skin.meterWell);
    g.fillRect (rail);
    g.setColour (skin.rimDark);
    g.drawRect (rail, 1.0f);

    if (height < 3.0f)
        return;

    constexpr float segmentHeight = 3.0f;
    constexpr float segmentGap = 1.0f;
    constexpr float segmentStep = segmentHeight + segmentGap;
    const int segmentCount = std::max (1, static_cast<int> (
        std::floor ((height + segmentGap) / segmentStep)));
    const float levelAmount = std::clamp (
        (channel.levelDb - meterMinDb) / (meterMaxDb - meterMinDb), 0.0f, 1.0f);
    const int litSegmentCount = juce::jlimit (0, segmentCount,
        static_cast<int> (std::floor (levelAmount * static_cast<float> (segmentCount))));
    const float rmsContribution = std::clamp (
        (channel.rmsDb - meterMinDb)
            / std::max (1.0f, channel.levelDb - meterMinDb),
        0.0f, 1.0f);
    const float litOpacity = 0.72f + 0.18f * rmsContribution;
    const float holdAmount = std::clamp (
        (channel.holdDb - meterMinDb) / (meterMaxDb - meterMinDb), 0.0f, 1.0f);
    const int holdSegment = juce::jlimit (0, segmentCount - 1,
        static_cast<int> (std::floor (holdAmount * static_cast<float> (segmentCount))));
    const float segmentWidth = std::max (0.0f, width - 1.0f);
    const float segmentX = x + (width - segmentWidth) * 0.5f;

    for (int segment = 0; segment < segmentCount; ++segment)
    {
        const float segmentY = top + height - segmentHeight
                             - static_cast<float> (segment) * segmentStep;
        const juce::Rectangle<float> segmentBounds (
            segmentX, segmentY, segmentWidth, segmentHeight);
        g.setColour (skin.meterSegmentOff);
        g.fillRect (segmentBounds);

        if (segment < litSegmentCount)
        {
            const float segmentDb = meterMinDb
                + (static_cast<float> (segment) + 1.0f)
                    * (meterMaxDb - meterMinDb) / static_cast<float> (segmentCount);
            juce::Colour segmentColour;
            if (segmentDb <= -12.0f)
                segmentColour = skin.meterGreen;
            else if (segmentDb <= -3.0f)
                segmentColour = skin.meterGreen.interpolatedWith (
                    skin.meterYellow, (segmentDb + 12.0f) / 9.0f);
            else
                segmentColour = skin.meterYellow.interpolatedWith (
                    skin.meterRed, (segmentDb + 3.0f) / 3.0f);
            g.setColour (segmentColour.withMultipliedAlpha (litOpacity));
            g.fillRect (segmentBounds);
        }

        if (channel.holdDb > meterMinDb + 0.05f && segment == holdSegment)
        {
            const float segmentDb = meterMinDb
                + (static_cast<float> (segment) + 1.0f)
                    * (meterMaxDb - meterMinDb) / static_cast<float> (segmentCount);
            auto holdColour = segmentDb <= -12.0f ? skin.meterGreen
                : segmentDb <= -3.0f
                    ? skin.meterGreen.interpolatedWith (skin.meterYellow,
                        (segmentDb + 12.0f) / 9.0f)
                    : skin.meterYellow.interpolatedWith (skin.meterRed,
                        (segmentDb + 3.0f) / 3.0f);
            g.setColour (holdColour.brighter (0.25f));
            g.fillRect (segmentBounds);
        }
    }
}
