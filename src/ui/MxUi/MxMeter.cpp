#include "MxMeter.h"

#include "Fonts.h"
#include "MxSkinManager.h"
#include <array>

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
    if (! skin.isLava)
    {
        clipLatched = false;
        stopTimer();
    }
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
    if (skin.isLava && (leftValue >= 0.995f || rightValue >= 0.995f))
    {
        clipLatched = true;
        lastClipTimeMs = juce::Time::getMillisecondCounter();
        if (! isTimerRunning())
            startTimerHz (60);
    }
    repaint();
}

void MxMeter::setChannelLabelsVisible (bool visible)
{
    channelLabelsVisible = visible;
    repaint();
}

void MxMeter::paint (juce::Graphics& g)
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

    if (skin.isLava && skin.lavaMeterScaleImage.isValid())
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

    const auto drawChannel = [&] (bool rightChannel, float value)
    {
        const auto tube = channelBounds (rightChannel).toFloat();
        if (tube.isEmpty())
            return;

        if (skin.isLava && skin.lavaMeterWellImage.isValid())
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

        const auto fillHeight = tube.getHeight() * juce::jlimit (0.0f, 1.0f, value);
        if (fillHeight <= 0.0f)
        {
            if (skin.isLava && clipLatched)
            {
                g.setColour (skin.lavaClipToken);
                g.fillRect (tube.getX() + 1.0f, tube.getY() + 1.0f,
                            tube.getWidth() - 2.0f, 3.0f);
            }
            return;
        }

        const auto fillBounds = tube.withY (tube.getBottom() - fillHeight)
                                    .withHeight (fillHeight)
                                    .reduced (1.0f, 0.0f);
        if (skin.isLava)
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
                const auto segmentGap = 1.0f;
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

            if (clipLatched)
            {
                g.setColour (skin.lavaClipToken);
                g.fillRect (tube.getX() + 1.0f, tube.getY() + 1.0f,
                            tube.getWidth() - 2.0f, 3.0f);
            }
            return;
        }

        const auto gradient = meterFillGradient (
            skin, { tube.getCentreX(), tube.getBottom() },
            { tube.getCentreX(), tube.getY() });
        g.setGradientFill (gradient);
        g.fillRoundedRectangle (fillBounds,
                                juce::jmin (1.5f, fillBounds.getWidth() * 0.5f));
    };

    if (mode == Mode::stereo)
    {
        const auto leftBar = channelBounds (false);
        const auto rightBar = channelBounds (true);
        if (channelLabelsVisible)
        {
            constexpr int channelLabelWidth = 8;
            g.setColour (skin.meterScale);
            g.drawText ("L", leftBar.getCentreX() - channelLabelWidth / 2,
                        area.getY(), channelLabelWidth, 9,
                        juce::Justification::centred);
            g.drawText ("R", rightBar.getCentreX() - channelLabelWidth / 2,
                        area.getY(), channelLabelWidth, 9,
                        juce::Justification::centred);
        }
        drawChannel (false, leftValue);
        drawChannel (true, rightValue);
    }
    else
    {
        drawChannel (false, leftValue);
    }
}

juce::Rectangle<int> MxMeter::channelBounds (bool rightChannel) const
{
    auto area = getLocalBounds().reduced (4);
    if (area.isEmpty())
        return {};

    if (skin.isLava && skin.lavaMeterScaleImage.isValid())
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
