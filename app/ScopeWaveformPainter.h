#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Fonts.h"
#include "Theme.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace scopePlot
{
enum class ChannelView
{
    Left,
    Both,
    Split,
    Right
};

struct EnvelopeSample
{
    float top = 0.0f;
    float bottom = 0.0f;
};

inline float yForLinearValue (float value, juce::Rectangle<float> lane) noexcept
{
    return lane.getY()
         + (1.0f - juce::jlimit (-1.0f, 1.0f, value)) * 0.5f * lane.getHeight();
}

inline void drawPlotGrid (juce::Graphics& g, juce::Rectangle<float> plot,
                          const juce::Rectangle<int>* leftAxisBounds,
                          const juce::Rectangle<int>* topAxisBounds,
                          ChannelView view, bool detailed)
{
    g.setColour (juce::Colour (0xff0b0c10));
    g.fillRoundedRectangle (plot, detailed ? 5.0f : 4.0f);

    if (view == ChannelView::Split)
    {
        const float halfGap = detailed ? 6.0f : 3.0f;
        const float laneH = std::max (8.0f, (plot.getHeight() - halfGap) * 0.5f);
        const std::array<juce::Rectangle<float>, 2> lanes {{
            plot.withHeight (laneH),
            plot.withY (plot.getY() + laneH + halfGap).withHeight (laneH)
        }};
        for (int idx = 0; idx < 2; ++idx)
        {
            const auto& lane = lanes[static_cast<std::size_t> (idx)];
            for (const float amp : { 0.5f, 0.25f, -0.25f, -0.5f })
            {
                g.setColour (theme::gridLine().withAlpha (0.35f));
                g.drawHorizontalLine (juce::roundToInt (yForLinearValue (amp, lane)),
                                      lane.getX(), lane.getRight());
            }
            g.setColour (juce::Colour (0xffe08b3a).withAlpha (0.65f));
            g.drawHorizontalLine (juce::roundToInt (lane.getCentreY()),
                                  lane.getX(), lane.getRight());
            g.setColour (idx == 0 ? juce::Colour (0xff7dd3fc) : juce::Colour (0xffcbd5e1));
            g.setFont (Fonts::strong (detailed ? 9.5f : 8.0f));
            g.drawText (idx == 0 ? "LEFT" : "RIGHT",
                        juce::roundToInt (lane.getX() + 6.0f),
                        juce::roundToInt (lane.getY() + 2.0f),
                        42, 13, juce::Justification::centredLeft, false);
        }
    }
    else
    {
        for (const float amp : { 0.5f, 0.25f, 0.125f, -0.125f, -0.25f, -0.5f })
        {
            if (! detailed && std::abs (amp) < 0.4f)
                continue;
            g.setColour (theme::gridLine().withAlpha (std::abs (amp) > 0.45f ? 0.48f : 0.26f));
            g.drawHorizontalLine (juce::roundToInt (yForLinearValue (amp, plot)),
                                  plot.getX(), plot.getRight());
        }
        g.setColour (juce::Colour (0xffe08b3a).withAlpha (0.68f));
        g.drawHorizontalLine (juce::roundToInt (plot.getCentreY()),
                              plot.getX(), plot.getRight());
    }

    constexpr int timeDivisions = 4;
    for (int div = 0; div <= timeDivisions; ++div)
    {
        const float x = plot.getX() + plot.getWidth() * static_cast<float> (div)
                                    / static_cast<float> (timeDivisions);
        if (div > 0 && div < timeDivisions)
        {
            g.setColour (theme::gridLine().withAlpha (0.42f));
            g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
        }
        if (topAxisBounds != nullptr)
        {
            static constexpr std::array<const char*, 5> labels { "0", "1/4", "2/4", "3/4", "4/4" };
            g.setColour (theme::textDim());
            g.setFont (Fonts::mono (8.5f));
            const int textW = 28;
            const int tx = div == 0 ? juce::roundToInt (plot.getX())
                         : div == timeDivisions ? juce::roundToInt (plot.getRight()) - textW
                                                : juce::roundToInt (x) - textW / 2;
            const auto just = div == 0 ? juce::Justification::centredLeft
                            : div == timeDivisions ? juce::Justification::centredRight
                                                   : juce::Justification::centred;
            g.drawText (labels[static_cast<std::size_t> (div)],
                        tx, topAxisBounds->getY(), textW, topAxisBounds->getHeight(),
                        just, false);
        }
    }

    if (leftAxisBounds != nullptr && view != ChannelView::Split)
    {
        struct DbTick { float linear; const char* text; };
        static constexpr std::array<DbTick, 9> ticks {{
            {  1.0f,   "0" },
            {  0.5f,   "-6" },
            {  0.25f,  "-12" },
            {  0.125f, "-18" },
            {  0.0f,   "-inf" },
            { -0.125f, "-18" },
            { -0.25f,  "-12" },
            { -0.5f,   "-6" },
            { -1.0f,   "0" }
        }};
        g.setFont (Fonts::mono (8.0f));
        for (const auto& tick : ticks)
        {
            const float y = yForLinearValue (tick.linear, plot);
            g.setColour (tick.linear == 0.0f ? juce::Colour (0xffe08b3a).withAlpha (0.85f)
                                             : theme::textDim().withAlpha (0.8f));
            g.drawText (tick.text,
                        leftAxisBounds->getX(), juce::roundToInt (y) - 6,
                        leftAxisBounds->getWidth() - 4, 12,
                        juce::Justification::centredRight, false);
        }
        g.setColour (theme::textDim().withAlpha (0.7f));
        g.setFont (Fonts::label (8.0f));
        g.drawText ("[dB]", leftAxisBounds->getX(),
                    juce::roundToInt (plot.getY()) + 8,
                    leftAxisBounds->getWidth() - 4, 11,
                    juce::Justification::centredRight, false);
    }

    g.setColour (theme::ThemeColors::border_subtle.withAlpha (0.9f));
    g.drawRoundedRectangle (plot.reduced (0.5f), detailed ? 5.0f : 4.0f, 1.0f);
}

template <typename SampleAt>
inline void drawEnvelopeCurve (juce::Graphics& g, juce::Rectangle<float> lane,
                               int pointCount, SampleAt&& sampleAt,
                               juce::Colour fillColour, juce::Colour strokeColour,
                               float strokeWidth)
{
    if (pointCount <= 1 || lane.isEmpty())
        return;

    juce::Path fillPath;
    juce::Path topPath;
    juce::Path bottomPath;

    const float xSpan = std::max (1.0f, lane.getWidth());
    const int lastIndex = pointCount - 1;
    for (int i = 0; i < pointCount; ++i)
    {
        const auto s = sampleAt (i);
        const float px = lane.getX() + (static_cast<float> (i) / static_cast<float> (lastIndex)) * xSpan;
        const float pyTop = yForLinearValue (s.top, lane);
        const float pyBottom = yForLinearValue (s.bottom, lane);
        if (i == 0)
        {
            topPath.startNewSubPath (px, pyTop);
            bottomPath.startNewSubPath (px, pyBottom);
            fillPath.startNewSubPath (px, pyTop);
        }
        else
        {
            topPath.lineTo (px, pyTop);
            bottomPath.lineTo (px, pyBottom);
            fillPath.lineTo (px, pyTop);
        }
    }
    for (int i = lastIndex; i >= 0; --i)
    {
        const auto s = sampleAt (i);
        const float px = lane.getX() + (static_cast<float> (i) / static_cast<float> (lastIndex)) * xSpan;
        fillPath.lineTo (px, yForLinearValue (s.bottom, lane));
    }
    fillPath.closeSubPath();

    g.setColour (fillColour);
    g.fillPath (fillPath);
    g.setColour (strokeColour);
    g.strokePath (topPath, juce::PathStrokeType (strokeWidth,
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.strokePath (bottomPath, juce::PathStrokeType (strokeWidth,
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void drawChannelLegend (juce::Graphics& g, juce::Rectangle<float> plot,
                               ChannelView view, bool detailed)
{
    const float pillY = plot.getY() + (detailed ? 5.0f : 3.0f);
    float x = plot.getRight() - (detailed ? 8.0f : 5.0f);
    const float badgeH = detailed ? 14.0f : 11.0f;
    const float fontSize = detailed ? 8.5f : 7.5f;

    const auto drawTag = [&] (const juce::String& label, juce::Colour colour)
    {
        const float badgeW = detailed ? 45.0f : 24.0f;
        x -= badgeW;
        const juce::Rectangle<float> r (x, pillY, badgeW, badgeH);
        g.setColour (juce::Colour (0xff12141b).withAlpha (0.85f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (colour.withAlpha (0.45f));
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (colour);
        g.fillEllipse (r.getX() + 4.5f, r.getCentreY() - 2.0f, 4.0f, 4.0f);
        g.setFont (Fonts::strong (fontSize));
        g.drawText (label, r.withTrimmedLeft (10.5f), juce::Justification::centredLeft, false);
        x -= 4.0f;
    };

    if (view == ChannelView::Both || view == ChannelView::Right)
        drawTag (detailed ? "RIGHT" : "R", juce::Colour (0xffd5dde8));
    if (view == ChannelView::Both || view == ChannelView::Left)
        drawTag (detailed ? "LEFT" : "L", juce::Colour (0xff7dd3fc));
}
} // namespace scopePlot
