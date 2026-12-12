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
constexpr float peakHoldSeconds = 1.5f;

float yForDb (float db, float height)
{
    const auto normalized = juce::jlimit (0.0f, 1.0f, (db - minimumDb)
                                                            / (maximumDbRange - minimumDb));
    return height * (1.0f - normalized);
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

void MxEqSpectrum::setDisplayMode (DisplayMode newMode)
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
    rebuildPaths();
    repaint();
}

void MxEqSpectrum::setAnalyzerData (const float* preBins, const float* postBins,
                                   int binCount, float sampleRate,
                                   float elapsedSeconds)
{
    if (preBins == nullptr || postBins == nullptr || binCount < 2
        || sampleRate <= 0.0f || getWidth() < 2)
        return;

    columnCount = juce::jlimit (2, maximumColumns,
                                (getWidth() + 1) / 2 + 1);
    updateBand (preBins, preDb, prePeakDb, prePeakHold, binCount,
                sampleRate, elapsedSeconds);
    updateBand (postBins, postDb, postPeakDb, postPeakHold, binCount,
                sampleRate, elapsedSeconds);
    hasAnalyzerFrame = true;
    maximumDb = minimumDb;
    for (int column = 0; column < columnCount; ++column)
    {
        const auto index = static_cast<std::size_t> (column);
        const auto peak = displayMode == DisplayMode::preAndPost
            ? std::max (prePeakDb[index], postPeakDb[index])
            : displayMode == DisplayMode::post ? postPeakDb[index] : prePeakDb[index];
        combinedPeakDb[index] = peak;
        maximumDb = std::max (maximumDb, std::max (preDb[index], postDb[index]));
    }
    rebuildPaths();
    repaint();
}

void MxEqSpectrum::resetPeakHold()
{
    prePeakDb = preDb;
    postPeakDb = postDb;
    prePeakHold.fill (0.0f);
    postPeakHold.fill (0.0f);
    rebuildPaths();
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
    if (target.isEmpty() || ! gridCache.isValid() || getWidth() <= 0 || getHeight() <= 0)
        return;

    graphics.drawImage (gridCache, target);
    juce::Graphics::ScopedSaveState saveState (graphics);
    graphics.reduceClipRegion (target.toNearestInt());
    graphics.addTransform (juce::AffineTransform::translation (target.getX(), target.getY()));

    const auto preIsVisible = displayMode != DisplayMode::post;
    const auto postIsVisible = displayMode != DisplayMode::pre;
    const auto preColour = displayMode == DisplayMode::preAndPost
        ? skin.textSecondary.withAlpha (0.72f) : skin.lavaAmberToken;
    const auto postColour = skin.lavaAmberToken;

    if (preIsVisible)
    {
        juce::ColourGradient fill (
            preColour.withAlpha (displayMode == DisplayMode::preAndPost ? 0.18f : 0.35f),
            getWidth() * 0.5f, 0.0f,
            preColour.withAlpha (0.02f), getWidth() * 0.5f,
            static_cast<float> (getHeight()), false);
        graphics.setGradientFill (fill);
        graphics.fillPath (preFill);
        graphics.setColour (preColour.withAlpha (0.85f));
        graphics.strokePath (preCurve, juce::PathStrokeType (1.5f));
    }
    if (postIsVisible)
    {
        juce::ColourGradient fill (
            postColour.withAlpha (0.35f), getWidth() * 0.5f, 0.0f,
            postColour.withAlpha (0.02f), getWidth() * 0.5f,
            static_cast<float> (getHeight()), false);
        graphics.setGradientFill (fill);
        graphics.fillPath (postFill);
        graphics.setColour (postColour.withAlpha (0.90f));
        graphics.strokePath (postCurve, juce::PathStrokeType (1.5f));
    }
    graphics.setColour (skin.lavaCoreToken.withAlpha (0.72f));
    graphics.strokePath (peakCurve, juce::PathStrokeType (1.0f));
}

void MxEqSpectrum::paint (juce::Graphics& graphics)
{
    drawInto (graphics, getLocalBounds().toFloat());
}

void MxEqSpectrum::resized()
{
    rebuildGrid();
    rebuildPaths();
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

    gridCache = juce::Image (juce::Image::ARGB, getWidth(), getHeight(), true);
    juce::Graphics graphics (gridCache);
    graphics.setColour (skin.textSecondary.withAlpha (0.04f));
    graphics.fillAll();

    constexpr std::array<double, 10> frequencies {
        20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0
    };
    for (int octave = 1; octave <= 10; ++octave)
    {
        const auto frequency = minimumFrequency * std::pow (2.0, octave);
        if (frequency >= maximumFrequency)
            break;
        const auto normalized = std::log (frequency / minimumFrequency)
                              / std::log (maximumFrequency / minimumFrequency);
        const auto x = static_cast<float> (normalized) * getWidth();
        graphics.setColour (skin.textSecondary.withAlpha (0.16f));
        graphics.drawVerticalLine (juce::roundToInt (x), 0.0f,
                                   static_cast<float> (getHeight()));
    }
    for (const auto frequency : frequencies)
    {
        const auto normalized = std::log (frequency / minimumFrequency)
                              / std::log (maximumFrequency / minimumFrequency);
        const auto x = static_cast<float> (normalized) * getWidth();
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
        if (frequency == frequencies.front())
            labelBounds.setX (0);
        else if (frequency == frequencies.back())
            labelBounds.setX (getWidth() - labelBounds.getWidth());
        graphics.drawText (label, labelBounds, juce::Justification::centred);
    }

    for (const int db : { -12, -6, 0, 6, 12 })
    {
        const auto y = getHeight() * (0.5f - static_cast<float> (db) / 24.0f);
        graphics.setColour (skin.textSecondary.withAlpha (db == 0 ? 0.16f : 0.08f));
        graphics.drawHorizontalLine (juce::roundToInt (y), 0.0f,
                                     static_cast<float> (getWidth()));
        graphics.setColour (skin.textSecondary.withAlpha (0.72f));
        graphics.setFont (Fonts::mono (Fonts::TextTokens::valueText));
        graphics.drawText (juce::String (db),
            juce::Rectangle<int> (2, juce::roundToInt (y - 7.0f), 28, 14),
            juce::Justification::centredLeft);
    }

    graphics.setColour (skin.textSecondary.withAlpha (0.86f));
    graphics.setFont (juce::Font (juce::FontOptions (11.0f)));
    graphics.drawText ("PRE + POST  "
                           + juce::String::charToString (0x00b7)
                           + "  1/6 oct",
                       juce::Rectangle<int> (8, 4, 170, 15),
                       juce::Justification::centredLeft);

    const int legendY = 8;
    const int legendX = getWidth() - 164;
    graphics.setFont (juce::Font (juce::FontOptions (10.0f)));
    graphics.setColour (skin.lavaAmberToken);
    graphics.drawLine (static_cast<float> (legendX), static_cast<float> (legendY + 5),
                       static_cast<float> (legendX + 12), static_cast<float> (legendY + 5), 1.5f);
    graphics.drawText ("POST", legendX + 16, legendY - 1, 34, 12,
                       juce::Justification::centredLeft);
    graphics.setColour (skin.textSecondary.withAlpha (0.85f));
    graphics.drawLine (static_cast<float> (legendX + 54), static_cast<float> (legendY + 5),
                       static_cast<float> (legendX + 66), static_cast<float> (legendY + 5), 1.5f);
    graphics.drawText ("PRE", legendX + 70, legendY - 1, 28, 12,
                       juce::Justification::centredLeft);
    graphics.setColour (skin.lavaCoreToken.withAlpha (0.75f));
    for (int x = legendX + 102; x < legendX + 114; x += 5)
        graphics.drawLine (static_cast<float> (x), static_cast<float> (legendY + 5),
                           static_cast<float> (juce::jmin (x + 3, legendX + 114)),
                           static_cast<float> (legendY + 5), 1.0f);
    graphics.setColour (skin.textSecondary.withAlpha (0.85f));
    graphics.drawText ("PEAK", legendX + 118, legendY - 1, 36, 12,
                       juce::Justification::centredLeft);
}

void MxEqSpectrum::rebuildPaths()
{
    buildCurve (preDb, preCurve, preFill);
    buildCurve (postDb, postCurve, postFill);
    juce::Path ignoredFill;
    buildCurve (combinedPeakDb, peakCurve, ignoredFill, true);
}

void MxEqSpectrum::updateBand (const float* bins,
                               std::array<float, maximumColumns>& smoothed,
                               std::array<float, maximumColumns>& peak,
                               std::array<float, maximumColumns>& hold,
                               int binCount, float sampleRate, float elapsedSeconds)
{
    const int nyquistBin = binCount - 1;
    const float frequencyScale = static_cast<float> (nyquistBin * 2) / sampleRate;
    const float releaseDb = 15.0f * juce::jmax (0.0f, elapsedSeconds);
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
            ? 20.0f * std::log10 (static_cast<float> (magnitude)) : minimumDb;
        targetDb += 4.5f * std::log2 (frequency / 1000.0f);
        targetDb = juce::jlimit (minimumDb, maximumDbRange, targetDb);

        const auto index = static_cast<std::size_t> (column);
        if (! hasAnalyzerFrame)
            smoothed[index] = targetDb;
        else if (targetDb >= smoothed[index])
            smoothed[index] += (targetDb - smoothed[index]) * 0.85f;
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
                                      peak[index] - 10.0f * elapsedSeconds);
    }
}

void MxEqSpectrum::buildCurve (const std::array<float, maximumColumns>& values,
                               juce::Path& curve, juce::Path& fill, bool dashed) const
{
    curve.clear();
    fill.clear();
    if (columnCount < 2 || getWidth() <= 0 || getHeight() <= 0)
        return;

    const auto xForColumn = [this] (int column)
    {
        return static_cast<float> (column) * static_cast<float> (getWidth() - 1)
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
    fill.lineTo (0.0f, static_cast<float> (getHeight()));
    fill.closeSubPath();
}
}
