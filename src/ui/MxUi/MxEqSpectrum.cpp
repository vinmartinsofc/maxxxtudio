#include "MxEqSpectrum.h"

#include "Fonts.h"
#include "MxSkinManager.h"
#include <algorithm>
#include <cmath>

namespace mx
{
namespace
{
constexpr float minimumFrequency = 20.0f;
constexpr float maximumFrequency = 20000.0f;
constexpr float minimumDb = -90.0f;
constexpr float maximumDbRange = 0.0f;
constexpr float peakHoldSeconds = 1.0f;
constexpr float attackTimeSeconds = 0.25f;
constexpr float peakReleaseDbPerSecond = 6.0f;
constexpr float verticalPlotInset = 8.0f;

float yForDb (float db, float height)
{
    const auto normalized = juce::jlimit (0.0f, 1.0f, (db - minimumDb)
                                                            / (maximumDbRange - minimumDb));
    return verticalPlotInset
         + juce::jmax (0.0f, height - 2.0f * verticalPlotInset) * (1.0f - normalized);
}

float yForEqDb (float db, float height)
{
    const auto normalized = juce::jlimit (0.0f, 1.0f, (db + 12.0f) / 24.0f);
    return verticalPlotInset
         + juce::jmax (0.0f, height - 2.0f * verticalPlotInset) * (1.0f - normalized);
}
}

MxEqSpectrum::MxEqSpectrum()
    : skin (MxSkin::current())
{
    preDb.fill (minimumDb);
    postDb.fill (minimumDb);
    prePeakDb.fill (minimumDb);
    postPeakDb.fill (minimumDb);
    combinedPeakDb.fill (minimumDb);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxEqSpectrum::~MxEqSpectrum()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxEqSpectrum::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildGrid();
    repaint();
}

void MxEqSpectrum::setDisplayMode (DisplayMode newMode, bool updateAnalyzerImage)
{
    if (displayMode == newMode)
        return;
    displayMode = newMode;
    for (int column = 0; column < columnCount; ++column)
    {
        const auto index = static_cast<std::size_t> (column);
        combinedPeakDb[index] = displayMode == DisplayMode::preAndPost
            ? std::max (prePeakDb[index], postPeakDb[index])
            : displayMode == DisplayMode::post ? postPeakDb[index] : prePeakDb[index];
    }
    maximumDb = minimumDb;
    for (int column = 0; column < columnCount; ++column)
    {
        const auto index = static_cast<std::size_t> (column);
        const auto level = displayMode == DisplayMode::preAndPost
            ? std::max (preDb[index], postDb[index])
            : displayMode == DisplayMode::post ? postDb[index] : preDb[index];
        maximumDb = std::max (maximumDb, level);
    }
    rebuildGrid();
    if (updateAnalyzerImage)
    {
        rebuildPaths();
        renderAnalyzerImage();
    }
    repaint();
}

void MxEqSpectrum::setDeviceScaleFactor (float scale)
{
    scale = juce::jmax (1.0f, scale);
    if (deviceScaleFactor == scale)
        return;
    deviceScaleFactor = scale;
    rebuildGrid();
}

void MxEqSpectrum::setAnalyzerImage (std::shared_ptr<const juce::Image> image)
{
    analyzerImage = std::move (image);
}

void MxEqSpectrum::setAnalyzerData (const float* preBins, const float* postBins,
                                   int binCount, float sampleRate,
                                   float elapsedSeconds)
{
    addAnalyzerData (preBins, postBins, binCount, sampleRate, elapsedSeconds);
    publishAnalyzerData();
}

bool MxEqSpectrum::addAnalyzerData (const float* preBins, const float* postBins,
                                   int binCount, float sampleRate,
                                   float elapsedSeconds)
{
    if (preBins == nullptr || postBins == nullptr || binCount < 2
        || sampleRate <= 0.0f || getWidth() < 2)
        return false;

    const int nextColumnCount = juce::jlimit (2, maximumColumns,
                                              (getWidth() + 1) / 2 + 1);
    const bool columnCountChanged = columnCount != nextColumnCount;
    columnCount = nextColumnCount;
    const bool preChanged = updateBand (
        preBins, preDb, prePeakDb, prePeakHold, binCount, sampleRate, elapsedSeconds);
    const bool postChanged = updateBand (
        postBins, postDb, postPeakDb, postPeakHold, binCount, sampleRate, elapsedSeconds);
    const bool changed = columnCountChanged || preChanged || postChanged;
    analyzerDataNeedsPublish = analyzerDataNeedsPublish || changed;
    return changed;
}

bool MxEqSpectrum::publishAnalyzerData()
{
    if (! analyzerDataNeedsPublish)
        return false;

    maximumDb = minimumDb;
    for (int column = 0; column < columnCount; ++column)
    {
        const auto index = static_cast<std::size_t> (column);
        const auto level = displayMode == DisplayMode::preAndPost
            ? std::max (preDb[index], postDb[index])
            : displayMode == DisplayMode::post ? postDb[index] : preDb[index];
        maximumDb = std::max (maximumDb, level);
        const auto peak = displayMode == DisplayMode::preAndPost
            ? std::max (prePeakDb[index], postPeakDb[index])
            : displayMode == DisplayMode::post ? postPeakDb[index] : prePeakDb[index];
        combinedPeakDb[index] = peak;
    }
    rebuildPaths();
    renderAnalyzerImage();
    repaint();
    analyzerDataNeedsPublish = false;
    return true;
}

void MxEqSpectrum::resetPeakHold()
{
    prePeakDb = preDb;
    postPeakDb = postDb;
    prePeakHold.fill (0.0f);
    postPeakHold.fill (0.0f);
    rebuildPaths();
    renderAnalyzerImage();
    repaint();
}

void MxEqSpectrum::setGraphSize (int width, int height)
{
    width = juce::jmax (0, width);
    height = juce::jmax (0, height);
    if (getWidth() != width || getHeight() != height)
        setSize (width, height);
}

void MxEqSpectrum::drawInto (juce::Graphics& graphics, juce::Rectangle<float> target)
{
    if (target.isEmpty() || ! gridCache.isValid())
        return;

    graphics.drawImage (gridCache, target);
    if (analyzerImage != nullptr && analyzerImage->isValid())
        graphics.drawImage (*analyzerImage, target);
}

void MxEqSpectrum::paint (juce::Graphics& graphics)
{
    drawInto (graphics, getLocalBounds().toFloat());
}

void MxEqSpectrum::resized()
{
    rebuildGrid();
}

void MxEqSpectrum::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxEqSpectrum::rebuildGrid()
{
    if (getWidth() <= 0 || getHeight() <= 0)
    {
        gridCache = {};
        return;
    }

    const auto pixelWidth = juce::jmax (
        1, juce::roundToInt (getWidth() * deviceScaleFactor));
    const auto pixelHeight = juce::jmax (
        1, juce::roundToInt (getHeight() * deviceScaleFactor));
    gridCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
    juce::Graphics graphics (gridCache);
    graphics.addTransform (juce::AffineTransform::scale (deviceScaleFactor));
    graphics.setColour (skin.textSecondary.withAlpha (0.04f));
    graphics.fillAll();

    constexpr std::array<double, 10> frequencies {
        20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0
    };
    const auto plotLeft = juce::jmin (frequencyPlotLeftInset,
                                      static_cast<float> (getWidth() - 1));
    const auto plotWidth = static_cast<float> (getWidth() - 1) - plotLeft;
    for (int octave = 1; octave <= 10; ++octave)
    {
        const auto frequency = minimumFrequency * std::pow (2.0, octave);
        if (frequency >= maximumFrequency)
            break;
        const auto normalized = std::log (frequency / minimumFrequency)
                              / std::log (maximumFrequency / minimumFrequency);
        const auto x = plotLeft + static_cast<float> (normalized) * plotWidth;
        graphics.setColour (skin.textSecondary.withAlpha (0.16f));
        graphics.drawVerticalLine (juce::roundToInt (x), 0.0f,
                                   static_cast<float> (getHeight()));
    }
    for (const auto frequency : frequencies)
    {
        const auto normalized = std::log (frequency / minimumFrequency)
                              / std::log (maximumFrequency / minimumFrequency);
        const auto x = plotLeft + static_cast<float> (normalized) * plotWidth;
        graphics.setColour (skin.textSecondary.withAlpha (0.08f));
        graphics.drawVerticalLine (juce::roundToInt (x), 0.0f,
                                   static_cast<float> (getHeight()));
        graphics.setColour (skin.textSecondary.withAlpha (0.72f));
        graphics.setFont (Fonts::mono (Fonts::TextTokens::valueText));
        auto label = frequency >= 1000.0
            ? juce::String (frequency / 1000.0, frequency >= 10000.0 ? 0 : 1) + "k"
            : juce::String (static_cast<int> (frequency));
        auto labelBounds = juce::Rectangle<int> (
            juce::roundToInt (x - 20.0f), getHeight() - 17, 40, 14);
        if (frequency == frequencies.back())
            labelBounds.setX (getWidth() - labelBounds.getWidth());
        graphics.drawText (label, labelBounds, juce::Justification::centred);
    }

    for (const int db : { -12, -6, 0, 6, 12 })
    {
        const auto y = yForEqDb (static_cast<float> (db), static_cast<float> (getHeight()));
        graphics.setColour (skin.textSecondary.withAlpha (db == 0 ? 0.16f : 0.08f));
        graphics.drawHorizontalLine (juce::roundToInt (y), plotLeft,
                                     static_cast<float> (getWidth()));
        graphics.setColour (skin.textSecondary.withAlpha (0.72f));
        graphics.setFont (Fonts::mono (Fonts::TextTokens::valueText));
        const auto label = db > 0 ? "+" + juce::String (db) : juce::String (db);
        graphics.drawText (label,
            juce::Rectangle<int> (2, juce::roundToInt (y - 7.0f), 28, 14),
            juce::Justification::centredLeft);
    }

    graphics.setColour (skin.textSecondary.withAlpha (0.86f));
    graphics.setFont (juce::Font (juce::FontOptions (11.0f)));
    const auto caption = displayMode == DisplayMode::preAndPost ? "PRE + POST"
        : displayMode == DisplayMode::post ? "POST" : "PRE";
    graphics.drawText (caption, juce::Rectangle<int> (36, 4, 100, 15),
                       juce::Justification::centredLeft);
}

void MxEqSpectrum::rebuildPaths()
{
    buildCurve (preDb, preCurve, preFill);
    buildCurve (postDb, postCurve, postFill);
    juce::Path ignoredFill;
    buildCurve (combinedPeakDb, peakCurve, ignoredFill, true);
}

void MxEqSpectrum::renderAnalyzerImage()
{
    if (getWidth() <= 0 || getHeight() <= 0)
    {
        analyzerImage.reset();
        return;
    }

    const auto pixelWidth = juce::jmax (
        1, juce::roundToInt (getWidth() * deviceScaleFactor));
    const auto pixelHeight = juce::jmax (
        1, juce::roundToInt (getHeight() * deviceScaleFactor));
    auto image = std::make_shared<juce::Image> (
        juce::Image::ARGB, pixelWidth, pixelHeight, true);
    juce::Graphics graphics (*image);
    graphics.addTransform (juce::AffineTransform::scale (deviceScaleFactor));

    const auto preIsVisible = displayMode != DisplayMode::post;
    const auto postIsVisible = displayMode != DisplayMode::pre;
    const auto preColour = displayMode == DisplayMode::preAndPost
        ? skin.textSecondary.withAlpha (0.72f) : skin.lavaAmberToken;
    const auto postColour = skin.lavaAmberToken;
    // Fade across a wide level range so the spectrum can disappear smoothly
    // without abruptly blinking near a single threshold.
    const auto analyzerOpacity = juce::jlimit (0.0f, 1.0f,
                                               (maximumDb - minimumDb) / 18.0f);

    if (preIsVisible && analyzerOpacity > 0.0f)
    {
        juce::ColourGradient fill (
            preColour.withMultipliedAlpha (
                (displayMode == DisplayMode::preAndPost ? 0.15f : 0.35f) * analyzerOpacity),
            getWidth() * 0.5f, 0.0f,
            preColour.withMultipliedAlpha (0.02f * analyzerOpacity), getWidth() * 0.5f,
            static_cast<float> (getHeight()), false);
        graphics.setGradientFill (fill);
        graphics.fillPath (preFill);
        const auto preStrokeAlpha = displayMode == DisplayMode::preAndPost
            ? 0.35f : 0.85f;
        graphics.setColour (preColour.withMultipliedAlpha (
            preStrokeAlpha * analyzerOpacity));
        graphics.strokePath (preCurve, juce::PathStrokeType (1.5f));
    }
    if (postIsVisible && analyzerOpacity > 0.0f)
    {
        juce::ColourGradient fill (
            postColour.withMultipliedAlpha (0.35f * analyzerOpacity),
            getWidth() * 0.5f, 0.0f,
            postColour.withMultipliedAlpha (0.02f * analyzerOpacity),
            getWidth() * 0.5f,
            static_cast<float> (getHeight()), false);
        graphics.setGradientFill (fill);
        graphics.fillPath (postFill);
        graphics.setColour (postColour.withMultipliedAlpha (0.90f * analyzerOpacity));
        graphics.strokePath (postCurve, juce::PathStrokeType (1.5f));
    }
    if (analyzerOpacity > 0.0f && ! peakCurve.isEmpty())
    {
        graphics.setColour (skin.lavaCoreToken.withAlpha (0.72f * analyzerOpacity));
        graphics.strokePath (peakCurve, juce::PathStrokeType (1.0f));
    }

    struct LegendEntry
    {
        const char* label;
        juce::Colour colour;
        int width;
        bool dashed;
    };
    const std::array<LegendEntry, 3> entries {{
        { "PRE", preColour, 38, false },
        { "POST", postColour, 42, false },
        { "PEAK", skin.lavaCoreToken.withAlpha (0.75f), 44, true }
    }};
    std::array<LegendEntry, 3> activeEntries {};
    int activeEntryCount = 0;
    if (preIsVisible)
        activeEntries[static_cast<std::size_t> (activeEntryCount++)] = entries[0];
    if (postIsVisible)
        activeEntries[static_cast<std::size_t> (activeEntryCount++)] = entries[1];
    if (analyzerOpacity > 0.0f && ! peakCurve.isEmpty())
        activeEntries[static_cast<std::size_t> (activeEntryCount++)] = entries[2];
    auto legendX = getWidth() - 8;
    for (int index = activeEntryCount - 1; index >= 0; --index)
        legendX -= activeEntries[static_cast<std::size_t> (index)].width;
    legendX -= juce::jmax (0, activeEntryCount - 1) * 4;
    auto itemX = legendX;
    graphics.setFont (juce::Font (juce::FontOptions (10.0f)));
    for (int index = 0; index < activeEntryCount; ++index)
    {
        const auto& entry = activeEntries[static_cast<std::size_t> (index)];
        graphics.setColour (entry.colour);
        if (entry.dashed)
        {
            for (int x = itemX; x < itemX + 10; x += 5)
                graphics.drawLine (static_cast<float> (x), 13.0f,
                                   static_cast<float> (juce::jmin (x + 3, itemX + 10)),
                                   13.0f, 1.0f);
        }
        else
            graphics.drawLine (static_cast<float> (itemX), 13.0f,
                               static_cast<float> (itemX + 10), 13.0f, 1.5f);
        graphics.setColour (skin.textSecondary.withAlpha (0.85f));
        graphics.drawText (entry.label, itemX + 14, 7, entry.width - 14, 12,
                           juce::Justification::centredLeft);
        itemX += entry.width + 4;
    }

    analyzerImage = std::move (image);
}

bool MxEqSpectrum::updateBand (const float* bins,
                               std::array<float, maximumColumns>& smoothed,
                               std::array<float, maximumColumns>& peak,
                               std::array<float, maximumColumns>& hold,
                               int binCount, float sampleRate, float elapsedSeconds)
{
    const int nyquistBin = binCount - 1;
    const float frequencyScale = static_cast<float> (nyquistBin * 2) / sampleRate;
    const float releaseDb = 10.0f * juce::jmax (0.0f, elapsedSeconds);
    bool changed = false;
    for (int column = 0; column < columnCount; ++column)
    {
        const auto proportion = static_cast<float> (column)
                              / static_cast<float> (columnCount - 1);
        const auto frequency = minimumFrequency
            * std::pow (maximumFrequency / minimumFrequency, proportion);
        const auto lower = frequency * std::pow (2.0f, -1.0f / 12.0f);
        const auto upper = frequency * std::pow (2.0f, 1.0f / 12.0f);
        const int firstBin = juce::jlimit (1, nyquistBin,
            static_cast<int> (std::floor (lower * frequencyScale)));
        const int lastBin = juce::jlimit (firstBin, nyquistBin,
            static_cast<int> (std::ceil (upper * frequencyScale)));
        double power = 0.0;
        int samples = 0;
        for (int bin = firstBin; bin <= lastBin; ++bin)
        {
            const auto magnitude = bins[bin];
            power += static_cast<double> (magnitude) * magnitude;
            ++samples;
        }
        const auto magnitude = samples > 0
            ? std::sqrt (power / static_cast<double> (samples)) : 0.0;
        auto targetDb = magnitude > 0.0
            ? 20.0f * std::log10 (static_cast<float> (magnitude))
                + 4.5f * std::log2 (frequency / 1000.0f)
            : minimumDb;
        targetDb = juce::jlimit (minimumDb, maximumDbRange, targetDb);

        const auto index = static_cast<std::size_t> (column);
        const auto previousSmoothed = smoothed[index];
        const auto previousPeak = peak[index];
        if (targetDb >= smoothed[index])
        {
            const auto attackAlpha = 1.0f - std::exp (
                -juce::jmax (0.0f, elapsedSeconds) / attackTimeSeconds);
            smoothed[index] += (targetDb - smoothed[index]) * attackAlpha;
        }
        else
            smoothed[index] = juce::jmax (targetDb, smoothed[index] - releaseDb);

        if (smoothed[index] >= peak[index])
        {
            peak[index] = smoothed[index];
            hold[index] = peakHoldSeconds;
        }
        else if (hold[index] > 0.0f)
            hold[index] = juce::jmax (0.0f, hold[index] - elapsedSeconds);
        else
            peak[index] = juce::jmax (smoothed[index],
                                      peak[index] - peakReleaseDbPerSecond * elapsedSeconds);
        changed = changed || previousSmoothed != smoothed[index]
                           || previousPeak != peak[index];
    }
    return changed;
}

void MxEqSpectrum::buildCurve (const std::array<float, maximumColumns>& values,
                               juce::Path& curve, juce::Path& fill, bool dashed) const
{
    curve.clear();
    fill.clear();
    if (columnCount < 2 || getWidth() <= 0 || getHeight() <= 0)
        return;

    const auto plotLeft = juce::jmin (frequencyPlotLeftInset,
                                      static_cast<float> (getWidth() - 1));
    const auto xForColumn = [this, plotLeft] (int column)
    {
        return plotLeft + static_cast<float> (column)
             * (static_cast<float> (getWidth() - 1) - plotLeft)
             / static_cast<float> (columnCount - 1);
    };
    const auto yForColumn = [this, &values] (int column)
    {
        return yForDb (values[static_cast<std::size_t> (column)],
                       static_cast<float> (getHeight()));
    };

    if (dashed)
    {
        for (int column = 0; column < columnCount; column += 2)
        {
            const auto end = juce::jmin (column + 1, columnCount - 1);
            curve.startNewSubPath (xForColumn (column), yForColumn (column));
            curve.lineTo (xForColumn (end), yForColumn (end));
        }
        return;
    }

    curve.startNewSubPath (xForColumn (0), yForColumn (0));
    for (int column = 1; column < columnCount - 1; ++column)
    {
        const auto midX = (xForColumn (column) + xForColumn (column + 1)) * 0.5f;
        const auto midY = (yForColumn (column) + yForColumn (column + 1)) * 0.5f;
        curve.quadraticTo (xForColumn (column), yForColumn (column), midX, midY);
    }
    curve.lineTo (xForColumn (columnCount - 1), yForColumn (columnCount - 1));
    fill = curve;
    fill.lineTo (static_cast<float> (getWidth()), static_cast<float> (getHeight()));
    fill.lineTo (plotLeft, static_cast<float> (getHeight()));
    fill.closeSubPath();
}
}
