#pragma once

#include "Arrangement.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include <juce_graphics/juce_graphics.h>

inline void drawWaveformEnvelope (juce::Graphics& g, juce::Rectangle<float> area,
                                 const std::vector<roll::WaveformRange>& waveform,
                                 juce::Colour colour, float halfHeight)
{
    if (waveform.empty() || area.getWidth() < 1.0f || area.getHeight() < 1.0f)
        return;

    const int columns = std::max (1, static_cast<int> (std::ceil (area.getWidth())));
    const auto center = area.getCentreY();
    std::vector<float> lowerEdges (static_cast<std::size_t> (columns));
    juce::Path envelope;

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
        const float top = center - displayAmplitude (maximum) * halfHeight;
        const float bottom = center - displayAmplitude (minimum) * halfHeight;
        if (column == 0)
            envelope.startNewSubPath (x, top);
        else
            envelope.lineTo (x, top);
        lowerEdges[static_cast<std::size_t> (column)] = bottom;
    }

    for (int column = columns - 1; column >= 0; --column)
    {
        const float x = area.getX() + (static_cast<float> (column) + 0.5f)
                                      * area.getWidth() / static_cast<float> (columns);
        envelope.lineTo (x, lowerEdges[static_cast<std::size_t> (column)]);
    }
    envelope.closeSubPath();

    g.setColour (colour.withAlpha (0.18f));
    g.fillPath (envelope);
    g.setColour (colour.withAlpha (0.78f));
    g.strokePath (envelope, juce::PathStrokeType (0.8f));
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
