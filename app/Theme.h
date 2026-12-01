#pragma once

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
inline const juce::Colour window       { 0xff060708 };
inline const juce::Colour panel        { 0xff0c0d10 };
inline const juce::Colour cardTop      { 0xff16171c };
inline const juce::Colour cardBottom   { 0xff0f1013 };
inline const juce::Colour raised       { 0xff1b1c22 };
inline const juce::Colour raisedHover  { 0xff26272f };
inline const juce::Colour inset        { 0xff0a0b0d };
inline const juce::Colour lcd          { 0xff030304 };
inline const juce::Colour divider      { 0x14e6e9ef };
inline const juce::Colour grid         { 0x241e242c };
inline const juce::Colour textPrimary  { 0xffe6e9ef };
inline const juce::Colour textSecondary{ 0xffa4acb9 };
inline const juce::Colour textTertiary { 0xff7e8797 };
inline const juce::Colour orange       { 0xffff7a2e };
inline const juce::Colour orangeHover  { 0xffff9a5e };
inline const juce::Colour midiBlue     { 0xff2f6fd0 };
inline const juce::Colour audioBlue    { 0xff2aa7d8 };
inline const juce::Colour cream        { 0xffffd9a8 };
inline const juce::Colour red          { 0xffe5484d };
}

inline constexpr float controlRadius = 6.0f;
inline constexpr float cardRadius = 10.0f;
inline constexpr float clipRadius = 4.0f;
inline constexpr int spacingSmall = 4;
inline constexpr int spacingLarge = 8;

enum class WaveformStyle { Classic, Ultraviolet, Spectrum };
inline WaveformStyle waveformStyle() { return WaveformStyle::Classic; }
inline void load() {}

inline juce::FontOptions fontOptions (float size, int style = juce::Font::plain)
{
    return juce::FontOptions ("Inter", size, style);
}

inline juce::Colour background()    { return token::window; }
inline juce::Colour panel()         { return token::panel; }
inline juce::Colour panelLight()    { return token::cardTop; }
inline juce::Colour control()       { return token::inset; }
inline juce::Colour hover()         { return token::raisedHover; }
inline juce::Colour pressed()       { return token::raised; }
inline juce::Colour border()        { return token::divider; }
inline juce::Colour controlBorder() { return token::divider; }
inline juce::Colour gridLine()      { return token::grid; }
inline juce::Colour text()          { return token::textPrimary; }
inline juce::Colour textDim()       { return token::textSecondary; }
inline juce::Colour textTertiary()  { return token::textTertiary; }
inline juce::Colour accent()        { return token::orange; }
inline juce::Colour accentHover()   { return token::orangeHover; }
inline juce::Colour midiTrack()     { return token::midiBlue; }
inline juce::Colour audioTrack()    { return token::audioBlue; }
inline juce::Colour taskActive()    { return token::orange; }
inline juce::Colour recording()     { return token::red; }
inline juce::Colour warning()       { return token::cream; }
inline juce::Colour cyan()          { return token::audioBlue; }
inline juce::Colour violet()        { return token::midiBlue; }
inline juce::Colour magenta()       { return token::orange; }
inline juce::Colour amber()         { return token::cream; }
inline juce::Colour emerald()       { return token::audioBlue; }
inline juce::Colour noteFill()      { return token::orange; }
inline juce::Colour noteSelected()  { return token::red; }
inline juce::Colour rowWhite()      { return token::panel; }
inline juce::Colour rowBlack()      { return token::inset; }
inline juce::Colour rowInScale()    { return token::raised; }
inline juce::Colour playhead()      { return token::orange; }

inline bool isLight() { return false; }
inline bool isHighTech() { return true; }
inline bool isHighTechAmber() { return false; }
inline bool isBlackTexturedBlue() { return true; }
inline bool isAmberBlue() { return false; }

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

    g.setColour (juce::Colours::white.withAlpha (0.035f));
    g.drawLine (bounds.getX() + radius, bounds.getY() + 0.5f,
                bounds.getRight() - radius, bounds.getY() + 0.5f, 0.7f);
    g.setColour (border());
    g.drawRoundedRectangle (bounds, radius, 1.0f);
}

inline float meterAmount (float gain)
{
    const float db = gain > 0.000001f ? 20.0f * std::log10 (gain) : -100.0f;
    return juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
}

inline juce::Colour meterColour (float amount)
{
    static constexpr std::array<std::uint32_t, 5> colours {{
        0xff1e5fb4, 0xff2aa7d8, 0xffffd9a8, 0xffff7a2e, 0xffe5484d
    }};
    const float scaled = juce::jlimit (0.0f, 1.0f, amount)
                       * static_cast<float> (colours.size() - 1);
    const auto index = std::min (static_cast<std::size_t> (scaled), colours.size() - 2);
    return juce::Colour (colours[index]).interpolatedWith (
        juce::Colour (colours[index + 1]), scaled - static_cast<float> (index));
}

inline void drawSegmentedMeter (juce::Graphics& g, juce::Rectangle<float> bounds,
                                float amount, bool vertical = false, int segmentCount = 24)
{
    if (bounds.isEmpty() || segmentCount <= 0)
        return;

    amount = juce::jlimit (0.0f, 1.0f, amount);
    constexpr float gap = 1.0f;
    const float totalLength = vertical ? bounds.getHeight() : bounds.getWidth();
    const float segmentLength = std::max (
        0.0f, (totalLength - gap * static_cast<float> (segmentCount - 1)) / segmentCount);
    for (int i = 0; i < segmentCount; ++i)
    {
        const float position = static_cast<float> (i) / static_cast<float> (segmentCount);
        auto segment = vertical
            ? juce::Rectangle<float> (bounds.getX(),
                bounds.getBottom() - (static_cast<float> (i + 1) * (segmentLength + gap)),
                bounds.getWidth(), segmentLength)
            : juce::Rectangle<float> (bounds.getX() + static_cast<float> (i) * (segmentLength + gap),
                bounds.getY(), segmentLength, bounds.getHeight());
        g.setColour (position < amount ? meterColour (position) : control().brighter (0.12f));
        g.fillRoundedRectangle (segment, juce::jmin (1.5f, segment.getHeight() * 0.5f));
    }

    g.setColour (border());
    g.drawRoundedRectangle (bounds, 2.0f, 1.0f);
}
}
