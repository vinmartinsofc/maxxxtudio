#include "MxGrHistory.h"

#include "MxSkinManager.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace mx
{
namespace
{
constexpr float plotInset = 2.0f;
constexpr std::array<float, 3> gridLevels { 6.0f, 12.0f, 18.0f };
}

MxGrHistory::MxGrHistory()
    : skin (MxSkin::current())
{
    setName ("mx_gr_history");
    setInterceptsMouseClicks (false, false);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxGrHistory::~MxGrHistory()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxGrHistory::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildStaticCache();
    repaint();
}

void MxGrHistory::pushGainReductionDb (float gainReductionDb)
{
    const auto targetDb = std::isfinite (gainReductionDb)
        ? juce::jlimit (0.0f, grRangeDb, std::abs (gainReductionDb))
        : 0.0f;
    constexpr float elapsedSeconds = 1.0f / 30.0f;
    constexpr float attackSeconds = 0.01f;
    constexpr float releaseSeconds = 0.30f;
    const auto timeConstant = targetDb > displayedDb ? attackSeconds : releaseSeconds;
    const auto coefficient = 1.0f - std::exp (-elapsedSeconds / timeConstant);
    displayedDb += (targetDb - displayedDb) * coefficient;

    samples[static_cast<std::size_t> (nextWriteIndex)] = displayedDb;
    nextWriteIndex = (nextWriteIndex + 1) % historyCapacity;
    sampleCount = juce::jmin (sampleCount + 1, historyCapacity);
    rebuildHistoryCache();
    repaint();
}

float MxGrHistory::getGainReductionDb (int chronologicalIndex) const noexcept
{
    if (chronologicalIndex < 0 || chronologicalIndex >= sampleCount)
        return 0.0f;
    const auto oldestIndex = sampleCount == historyCapacity ? nextWriteIndex : 0;
    const auto index = (oldestIndex + chronologicalIndex) % historyCapacity;
    return samples[static_cast<std::size_t> (index)];
}

void MxGrHistory::paint (juce::Graphics& graphics)
{
    if (staticCache.isValid())
        graphics.drawImage (staticCache, getLocalBounds().toFloat());
    if (historyCache.isValid())
        graphics.drawImage (historyCache, getLocalBounds().toFloat());
}

void MxGrHistory::resized()
{
    rebuildStaticCache();
}

void MxGrHistory::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxGrHistory::rebuildStaticCache()
{
    if (getWidth() <= 0 || getHeight() <= 0)
    {
        staticCache = {};
        historyCache = {};
        plotBounds = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto width = juce::jmax (1, juce::roundToInt (getWidth() * scale));
    const auto height = juce::jmax (1, juce::roundToInt (getHeight() * scale));
    staticCache = juce::Image (juce::Image::ARGB, width, height, true);
    juce::Graphics graphics (staticCache);
    graphics.addTransform (juce::AffineTransform::scale (scale));

    plotBounds = getLocalBounds().toFloat().reduced (plotInset);
    if (plotBounds.isEmpty())
        return;

    for (const auto level : gridLevels)
    {
        const auto y = plotBounds.getY() + level / grRangeDb * plotBounds.getHeight();
        graphics.setColour (skin.meterScale.withAlpha (0.24f));
        graphics.drawLine (plotBounds.getX(), y, plotBounds.getRight(), y, 0.65f);
    }
    graphics.setColour (skin.meterScale.withAlpha (0.34f));
    graphics.drawLine (plotBounds.getX(), plotBounds.getY(),
                       plotBounds.getRight(), plotBounds.getY(), 0.8f);
    graphics.drawLine (plotBounds.getX(), plotBounds.getBottom(),
                       plotBounds.getRight(), plotBounds.getBottom(), 0.8f);
    rebuildHistoryCache();
}

void MxGrHistory::rebuildHistoryCache()
{
    if (getWidth() <= 0 || getHeight() <= 0 || plotBounds.isEmpty())
    {
        historyCache = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto width = juce::jmax (1, juce::roundToInt (getWidth() * scale));
    const auto height = juce::jmax (1, juce::roundToInt (getHeight() * scale));
    if (! historyCache.isValid()
        || historyCache.getWidth() != width
        || historyCache.getHeight() != height)
        historyCache = juce::Image (juce::Image::ARGB, width, height, true);

    {
        juce::Image::BitmapData pixels (historyCache, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < pixels.height; ++y)
            std::memset (pixels.getLinePointer (y), 0,
                         static_cast<std::size_t> (pixels.lineStride));
    }

    juce::Graphics graphics (historyCache);
    graphics.addTransform (juce::AffineTransform::scale (scale));
    if (sampleCount == 0)
        return;
    const auto step = plotBounds.getWidth() / static_cast<float> (historyCapacity - 1);
    const auto firstSlot = historyCapacity - sampleCount;
    const auto firstX = plotBounds.getX() + firstSlot * step;
    const auto lastX = plotBounds.getX() + (historyCapacity - 1) * step;
    const auto yFor = [this] (float value)
    {
        return plotBounds.getY() + value / grRangeDb * plotBounds.getHeight();
    };

    juce::Path fillPath;
    fillPath.startNewSubPath (firstX, plotBounds.getY());
    juce::Path linePath;
    for (int index = 0; index < sampleCount; ++index)
    {
        const auto x = firstX + static_cast<float> (index) * step;
        const auto y = yFor (getGainReductionDb (index));
        if (index == 0)
        {
            fillPath.lineTo (x, y);
            linePath.startNewSubPath (x, y);
        }
        else
        {
            fillPath.lineTo (x, y);
            linePath.lineTo (x, y);
        }
    }

    fillPath.lineTo (lastX, plotBounds.getY());
    fillPath.closeSubPath();
    graphics.setColour (skin.lavaCoreToken.withAlpha (0.30f));
    graphics.fillPath (fillPath);
    if (sampleCount > 1)
    {
        graphics.setColour (skin.lavaCoreToken.withAlpha (0.92f));
        graphics.strokePath (linePath, juce::PathStrokeType (1.5f));
    }
}
}
