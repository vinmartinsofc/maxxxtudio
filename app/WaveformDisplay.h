#pragma once

#include "AudioEngine.h"
#include "Arrangement.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include <juce_graphics/juce_graphics.h>

inline float waveformDisplayAmplitude (float value, float scale = 1.0f,
                                       bool perceptualWaveformScale = true)
{
    const auto clamped = std::clamp (value * scale, -1.0f, 1.0f);
    if (! perceptualWaveformScale)
        return clamped;
    return std::copysign (std::pow (std::abs (clamped), 0.72f), clamped);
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

inline juce::Colour waveformColourForBackground (juce::Colour colour,
                                                  juce::Colour background) noexcept
{
    return waveformRelativeLuminance (background) >= 0.30f
        ? colour.darker (0.42f) : colour;
}

struct PeakWaveformGeometry
{
    juce::Path envelope;
    juce::Path contour;
    juce::RectangleList<float> clipCaps;
    float centreY = 0.0f;
    float plotLeft = 0.0f;
    float plotRight = 0.0f;
};

inline void buildPeakWaveformGeometry (juce::Rectangle<float> area,
                                       const std::vector<WaveformPeakRms>& waveform,
                                       PeakWaveformGeometry& out,
                                       std::vector<juce::Point<float>>& peakTop,
                                       std::vector<juce::Point<float>>& peakBottom,
                                       float amplitudeScale = 1.0f,
                                       bool perceptualWaveformScale = true)
{
    out.envelope.clear();
    out.contour.clear();
    out.clipCaps.clear();
    peakTop.clear();
    peakBottom.clear();

    if (waveform.empty() || area.getWidth() < 1.0f || area.getHeight() < 4.0f)
        return;

    const auto plot = area.reduced (0.0f, std::min (3.0f, area.getHeight() * 0.14f));
    const auto centre = plot.getCentreY();
    const auto halfHeight = std::max (1.0f, plot.getHeight() * 0.5f);
    const int columns = std::max (1, static_cast<int> (std::ceil (plot.getWidth())));
    const float columnWidth = plot.getWidth() / static_cast<float> (columns);

    out.centreY = centre;
    out.plotLeft = plot.getX();
    out.plotRight = plot.getRight();

    peakTop.reserve (static_cast<std::size_t> (columns));
    peakBottom.reserve (static_cast<std::size_t> (columns));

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
        for (auto index = first; index < last; ++index)
        {
            const auto& entry = waveform[index];
            minimum = std::min (minimum, entry.minimum);
            maximum = std::max (maximum, entry.maximum);
        }

        const auto columnX = plot.getX() + static_cast<float> (column) * columnWidth;
        float top = centre - waveformDisplayAmplitude (
            maximum, amplitudeScale, perceptualWaveformScale) * halfHeight;
        float bottom = centre - waveformDisplayAmplitude (
            minimum, amplitudeScale, perceptualWaveformScale) * halfHeight;
        if (std::max (std::abs (minimum), std::abs (maximum)) > 1.0e-4f
            && bottom - top < 1.6f)
        {
            const auto midpoint = (top + bottom) * 0.5f;
            top = midpoint - 0.8f;
            bottom = midpoint + 0.8f;
        }
        const float centreX = columnX + columnWidth * 0.5f;
        peakTop.emplace_back (centreX, top);
        peakBottom.emplace_back (centreX, bottom);

        if (maximum * amplitudeScale >= 0.999f)
            out.clipCaps.add (juce::Rectangle<float> (
                columnX, plot.getY(), std::max (1.0f, columnWidth), 2.0f));
        if (minimum * amplitudeScale <= -0.999f)
            out.clipCaps.add (juce::Rectangle<float> (
                columnX, plot.getBottom() - 2.0f, std::max (1.0f, columnWidth), 2.0f));
    }

    if (! peakTop.empty())
    {
        out.envelope.startNewSubPath (peakTop.front());
        out.contour.startNewSubPath (peakTop.front());
        for (std::size_t index = 1; index < peakTop.size(); ++index)
        {
            out.envelope.lineTo (peakTop[index]);
            out.contour.lineTo (peakTop[index]);
        }
        for (auto index = peakBottom.size(); index-- > 0;)
            out.envelope.lineTo (peakBottom[index]);
        out.envelope.closeSubPath();

        out.contour.startNewSubPath (peakBottom.front());
        for (std::size_t index = 1; index < peakBottom.size(); ++index)
            out.contour.lineTo (peakBottom[index]);
    }
}

inline void drawPeakWaveformGeometry (juce::Graphics& g,
                                      const PeakWaveformGeometry& geometry,
                                      juce::Colour colour,
                                      const juce::AffineTransform& transform = {})
{
    if (geometry.envelope.isEmpty() && geometry.contour.isEmpty())
        return;

    const bool lightBackground = waveformRelativeLuminance (theme::workAlternate()) >= 0.30f;
    const auto displayColour = waveformColourForBackground (colour, theme::workAlternate());
    const auto fillColour = (lightBackground ? displayColour : colour.brighter (0.28f))
                                .withAlpha (0.86f);
    const auto edgeColour = (lightBackground ? displayColour.darker (0.18f)
                                             : colour.brighter (0.58f))
                                .withAlpha (0.95f);

    const bool hasTransform = ! transform.isIdentity();
    if (hasTransform)
    {
        g.saveState();
        g.addTransform (transform);
    }

    g.setColour (displayColour.withAlpha (0.14f));
    g.drawHorizontalLine (juce::roundToInt (geometry.centreY),
                          geometry.plotLeft, geometry.plotRight);

    g.setColour (fillColour);
    g.fillPath (geometry.envelope);

    g.setColour (edgeColour);
    g.strokePath (geometry.contour, juce::PathStrokeType (1.0f));

    if (! geometry.clipCaps.isEmpty())
    {
        g.setColour (juce::Colour (0xffff3b30));
        g.fillRectList (geometry.clipCaps);
    }

    if (hasTransform)
        g.restoreState();
}

inline void drawPeakRmsWaveform (juce::Graphics& g, juce::Rectangle<float> area,
                                 const std::vector<WaveformPeakRms>& waveform,
                                 juce::Colour colour,
                                 float amplitudeScale = 1.0f,
                                 bool perceptualWaveformScale = true)
{
    if (waveform.empty() || area.getWidth() < 1.0f || area.getHeight() < 4.0f)
        return;

    PeakWaveformGeometry geometry;
    std::vector<juce::Point<float>> peakTop, peakBottom;
    buildPeakWaveformGeometry (area, waveform, geometry, peakTop, peakBottom,
                               amplitudeScale, perceptualWaveformScale);
    drawPeakWaveformGeometry (g, geometry, colour);
}

inline void drawSampleAccurateWaveform (juce::Graphics& g, juce::Rectangle<float> area,
                                        const std::vector<float>& samples,
                                        std::size_t firstSample, std::size_t lastSample,
                                        juce::Colour colour,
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
            samples[sample], amplitudeScale,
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
    std::vector<juce::Point<float>> topPoints, bottomPoints;
    topPoints.reserve (static_cast<std::size_t> (columns));
    bottomPoints.reserve (static_cast<std::size_t> (columns));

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

        const float x = area.getX() + (static_cast<float> (column) + 0.5f)
                                     * area.getWidth() / static_cast<float> (columns);
        float top = center - displayAmplitude (maximum) * halfHeight;
        float bottom = center - displayAmplitude (minimum) * halfHeight;
        if (std::max (std::abs (minimum), std::abs (maximum)) > 1.0e-4f
            && bottom - top < 2.0f)
        {
            const auto midpoint = (top + bottom) * 0.5f;
            top = midpoint - 1.0f;
            bottom = midpoint + 1.0f;
        }
        topPoints.emplace_back (x, top);
        bottomPoints.emplace_back (x, bottom);
    }

    juce::Path envelope, contour;
    envelope.startNewSubPath (topPoints.front());
    contour.startNewSubPath (topPoints.front());
    for (std::size_t index = 1; index < topPoints.size(); ++index)
    {
        envelope.lineTo (topPoints[index]);
        contour.lineTo (topPoints[index]);
    }
    for (auto index = bottomPoints.size(); index-- > 0;)
        envelope.lineTo (bottomPoints[index]);
    envelope.closeSubPath();
    contour.startNewSubPath (bottomPoints.front());
    for (std::size_t index = 1; index < bottomPoints.size(); ++index)
        contour.lineTo (bottomPoints[index]);

    g.setColour (colour.withAlpha (0.12f));
    g.drawHorizontalLine (juce::roundToInt (center), area.getX(), area.getRight());
    g.setColour (colour.withAlpha (0.32f));
    g.fillPath (envelope);
    g.setColour (colour.brighter (0.5f).withAlpha (0.9f));
    g.strokePath (contour, juce::PathStrokeType (0.9f));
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
    std::vector<juce::Point<float>> topPoints, bottomPoints;
    topPoints.reserve (static_cast<std::size_t> (columns));
    bottomPoints.reserve (static_cast<std::size_t> (columns));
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

        const float x = area.getX() + (static_cast<float> (column) + 0.5f)
                                     * area.getWidth() / columns;
        float top = centre - displayAmplitude (maximum) * halfHeight;
        float bottom = centre - displayAmplitude (minimum) * halfHeight;
        if (bottom - top < 0.75f)
        {
            top = centre - 0.375f;
            bottom = centre + 0.375f;
        }
        topPoints.emplace_back (x, top);
        bottomPoints.emplace_back (x, bottom);
    }

    juce::Path envelope, contour;
    envelope.startNewSubPath (topPoints.front());
    contour.startNewSubPath (topPoints.front());
    for (std::size_t index = 1; index < topPoints.size(); ++index)
    {
        envelope.lineTo (topPoints[index]);
        contour.lineTo (topPoints[index]);
    }
    for (auto index = bottomPoints.size(); index-- > 0;)
        envelope.lineTo (bottomPoints[index]);
    envelope.closeSubPath();
    contour.startNewSubPath (bottomPoints.front());
    for (std::size_t index = 1; index < bottomPoints.size(); ++index)
        contour.lineTo (bottomPoints[index]);

    g.setColour (unplayedColour.withAlpha (0.28f));
    g.fillPath (envelope);
    g.setColour (unplayedColour.brighter (0.2f).withAlpha (0.56f));
    g.strokePath (contour, juce::PathStrokeType (0.8f));

    if (playedWidth > 0.0f)
    {
        g.saveState();
        g.reduceClipRegion (juce::Rectangle<float> (
            area.getX(), area.getY(), playedWidth, area.getHeight()).toNearestInt());
        g.setColour (playedColour.withAlpha (0.42f));
        g.fillPath (envelope);
        g.setColour (playedColour.brighter (0.35f).withAlpha (0.92f));
        g.strokePath (contour, juce::PathStrokeType (0.9f));
        g.restoreState();
    }
}
