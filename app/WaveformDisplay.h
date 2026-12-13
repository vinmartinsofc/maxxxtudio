#pragma once

#include "AudioEngine.h"
#include "Arrangement.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include <juce_graphics/juce_graphics.h>

inline float waveformDisplayAmplitude (float value, bool boosted, float scale = 1.0f,
                                       bool perceptualWaveformScale = true)
{
    const auto clamped = std::clamp (value * scale, -1.0f, 1.0f);
    if (! boosted && ! perceptualWaveformScale)
        return clamped;
    const float exponent = boosted ? 0.6f : 0.72f;
    return std::copysign (std::pow (std::abs (clamped), exponent), clamped);
}

inline float waveformRelativeLuminance (juce::Colour colour) noexcept
{
    const auto linearize = [] (float channel)
    {
        return channel <= 0.04045f ? channel / 12.92f
                                   : std::pow ((channel + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * linearize (colour.getFloatRed())
         + 0.7152f * linearize (colour.getFloatGreen())
         + 0.0722f * linearize (colour.getFloatBlue());
}

inline juce::Colour waveformClipHeaderTextColour (juce::Colour background) noexcept
{
    return waveformRelativeLuminance (background) >= 0.30f
        ? juce::Colour (0xff0e1116) : theme::text();
}

inline void drawPeakRmsWaveform (juce::Graphics& g, juce::Rectangle<float> area,
                                 const std::vector<WaveformPeakRms>& waveform,
                                 juce::Colour colour, bool boosted,
                                 float amplitudeScale = 1.0f,
                                 bool perceptualWaveformScale = true)
{
    if (waveform.empty() || area.getWidth() < 1.0f || area.getHeight() < 4.0f)
        return;

    const auto plot = area.reduced (0.0f, 3.0f);
    const auto centre = plot.getCentreY();
    const auto halfHeight = plot.getHeight() * 0.5f;
    const int columns = std::max (1, static_cast<int> (std::ceil (plot.getWidth())));
    juce::RectangleList<float> peakBars, rmsBars, clipCaps;

    for (int column = 0; column < columns; ++column)
    {
        const auto first = std::min (waveform.size() - 1,
            static_cast<std::size_t> (static_cast<double> (column) / columns
                                      * waveform.size()));
        const auto last = std::max (first + 1, std::min (waveform.size(),
            static_cast<std::size_t> (static_cast<double> (column + 1) / columns
                                      * waveform.size())));
        float minimum = std::numeric_limits<float>::max();
        float maximum = std::numeric_limits<float>::lowest();
        float rms = 0.0f;
        std::uint64_t totalSamples = 0;
        double squaredEnergy = 0.0;
        for (auto index = first; index < last; ++index)
        {
            const auto& entry = waveform[index];
            minimum = std::min (minimum, entry.minimum);
            maximum = std::max (maximum, entry.maximum);
            squaredEnergy += static_cast<double> (entry.rms) * entry.rms * entry.sampleCount;
            totalSamples += entry.sampleCount;
        }
        rms = totalSamples > 0
            ? static_cast<float> (std::sqrt (squaredEnergy / totalSamples)) : 0.0f;

        const auto x = plot.getX() + static_cast<float> (column) * plot.getWidth() / columns;
        const auto width = plot.getWidth() / static_cast<float> (columns);
        const float top = centre - waveformDisplayAmplitude (
            maximum, boosted, amplitudeScale, perceptualWaveformScale) * halfHeight;
        const float bottom = centre - waveformDisplayAmplitude (
            minimum, boosted, amplitudeScale, perceptualWaveformScale) * halfHeight;
        peakBars.add (juce::Rectangle<float> (
            x, std::min (top, bottom), width,
            std::max (1.0f, std::abs (bottom - top))));

        const auto rmsAmplitude = std::abs (waveformDisplayAmplitude (
            rms, boosted, amplitudeScale, perceptualWaveformScale));
        rmsBars.add (juce::Rectangle<float> (
            x, centre - rmsAmplitude * halfHeight, width,
            std::max (1.0f, rmsAmplitude * halfHeight * 2.0f)));

        if (maximum * amplitudeScale >= 0.999f)
            clipCaps.add (juce::Rectangle<float> (x, plot.getY(), width, 1.5f));
        if (minimum * amplitudeScale <= -0.999f)
            clipCaps.add (juce::Rectangle<float> (
                x, plot.getBottom() - 1.5f, width, 1.5f));
    }

    g.setColour (colour.withAlpha (0.32f));
    g.fillRectList (peakBars);
    g.setColour (colour.brighter (0.28f).withAlpha (0.7f));
    g.fillRectList (rmsBars);
    g.setColour (juce::Colour (0xffff3b30));
    g.fillRectList (clipCaps);
}

inline void drawSampleAccurateWaveform (juce::Graphics& g, juce::Rectangle<float> area,
                                        const std::vector<float>& samples,
                                        std::size_t firstSample, std::size_t lastSample,
                                        juce::Colour colour, bool boosted,
                                        float amplitudeScale = 1.0f,
                                        float pixelsPerSample = 0.0f,
                                        bool perceptualWaveformScale = true)
{
    if (samples.empty() || firstSample >= samples.size() || lastSample <= firstSample
        || area.getWidth() < 1.0f || area.getHeight() < 4.0f)
        return;

    lastSample = std::min (lastSample, samples.size() - 1);
    const auto plot = area.reduced (0.0f, 3.0f);
    const float centre = plot.getCentreY();
    const float halfHeight = plot.getHeight() * 0.5f;
    const auto sampleSpan = lastSample - firstSample;
    if (pixelsPerSample <= 0.0f)
        pixelsPerSample = plot.getWidth() / static_cast<float> (sampleSpan);
    const float markerAlpha = std::clamp ((pixelsPerSample - 6.0f) / 6.0f, 0.0f, 0.85f);
    std::vector<juce::Point<float>> points;
    points.reserve (sampleSpan + 1);
    for (std::size_t sample = firstSample; sample <= lastSample; ++sample)
    {
        const float x = plot.getX() + static_cast<float> (sample - firstSample)
                                     / static_cast<float> (sampleSpan) * plot.getWidth();
        const float y = centre - waveformDisplayAmplitude (
            samples[sample], boosted, amplitudeScale,
            perceptualWaveformScale) * halfHeight;
        points.emplace_back (x, y);
    }

    juce::Path path;
    path.startNewSubPath (points.front());
    for (std::size_t index = 0; index + 1 < points.size(); ++index)
    {
        const auto& p0 = points[index == 0 ? index : index - 1];
        const auto& p1 = points[index];
        const auto& p2 = points[index + 1];
        const auto& p3 = points[std::min (index + 2, points.size() - 1)];
        const auto control1 = p1 + (p2 - p0) / 6.0f;
        const auto control2 = p2 - (p3 - p1) / 6.0f;
        path.cubicTo (control1, control2, p2);
    }

    g.saveState();
    g.reduceClipRegion (plot.toNearestInt());
    g.setColour (colour.brighter (0.42f).withAlpha (0.95f));
    g.strokePath (path, juce::PathStrokeType (1.25f));

    for (std::size_t index = 0; index + 1 < points.size(); ++index)
    {
        const float firstValue = samples[firstSample + index] * amplitudeScale;
        const float secondValue = samples[firstSample + index + 1] * amplitudeScale;
        g.setColour (juce::Colour (0xffff3b30));
        if (firstValue >= 0.999f || secondValue >= 0.999f)
            g.fillRect (juce::Rectangle<float> (
                points[index].x, plot.getY(), points[index + 1].x - points[index].x, 1.5f));
        if (firstValue <= -0.999f || secondValue <= -0.999f)
            g.fillRect (juce::Rectangle<float> (
                points[index].x, plot.getBottom() - 1.5f,
                points[index + 1].x - points[index].x, 1.5f));
    }

    if (markerAlpha > 0.0f)
        for (std::size_t index = 0; index < points.size(); ++index)
        {
            const auto value = samples[firstSample + index] * amplitudeScale;
            const auto pointColour = std::abs (value) >= 0.999f
                ? juce::Colour (0xffff3b30) : colour.brighter (0.42f);
            g.setColour (pointColour.withAlpha (markerAlpha));
            g.fillEllipse (points[index].x - 1.25f, points[index].y - 1.25f,
                           2.5f, 2.5f);
        }
    g.restoreState();
}

inline void drawWaveformEnvelope (juce::Graphics& g, juce::Rectangle<float> area,
                                 const std::vector<roll::WaveformRange>& waveform,
                                 juce::Colour colour, float halfHeight)
{
    if (waveform.empty() || area.getWidth() < 1.0f || area.getHeight() < 1.0f)
        return;

    const int columns = std::max (1, static_cast<int> (std::ceil (area.getWidth())));
    const auto center = area.getCentreY();
    juce::RectangleList<float> bars;

    const auto displayAmplitude = [] (float value)
    {
        const auto clamped = std::clamp (value, -1.0f, 1.0f);
        return std::copysign (std::pow (std::abs (clamped), 0.72f), clamped);
    };

    for (int column = 0; column < columns; ++column)
    {
        const auto first = std::min (waveform.size() - 1,
            static_cast<std::size_t> (static_cast<double> (column) / columns * waveform.size()));
        const auto last = std::max (first + 1, std::min (waveform.size(),
            static_cast<std::size_t> (static_cast<double> (column + 1) / columns * waveform.size())));
        float minimum = 1.0f;
        float maximum = -1.0f;
        for (auto bin = first; bin < last; ++bin)
        {
            minimum = std::min (minimum, waveform[bin].minimum);
            maximum = std::max (maximum, waveform[bin].maximum);
        }

        const float x = area.getX() + static_cast<float> (column)
                      * area.getWidth() / static_cast<float> (columns);
        const float width = area.getWidth() / static_cast<float> (columns);
        const float top = center - displayAmplitude (maximum) * halfHeight;
        const float bottom = center - displayAmplitude (minimum) * halfHeight;
        bars.add (juce::Rectangle<float> (
            x, std::min (top, bottom), width,
            std::max (1.0f, std::abs (bottom - top))));
    }

    g.setColour (colour.withAlpha (0.18f));
    g.fillRectList (bars);
}

inline void drawStandardWaveform (juce::Graphics& g, juce::Rectangle<float> area,
                                  const std::vector<roll::WaveformRange>& waveform,
                                  juce::Colour playedColour, juce::Colour unplayedColour,
                                  float halfHeight, float playedProportion = 1.0f)
{
    if (waveform.empty() || area.getWidth() < 1.0f || area.getHeight() < 1.0f)
        return;

    const int columns = std::max (1, static_cast<int> (std::ceil (area.getWidth())));
    const float centre = area.getCentreY();
    const float playedWidth = std::clamp (playedProportion, 0.0f, 1.0f) * area.getWidth();
    const auto displayAmplitude = [] (float value)
    {
        const auto clamped = std::clamp (value, -1.0f, 1.0f);
        return std::copysign (std::pow (std::abs (clamped), 0.72f), clamped);
    };

    for (int column = 0; column < columns; ++column)
    {
        const auto first = std::min (waveform.size() - 1,
            static_cast<std::size_t> (static_cast<double> (column) / columns
                                      * waveform.size()));
        const auto last = std::max (first + 1, std::min (waveform.size(),
            static_cast<std::size_t> (static_cast<double> (column + 1) / columns
                                      * waveform.size())));
        float minimum = 1.0f;
        float maximum = -1.0f;
        for (auto bin = first; bin < last; ++bin)
        {
            minimum = std::min (minimum, waveform[bin].minimum);
            maximum = std::max (maximum, waveform[bin].maximum);
        }

        const float x = area.getX() + static_cast<float> (column) * area.getWidth() / columns;
        const float width = area.getWidth() / columns + 0.25f;
        float top = centre - displayAmplitude (maximum) * halfHeight;
        float bottom = centre - displayAmplitude (minimum) * halfHeight;
        if (bottom - top < 0.75f)
        {
            top = centre - 0.375f;
            bottom = centre + 0.375f;
        }

        g.setColour (x < area.getX() + playedWidth ? playedColour : unplayedColour);
        g.fillRect (x, top, width, bottom - top);
    }
}
