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
constexpr float meterAttackSeconds = 0.06f;
constexpr float meterReleaseSeconds = 0.32f;
constexpr double peakHoldDurationMs = 1500.0;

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
        const float rowHeight = std::max (1.0f, (bounds.getHeight()
            - rowGap * static_cast<float> (channelCount - 1))
            / static_cast<float> (channelCount));
        for (int i = 0; i < channelCount; ++i)
        {
            const auto index = static_cast<std::size_t> (i);
            const auto& channel = channels[index];
            const float y = bounds.getY() + static_cast<float> (i) * (rowHeight + rowGap);
            g.setColour (skin.meterScale);
            g.setFont (theme::fontOptions (6.5f));
            g.drawText (channelLabels[index], juce::roundToInt (bounds.getX()),
                        juce::roundToInt (y - 1.0f), 9, juce::roundToInt (rowHeight + 2.0f),
                        juce::Justification::centred, false);

            const juce::Rectangle<float> rail (bounds.getX() + 10.0f, y,
                                                std::max (0.0f, bounds.getWidth() - 11.0f),
                                                rowHeight);
            g.setColour (skin.meterWell);
            g.fillRect (rail);
            g.setColour (skin.rimDark);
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
                const auto gradient = mx::meterFillGradient (
                    skin, { rail.getX(), rail.getCentreY() },
                    { rail.getRight(), rail.getCentreY() }, opacity);
                g.setGradientFill (gradient);
                g.fillRect (fill);
            }

            if (channel.holdDb > meterMinDb)
            {
                const float holdAmount = std::clamp ((channel.holdDb - meterMinDb)
                    / (meterMaxDb - meterMinDb), 0.0f, 1.0f);
                const float holdX = rail.getX() + rail.getWidth() * holdAmount;
                g.setColour (skin.meterScale.withAlpha (0.52f));
                g.fillRect (holdX - 0.5f, rail.getY(), 1.0f, rail.getHeight());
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
    const float clipHeight = detailed ? 4.0f : 3.0f;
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
                                       : std::min (24.0f, bounds.getWidth() * 0.52f);
        leftX = scaleWidth + 2.0f;
        const auto channelGap = detailed ? 3.0f : 2.0f;
        channelWidth = std::min (5.0f, std::max (
            1.0f, (bounds.getWidth() - leftX - channelGap
                   * static_cast<float> (channelCount - 1))
                    / static_cast<float> (channelCount)));
        rightX = leftX + channelWidth + channelGap;

        const float scaleLabelWidth = std::max (1.0f, scaleWidth - 3.0f);
        const float scaleFontHeight = std::clamp (
            scaleLabelWidth * 0.52f, 5.5f, Fonts::TextTokens::valueText);
        g.setFont (Fonts::mono (Fonts::TextTokens::valueText).withHeight (scaleFontHeight));
        g.setColour (skin.meterScale);
        constexpr std::array<int, 11> scaleDb {
            0, -6, -12, -18, -24, -30,
            -36, -42, -48, -54, -60
        };
        for (const int db : scaleDb)
        {
            const float y = dbToY (static_cast<float> (db), meterTop, meterHeight);
            const auto label = db == 0 ? juce::String ("0") : juce::String (db);
            const auto labelY = juce::jlimit (
                0, juce::jmax (0, getHeight() - 12), juce::roundToInt (y - 6.0f));
            g.drawText (label, 0, labelY,
                        juce::roundToInt (scaleWidth - 3.0f), 12,
                        juce::Justification::centredRight, false);
            g.fillRect (scaleWidth - 2.0f, std::round (y), 2.0f, 1.0f);
        }
    }
    else
    {
        const float gap = detailed ? 3.0f : 2.0f;
        channelWidth = std::min (5.0f, std::max (
            1.0f, (bounds.getWidth() - gap * static_cast<float> (channelCount - 1))
                    / static_cast<float> (channelCount)));
        const float totalWidth = channelWidth * static_cast<float> (channelCount)
                               + gap * static_cast<float> (channelCount - 1);
        leftX = (bounds.getWidth() - totalWidth) * 0.5f;
        rightX = leftX + channelWidth + gap;
    }

    const float clipWidth = scope ? channelWidth : std::min (5.0f, channelWidth);
    for (int i = 0; i < channelCount; ++i)
    {
        const auto index = static_cast<std::size_t> (i);
        const float x = i == 0 ? leftX : rightX
            + static_cast<float> (i - 1) * (channelWidth + (detailed ? 3.0f : 2.0f));
        const auto& channel = channels[index];
        g.setColour (channel.clipped ? skin.meterRed : skin.meterWell);
        g.fillRect (x + (channelWidth - clipWidth) * 0.5f, topInset,
                    clipWidth, clipHeight);
        if (channel.clipped)
        {
            g.setColour (skin.meterRed.withAlpha (0.22f));
            g.fillRect (x - 1.0f, topInset - 1.0f, channelWidth + 2.0f, clipHeight + 2.0f);
            g.setColour (skin.meterRed);
            g.fillRect (x + (channelWidth - clipWidth) * 0.5f, topInset,
                        clipWidth, clipHeight);
        }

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

void StereoLevelMeter::drawChannel (juce::Graphics& g, const Channel& channel, float x,
                                    float width, float top, float height)
{
    const juce::Rectangle<float> rail (x, top, width, height);
    g.setColour (skin.meterWell);
    g.fillRect (rail);
    g.setColour (skin.rimDark);
    g.drawRect (rail, 1.0f);

    const float innerWidth = std::max (0.0f, width - 2.0f);
    if (innerWidth > 0.0f)
    {
        const auto levelY = dbToY (channel.levelDb, top, height);
        if (levelY < top + height)
        {
            const float rmsContribution = std::clamp (
                (channel.rmsDb - meterMinDb)
                    / std::max (1.0f, channel.levelDb - meterMinDb),
                0.0f, 1.0f);
            const float opacity = 0.72f + 0.18f * rmsContribution;
            const auto gradient = mx::meterFillGradient (
                skin, { x + width * 0.5f, top + height },
                { x + width * 0.5f, top }, opacity);
            const juce::Rectangle<float> fill (
                x + 1.0f, levelY, innerWidth, top + height - levelY);
            g.setGradientFill (gradient);
            g.fillRoundedRectangle (fill, std::min (1.0f, innerWidth * 0.5f));
        }
    }

    const float holdY = dbToY (channel.holdDb, top, height);
    if (channel.holdDb > meterMinDb)
    {
        const float widthPx = std::min (1.0f, width - 1.0f);
        g.setColour (skin.meterScale.withAlpha (0.52f));
        g.fillRect (x + (width - widthPx) * 0.5f, holdY - 0.5f, widthPx, 1.0f);
    }
}
