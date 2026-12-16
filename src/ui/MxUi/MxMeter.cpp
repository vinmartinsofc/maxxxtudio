#include "MxMeter.h"

#include "Fonts.h"
#include "MxSkinManager.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace mx
{
MxMeter::MxMeter (Mode meterMode)
    : skin (MxSkin::current()),
      mode (meterMode)
{
    MxSkinManager::getInstance().addChangeListener (this);
}

MxMeter::~MxMeter()
{
    stopTimer();
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxMeter::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    staticLayerDirty = true;
    rebuildStaticLayer();
    repaint();
}

void MxMeter::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();
    if (static_cast<juce::uint32> (now - lastClipTimeMs)
        < static_cast<juce::uint32> (lavaClipReleaseMilliseconds))
        return;

    clipLatched = false;
    stopTimer();
    repaint();
}

void MxMeter::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxMeter::setValue (float newValue)
{
    setStereoLevels (newValue, newValue);
}

void MxMeter::setStereoLevels (float left, float right)
{
    leftValue = juce::jlimit (0.0f, 1.0f, left);
    rightValue = juce::jlimit (0.0f, 1.0f, right);
    if (leftValue >= 0.995f || rightValue >= 0.995f)
    {
        clipLatched = true;
        lastClipTimeMs = juce::Time::getMillisecondCounter();
        if (! isTimerRunning())
            startTimerHz (60);
    }
    repaint();
}

void MxMeter::setStereoLevelsWithPeakHold (float left, float right, bool over,
                                           double nowMilliseconds)
{
    setStereoLevelsWithPeakHold (left, right, over, over, over, nowMilliseconds);
}

void MxMeter::setStereoLevelsWithPeakHold (float left, float right, bool leftOver,
                                           bool rightOver, bool holdOver,
                                           double nowMilliseconds)
{
    leftValue = juce::jlimit (0.0f, 1.0f, left);
    rightValue = juce::jlimit (0.0f, 1.0f, right);
    if (! meterMasterReadingsActive)
    {
        meterMasterReadingsActive = true;
        staticLayerDirty = true;
        rebuildStaticLayer();
    }
    meterMasterLeftOver = leftOver;
    meterMasterRightOver = rightOver;
    meterMasterHoldOver = holdOver;
    meterHistory[meterHistoryWritePosition] = {
        nowMilliseconds, leftValue, rightValue
    };
    meterHistoryWritePosition = (meterHistoryWritePosition + 1) % meterHistory.size();
    meterHistoryCount = std::min (meterHistoryCount + 1, meterHistory.size());
    updatePeakHoldMarkers (nowMilliseconds);
    repaint();
}

void MxMeter::resetPeakHoldMarkers()
{
    meterHistoryWritePosition = 0;
    meterHistoryCount = 0;
    leftPeakHoldMarker = 0.0f;
    rightPeakHoldMarker = 0.0f;
    meterMasterLeftOver = false;
    meterMasterRightOver = false;
    meterMasterHoldOver = false;
    repaint();
}

void MxMeter::setThemeTokenStyle (bool shouldUseThemeTokens)
{
    if (themeTokenStyle == shouldUseThemeTokens)
        return;
    themeTokenStyle = shouldUseThemeTokens;
    staticLayerDirty = true;
    rebuildStaticLayer();
    repaint();
}

void MxMeter::setChannelLabelsVisible (bool visible)
{
    channelLabelsVisible = visible;
    staticLayerDirty = true;
    rebuildStaticLayer();
    repaint();
}

void MxMeter::setChannelLabels (const juce::String& left, const juce::String& right)
{
    leftChannelLabel = left;
    rightChannelLabel = right;
    staticLayerDirty = true;
    rebuildStaticLayer();
    repaint();
}

void MxMeter::resized()
{
    staticLayerDirty = true;
    rebuildStaticLayer();
}

void MxMeter::rebuildStaticLayer()
{
    const auto width = getWidth();
    const auto height = getHeight();
    if (width <= 0 || height <= 0)
    {
        staticLayer = {};
        cachedWidth = cachedHeight = 0;
        cachedScaleFactor = 0.0f;
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    if (! staticLayerDirty && staticLayer.isValid()
        && cachedWidth == width && cachedHeight == height
        && cachedScaleFactor == scale)
        return;

    const auto pixelWidth = juce::jmax (1, juce::roundToInt (width * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (height * scale));
    staticLayer = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
    juce::Graphics graphics (staticLayer);
    graphics.addTransform (juce::AffineTransform::scale (scale));
    drawStaticLayer (graphics);
    cachedWidth = width;
    cachedHeight = height;
    cachedScaleFactor = scale;
    staticLayerDirty = false;
}

void MxMeter::drawStaticLayer (juce::Graphics& g)
{
    auto bounds = getLocalBounds().reduced (2);
    if (bounds.isEmpty())
        return;

    g.setColour (skin.meterWell);
    g.fillRoundedRectangle (bounds.toFloat(), 4.0f);
    g.setColour (skin.rimDark.withAlpha (0.90f));
    g.drawRoundedRectangle (bounds.toFloat(), 4.0f, 1.0f);
    g.setColour (skin.rimDark);
    g.drawLine (bounds.getX() + 3.0f, bounds.getY() + 1.0f,
                bounds.getRight() - 3.0f, bounds.getY() + 1.0f, 1.0f);
    g.setColour (skin.rimLight.withAlpha (0.35f));
    g.drawLine (bounds.getX() + 3.0f, bounds.getBottom() - 1.0f,
                bounds.getRight() - 3.0f, bounds.getBottom() - 1.0f, 1.0f);

    auto area = bounds.reduced (4);
    if (area.isEmpty())
        return;

    if (meterMasterReadingsActive)
    {
        const auto leftBar = channelBounds (false);
        const auto rightBar = channelBounds (true);
        const auto leftWell = leftBar.toFloat();
        const auto rightWell = rightBar.toFloat();
        for (const auto well : { leftWell, rightWell })
        {
            g.setColour (skin.rimDark);
            g.fillRoundedRectangle (well, 3.0f);
            g.setColour (skin.meterWell);
            g.fillRoundedRectangle (well.reduced (1.0f), 2.0f);
        }

        const auto labelWidth = juce::jmin (34, juce::jmax (28, area.getWidth() / 5));
        const auto barTop = leftBar.getY();
        const auto barHeight = leftBar.getHeight();
        g.setFont (Fonts::label (11.0f));
        for (int tick = 0; tick <= 16; ++tick)
        {
            const auto proportion = static_cast<float> (tick) / 16.0f;
            const auto y = static_cast<float> (barTop)
                         + proportion * static_cast<float> (barHeight - 1);
            g.setColour (skin.meterScale.withAlpha (tick % 2 == 0 ? 0.35f : 0.20f));
            g.drawHorizontalLine (juce::roundToInt (y),
                                  static_cast<float> (leftBar.getX()),
                                  static_cast<float> (rightBar.getRight()));
            if (tick % 2 == 0)
            {
                g.setColour (skin.meterScale);
                g.drawText (juce::String (-tick * 3),
                            area.getX() + 1, juce::roundToInt (y) - 6,
                            labelWidth - 2, 12, juce::Justification::centredLeft);
            }
        }

        if (channelLabelsVisible)
        {
            g.setColour (skin.textSecondary);
            g.setFont (Fonts::label (11.0f));
            g.drawText (leftChannelLabel, leftBar.getX(), area.getY(),
                        leftBar.getWidth(), 11, juce::Justification::centred);
            g.drawText (rightChannelLabel, rightBar.getX(), area.getY(),
                        rightBar.getWidth(), 11, juce::Justification::centred);
        }
        return;
    }

    if (skin.isLava && ! themeTokenStyle && skin.lavaMeterScaleImage.isValid())
    {
        const auto scaleWidth = juce::jmin (
            36, juce::jmax (22, area.getWidth() * 2 / 3));
        auto scaleBounds = area.removeFromLeft (scaleWidth);
        g.drawImage (skin.lavaMeterScaleImage, scaleBounds.reduced (0, 4).toFloat());
        area.removeFromLeft (2);
    }
    else
    {
        g.setColour (skin.meterScale);
        g.setFont (Fonts::label (10.0f));
        constexpr std::array<const char*, 11> dbLabels {
            "0", "-6", "-12", "-18", "-24", "-30",
            "-36", "-42", "-48", "-54", "-60"
        };
        const auto sideLabelWidth = juce::jmin (24, juce::jmax (10, area.getWidth() / 4));
        for (int index = 0; index < static_cast<int> (dbLabels.size()); ++index)
        {
            const auto proportion = static_cast<float> (index)
                                  / static_cast<float> (dbLabels.size() - 1);
            const auto y = static_cast<float> (area.getY())
                         + proportion * static_cast<float> (area.getHeight());
            const auto labelY = juce::roundToInt (y) - 5;
            if (mode == Mode::stereo)
            {
                g.drawText (dbLabels[index], area.getX() + 1, labelY,
                            sideLabelWidth, 10, juce::Justification::centredLeft);
                g.drawText (dbLabels[index], area.getRight() - sideLabelWidth - 1, labelY,
                            sideLabelWidth, 10, juce::Justification::centredRight);
            }
            else
            {
                g.drawText (dbLabels[index],
                            area.getX() + 3, labelY,
                            juce::jmax (20, area.getWidth() / 4), 10,
                            juce::Justification::centredLeft);
            }
        }
    }

    const auto drawWell = [&] (bool rightChannel)
    {
        const auto tube = channelBounds (rightChannel).toFloat();
        if (tube.isEmpty())
            return;

        if (skin.isLava && ! themeTokenStyle && skin.lavaMeterWellImage.isValid())
        {
            g.drawImage (skin.lavaMeterWellImage, tube);
        }
        else
        {
            g.setColour (skin.rimDark);
            g.fillRoundedRectangle (tube, tube.getWidth() * 0.5f);
            g.setColour (skin.meterWell);
            g.fillRoundedRectangle (
                tube.reduced (1.0f, 0.0f), tube.getWidth() * 0.25f);
        }
    };

    if (mode == Mode::stereo)
    {
        const auto leftBar = channelBounds (false);
        const auto rightBar = channelBounds (true);
        if (channelLabelsVisible)
        {
            constexpr int channelLabelWidth = 8;
            g.setColour (skin.meterScale);
            g.drawText (leftChannelLabel, leftBar.getCentreX() - channelLabelWidth / 2,
                        area.getY(), channelLabelWidth, 9,
                        juce::Justification::centred);
            g.drawText (rightChannelLabel, rightBar.getCentreX() - channelLabelWidth / 2,
                        area.getY(), channelLabelWidth, 9,
                        juce::Justification::centred);
        }
        drawWell (false);
        drawWell (true);
    }
    else
    {
        drawWell (false);
    }
}

void MxMeter::paint (juce::Graphics& g)
{
    if (! staticLayer.isValid())
        return;

    g.drawImage (staticLayer, getLocalBounds().toFloat());
    const auto drawChannel = [&] (bool rightChannel, float value, float holdMarker)
    {
        const auto tube = channelBounds (rightChannel).toFloat();
        if (tube.isEmpty())
            return;

        if (meterMasterReadingsActive)
        {
            constexpr int segmentCount = 32;
            constexpr float segmentGap = 2.0f;
            const auto segmentHeight = juce::jmax (
                1.0f, (tube.getHeight() - segmentGap * (segmentCount - 1))
                          / segmentCount);
            const auto activeSegments = juce::jlimit (
                0, segmentCount, static_cast<int> (std::ceil (
                    value * segmentCount - 1.0e-6f)));
            const auto over = rightChannel ? meterMasterRightOver
                                           : meterMasterLeftOver;
            for (int segment = 0; segment < activeSegments; ++segment)
            {
                const auto y = tube.getBottom() - segmentHeight
                             - segment * (segmentHeight + segmentGap);
                const auto ratio = static_cast<float> (segment + 1) / static_cast<float> (segmentCount);
                auto colour = ratio > 0.94f ? skin.meterRed
                            : ratio > 0.80f ? skin.meterYellow
                                            : skin.meterGreen;
                if (over && segment == segmentCount - 1)
                    colour = skin.meterRed.brighter (0.45f);
                g.setColour (colour);
                g.fillRoundedRectangle (tube.getX() + 1.0f, y,
                                        tube.getWidth() - 2.0f,
                                        segmentHeight, 1.5f);
            }

            if (meterHistoryCount > 0 && holdMarker > 0.0f)
            {
                const auto holdY = juce::jlimit (
                    tube.getY(), tube.getBottom(),
                    tube.getBottom() - tube.getHeight()
                        * juce::jlimit (0.0f, 1.0f, holdMarker));
                g.setColour (meterMasterHoldOver ? skin.meterRed.brighter (0.45f)
                                                 : skin.lavaCoreToken);
                g.fillRect (tube.getX() - 2.0f, holdY - 0.5f,
                            tube.getWidth() + 4.0f, 1.0f);
            }
            return;
        }

        const auto fillHeight = tube.getHeight() * juce::jlimit (0.0f, 1.0f, value);
        if (fillHeight > 0.0f)
        {
            const auto fillBounds = tube.withY (tube.getBottom() - fillHeight)
                                        .withHeight (fillHeight)
                                        .reduced (1.0f, 0.0f);
            if (skin.isLava && ! themeTokenStyle)
            {
                if (skin.lavaMeterFillImage.isValid())
                {
                    const auto& fill = skin.lavaMeterFillImage;
                    const auto sourceHeight = juce::jmax (
                        1, juce::roundToInt (fill.getHeight()
                                              * fillHeight / tube.getHeight()));
                    const auto sourceY = fill.getHeight() - sourceHeight;
                    const auto destinationPixels = fillBounds.toNearestInt();
                    g.drawImage (
                        fill, destinationPixels.getX(), destinationPixels.getY(),
                        destinationPixels.getWidth(), destinationPixels.getHeight(),
                        0, sourceY, fill.getWidth(), sourceHeight);
                }
                else
                {
                    constexpr int segmentCount = 24;
                    constexpr float segmentGap = 1.0f;
                    const auto segmentHeight = juce::jmax (
                        1.0f, (tube.getHeight() - segmentGap * (segmentCount + 1))
                                  / segmentCount);
                    for (int segment = 0; segment < segmentCount; ++segment)
                    {
                        const auto threshold = static_cast<float> (segment + 1)
                                             / segmentCount;
                        if (value < threshold)
                            continue;
                        const auto y = tube.getBottom() - segmentHeight
                                     - segment * (segmentHeight + segmentGap);
                        const auto colour = skin.lavaEmberToken.interpolatedWith (
                            skin.lavaAmberToken,
                            static_cast<float> (segment) / (segmentCount - 1));
                        g.setColour (colour);
                        g.fillRoundedRectangle (
                            tube.getX() + 1.0f, y, tube.getWidth() - 2.0f,
                            segmentHeight, 1.0f);
                    }
                }
            }
            else
            {
                constexpr int segmentCount = 24;
                constexpr float segmentGap = 1.0f;
                const auto segmentHeight = juce::jmax (
                    1.0f, (tube.getHeight() - segmentGap * (segmentCount + 1))
                              / segmentCount);
                for (int segment = 0; segment < segmentCount; ++segment)
                {
                    const auto threshold = static_cast<float> (segment + 1)
                                         / segmentCount;
                    const auto y = tube.getBottom() - segmentHeight
                                 - segment * (segmentHeight + segmentGap);
                    if (value < threshold)
                    {
                        g.setColour (skin.meterSegmentOff.withAlpha (0.55f));
                        g.fillRoundedRectangle (
                            tube.getX() + 1.0f, y, tube.getWidth() - 2.0f,
                            segmentHeight, 1.0f);
                        continue;
                    }
                    const auto colour = threshold > 0.94f ? skin.meterRed
                                      : threshold > 0.80f ? skin.meterYellow
                                                          : skin.meterGreen;
                    g.setColour (colour);
                    g.fillRoundedRectangle (
                        tube.getX() + 1.0f, y, tube.getWidth() - 2.0f,
                        segmentHeight, 1.0f);
                }
            }
        }

        if (skin.isLava && clipLatched)
        {
            g.setColour (skin.lavaClipToken);
            g.fillRect (tube.getX() + 1.0f, tube.getY() + 1.0f,
                        tube.getWidth() - 2.0f, 3.0f);
        }
    };

    if (mode == Mode::stereo)
    {
        drawChannel (false, leftValue, leftPeakHoldMarker);
        drawChannel (true, rightValue, rightPeakHoldMarker);
    }
    else
    {
        drawChannel (false, leftValue, leftPeakHoldMarker);
    }
}

void MxMeter::updatePeakHoldMarkers (double nowMilliseconds)
{
    leftPeakHoldMarker = 0.0f;
    rightPeakHoldMarker = 0.0f;
    const auto oldestTime = nowMilliseconds - peakHoldWindowMilliseconds;
    for (std::size_t offset = 0; offset < meterHistoryCount; ++offset)
    {
        const auto index = (meterHistoryWritePosition + meterHistory.size()
                            - meterHistoryCount + offset) % meterHistory.size();
        const auto& sample = meterHistory[index];
        if (sample.timeMilliseconds < oldestTime
            || sample.timeMilliseconds > nowMilliseconds)
            continue;
        leftPeakHoldMarker = juce::jmax (leftPeakHoldMarker, sample.left);
        rightPeakHoldMarker = juce::jmax (rightPeakHoldMarker, sample.right);
    }
}

juce::Rectangle<int> MxMeter::channelBounds (bool rightChannel) const
{
    auto area = getLocalBounds().reduced (4);
    if (area.isEmpty())
        return {};

    if (skin.isLava && ! themeTokenStyle && skin.lavaMeterScaleImage.isValid())
    {
        const auto scaleWidth = juce::jmin (
            36, juce::jmax (22, area.getWidth() * 2 / 3));
        area.removeFromLeft (scaleWidth + 2);
        const auto channelGap = 2;
        const auto channelWidth = juce::jmax (
            1, juce::jmin (5, (area.getWidth() - channelGap) / 2));
        const auto pairWidth = channelWidth * 2 + channelGap;
        const auto x = area.getCentreX() - pairWidth / 2
                     + (rightChannel ? channelWidth + channelGap : 0);
        return { x, area.getY(), channelWidth, area.getHeight() };
    }

    int channelWidth = juce::jmax (1, juce::jmin (5, area.getWidth()));
    auto x = area.getCentreX() - channelWidth / 2;
    if (meterMasterReadingsActive)
    {
        const auto labelWidth = juce::jmin (34, juce::jmax (28, area.getWidth() / 5));
        const auto bars = area.withTrimmedLeft (labelWidth + 4)
                             .withTrimmedTop (12).withTrimmedBottom (6);
        const auto channelGap = 6;
        channelWidth = juce::jmax (18, (bars.getWidth() - channelGap) / 2);
        const auto pairWidth = channelWidth * 2 + channelGap;
        x = bars.getX() + (bars.getWidth() - pairWidth) / 2
          + (rightChannel ? channelWidth + channelGap : 0);
        return { x, bars.getY(), channelWidth, bars.getHeight() };
    }

    if (mode == Mode::stereo)
    {
        const auto labelWidth = juce::jmin (24, juce::jmax (10, area.getWidth() / 4));
        const auto channelGap = 2;
        const auto channelAreaWidth = area.getWidth() - 2 * labelWidth - 4;
        channelWidth = juce::jmax (1, juce::jmin (
            5, (channelAreaWidth - channelGap) / 2));
        const auto pairWidth = channelWidth * 2 + channelGap;
        x = area.getCentreX() - pairWidth / 2
          + (rightChannel ? channelWidth + channelGap : 0);
    }

    return { x, area.getY(), channelWidth, area.getHeight() };
}
}
