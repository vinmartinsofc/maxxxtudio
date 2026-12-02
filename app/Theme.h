#pragma once

#include "Fonts.h"
#include <juce_graphics/juce_graphics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace theme
{
inline juce::String ui (const char* utf8) { return juce::String::fromUTF8 (utf8); }

namespace token
{
inline const juce::Colour window       { 0xff151721 };
inline const juce::Colour panel        { 0xff1d202a };
inline const juce::Colour cardTop      { 0xff272a36 };
inline const juce::Colour cardBottom   { 0xff20232e };
inline const juce::Colour raised       { 0xff2d3140 };
inline const juce::Colour raisedHover  { 0xff383d4d };
inline const juce::Colour inset        { 0xff11131c };
inline const juce::Colour lcd          { 0xff0d0f17 };
inline const juce::Colour divider      { 0xff343847 };
inline const juce::Colour work         { 0xff171923 };
inline const juce::Colour workAlternate{ 0xff1c1e2a };
inline const juce::Colour trackDivider { 0xff2b2e3b };
inline const juce::Colour grid         { 0x40464a5c };
inline const juce::Colour textPrimary  { 0xffedeaf2 };
inline const juce::Colour textSecondary{ 0xffb3b0be };
inline const juce::Colour textTertiary { 0xff8c8999 };
inline const juce::Colour orange       { 0xffff8738 };
inline const juce::Colour orangeHover  { 0xffffab66 };
inline const juce::Colour accentBlue   { 0xff559bff };
inline const juce::Colour accentBlueHover { 0xff82b4ff };
inline const juce::Colour accentViolet { 0xffaa78ff };
inline const juce::Colour accentMagenta{ 0xffff639e };
inline const juce::Colour accentGreen  { 0xff40d98a };
inline const juce::Colour accentYellow { 0xffffd747 };
inline const juce::Colour accentAmber   { 0xffffad40 };
inline const juce::Colour playhead      { 0xffd8dde3 };
inline const juce::Colour soloYellow   { 0xffffe45e };
inline const juce::Colour midiBlue     { 0xff4d9dff };
inline const juce::Colour audioBlue    { 0xff29c58e };
inline const juce::Colour cream        { 0xfff4d28a };
inline const juce::Colour red          { 0xffff5757 };
}

inline constexpr float controlRadius = 6.0f;
inline constexpr float cardRadius = 8.0f;
inline constexpr float clipRadius = 4.0f;
inline constexpr int spacingSmall = 4;
inline constexpr int spacingLarge = 8;
inline constexpr int toolbarButtonSize = 40;
inline constexpr int toolbarIconSize = 20;
inline constexpr int toolbarActiveIndicatorWidth = 18;
inline constexpr int toolbarActiveIndicatorHeight = 2;
inline constexpr int toolbarDisplayHeight = 36;
inline constexpr int toolbarBpmDisplayWidth = 64;
inline constexpr int toolbarCpuDisplayWidth = 92;
inline constexpr int toolbarCountInWidth = 80;
inline constexpr int toolbarMetronomeSliderWidth = 68;
inline constexpr float toolbarBpmCaptionFontSize = 11.0f;
inline constexpr float toolbarBpmFontSize = 14.0f;
inline constexpr float toolbarClockFontSize = 15.0f;
inline constexpr float toolbarCpuFontSize = 12.0f;
inline constexpr float toolbarButtonRadius = 6.0f;

inline juce::FontOptions fontOptions (float size, int style = juce::Font::plain)
{
    return (style & juce::Font::bold) != 0 ? Fonts::strong (size) : Fonts::body (size);
}

inline juce::Colour background()    { return token::window; }
inline juce::Colour panel()         { return token::panel; }
inline juce::Colour panelLight()    { return token::cardTop; }
inline juce::Colour work()          { return token::work; }
inline juce::Colour workAlternate() { return token::workAlternate; }
inline juce::Colour control()       { return token::inset; }
inline juce::Colour hover()         { return token::raisedHover; }
inline juce::Colour pressed()       { return token::raised; }
inline juce::Colour border()        { return token::divider; }
inline juce::Colour controlBorder() { return token::divider; }
inline juce::Colour gridLine()      { return token::grid; }
inline juce::Colour text()          { return token::textPrimary; }
inline juce::Colour textDim()       { return token::textSecondary; }
inline juce::Colour textTertiary()  { return token::textTertiary; }
inline juce::Colour accent()        { return token::accentAmber; }
inline juce::Colour accentHover()   { return token::orangeHover; }
inline juce::Colour midiTrack()     { return token::midiBlue; }
inline juce::Colour audioTrack()    { return token::audioBlue; }
inline juce::Colour taskActive()    { return token::accentAmber; }
inline juce::Colour soloActive()    { return token::soloYellow; }
inline juce::Colour recording()     { return token::red; }
inline juce::Colour warning()       { return token::cream; }
inline juce::Colour cyan()          { return token::accentBlue; }
inline juce::Colour violet()        { return token::accentViolet; }
inline juce::Colour magenta()       { return token::accentMagenta; }
inline juce::Colour amber()         { return token::accentYellow; }
inline juce::Colour emerald()       { return token::accentGreen; }
inline juce::Colour noteFill()      { return token::midiBlue; }
inline juce::Colour noteSelected()  { return token::midiBlue.brighter (0.2f); }
inline juce::Colour rowWhite()      { return token::work; }
inline juce::Colour rowBlack()      { return token::workAlternate; }
inline juce::Colour rowInScale()    { return token::raised; }
inline juce::Colour playhead()      { return token::playhead; }

inline void drawChromeSurface (juce::Graphics& g, juce::Rectangle<float> bounds,
                               float cornerRadius, juce::Colour fill)
{
    if (bounds.isEmpty())
        return;

    const float radius = juce::jmax (0.0f, juce::jmin (cornerRadius, bounds.getHeight() * 0.5f));
    juce::Path surface;
    surface.addRoundedRectangle (bounds, radius);
    juce::ColourGradient gradient (fill.brighter (0.035f), bounds.getX(), bounds.getY(),
                                   fill.darker (0.035f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillPath (surface);
}

inline float meterAmount (float gain)
{
    const float db = gain > 0.000001f ? 20.0f * std::log10 (gain) : -100.0f;
    return juce::jmax (0.0f, (db + 48.0f) / 48.0f);
}

inline juce::Colour meterColour (float amount, bool overZeroDb = false)
{
    if (overZeroDb)
        return token::red;

    return token::accentGreen.interpolatedWith (
        token::accentYellow, juce::jlimit (0.0f, 1.0f, amount));
}

inline void drawMeter (juce::Graphics& g, juce::Rectangle<float> bounds,
                       float amount, bool vertical = false,
                       bool showInactiveSegments = true)
{
    if (bounds.isEmpty())
        return;

    const bool overZeroDb = amount > 1.0f;
    amount = juce::jlimit (0.0f, 1.0f, amount);
    const float totalLength = vertical ? bounds.getHeight() : bounds.getWidth();
    const int segmentCount = std::clamp (static_cast<int> (totalLength / 4.0f), 1, 24);
    const float gap = segmentCount > 1 ? 1.0f : 0.0f;
    const float segmentLength = std::max (
        0.0f, (totalLength - gap * static_cast<float> (segmentCount - 1))
            / static_cast<float> (segmentCount));
    const int activeSegments = amount > 0.0f
        ? std::clamp (static_cast<int> (std::ceil (amount * static_cast<float> (segmentCount))),
                      1, segmentCount)
        : 0;

    for (int index = 0; index < segmentCount; ++index)
    {
        const float offset = static_cast<float> (index) * (segmentLength + gap);
        const auto segment = vertical
            ? juce::Rectangle<float> (bounds.getX(),
                bounds.getBottom() - offset - segmentLength, bounds.getWidth(), segmentLength)
            : juce::Rectangle<float> (bounds.getX() + offset, bounds.getY(),
                                      segmentLength, bounds.getHeight());
        const float radius = std::min (
            1.5f, std::min (segment.getWidth(), segment.getHeight()) * 0.5f);
        const float level = (static_cast<float> (index) + 0.5f)
                          / static_cast<float> (segmentCount);
        if (index >= activeSegments && ! showInactiveSegments)
            continue;
        g.setColour (index < activeSegments
            ? meterColour (level, overZeroDb && index == segmentCount - 1)
            : control().brighter (0.12f));
        g.fillRoundedRectangle (segment, radius);
    }
}
}
