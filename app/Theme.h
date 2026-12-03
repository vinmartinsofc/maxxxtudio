#pragma once

#include "Fonts.h"
#include <juce_graphics/juce_graphics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace juce { class Component; }

namespace theme
{
inline juce::String ui (const char* utf8) { return juce::String::fromUTF8 (utf8); }

struct ThemeColors final
{
    enum class Variant
    {
        neutralStudioGraphite,
        deepCarbonCoolSilver,
        darkTitaniumWarmAsh,
        deepCarbonSilver = deepCarbonCoolSilver,
        darkTitaniumAsh = darkTitaniumWarmAsh
    };

    struct Palette
    {
        juce::Colour bg_canvas;
        juce::Colour bg_panel;
        juce::Colour pill_inactive_bg;
        juce::Colour bg_surface_hover;
        juce::Colour pill_inactive_border;
        juce::Colour pill_inactive_fg;
        juce::Colour pill_active_bg;
        juce::Colour pill_active_border;
        juce::Colour pill_active_fg;
        juce::Colour accent_neutral;
        juce::Colour text_secondary;
    };

    inline static const std::array<Palette, 3> palettes {{
        {
            juce::Colour (0xff0c0c0e), juce::Colour (0xff151518),
            juce::Colour (0xff1f1f24), juce::Colour (0xff2e2e36),
            juce::Colour (0xff2b2b32),
            juce::Colour (0xffececef), juce::Colour (0xff2e2e36),
            juce::Colour (0xff5a5a66), juce::Colour (0xffffffff),
            juce::Colour (0xffd4d4dc), juce::Colour (0xff858592)
        },
        {
            juce::Colour (0xff080809), juce::Colour (0xff111113),
            juce::Colour (0xff1a1a1e), juce::Colour (0xff2b2b30),
            juce::Colour (0xff26262c),
            juce::Colour (0xfff2f2f5), juce::Colour (0xffe4e4e8),
            juce::Colour (0xffe4e4e8), juce::Colour (0xff0e0e10),
            juce::Colour (0xffe4e4e8), juce::Colour (0xff7a7a85)
        },
        {
            juce::Colour (0xff100f0e), juce::Colour (0xff181716),
            juce::Colour (0xff232220), juce::Colour (0xff33312e),
            juce::Colour (0xff312f2c),
            juce::Colour (0xffeae7e1), juce::Colour (0xff33312e),
            juce::Colour (0xff6e6a63), juce::Colour (0xfff5f3ef),
            juce::Colour (0xffc8c3b8), juce::Colour (0xff8c877e)
        }
    }};

    inline static Variant activeVariant = Variant::deepCarbonCoolSilver;
    inline static juce::Colour bg_canvas = palettes[1].bg_canvas;
    inline static juce::Colour bg_panel = palettes[1].bg_panel;
    inline static juce::Colour pill_inactive_bg = palettes[1].pill_inactive_bg;
    inline static juce::Colour bg_surface_hover = palettes[1].bg_surface_hover;
    inline static juce::Colour pill_inactive_border = palettes[1].pill_inactive_border;
    inline static juce::Colour pill_inactive_fg = palettes[1].pill_inactive_fg;
    inline static juce::Colour pill_active_bg = palettes[1].pill_active_bg;
    inline static juce::Colour pill_active_border = palettes[1].pill_active_border;
    inline static juce::Colour pill_active_fg = palettes[1].pill_active_fg;
    inline static juce::Colour accent_neutral = palettes[1].accent_neutral;
    inline static juce::Colour text_secondary = palettes[1].text_secondary;

    inline static juce::Colour bg_surface = pill_inactive_bg;
    inline static juce::Colour bg_surface_active = pill_active_bg;
    inline static juce::Colour border_subtle = pill_inactive_border;
    inline static juce::Colour border_active = pill_active_border;
    inline static juce::Colour text_primary = pill_inactive_fg;

    inline static const juce::Colour transport_play   { 0xff34d399 };
    inline static const juce::Colour transport_record { 0xffef4444 };
    inline static const juce::Colour mute             { 0xffd97706 };
    inline static const juce::Colour solo             { 0xff38bdf8 };
    inline static const juce::Colour meter_yellow     { 0xfffacc15 };
    inline static const juce::Colour transparent      { 0x00000000 };

    inline static const std::array<juce::Colour, 8> default_track_colors {{
        juce::Colour (0xff4d9dff), juce::Colour (0xffaa78ff),
        juce::Colour (0xffff639e), juce::Colour (0xffff8738),
        juce::Colour (0xffffd747), juce::Colour (0xff29c58e),
        juce::Colour (0xff40d98a), juce::Colour (0xff559bff)
    }};
    inline static constexpr std::array<std::uint32_t, 9> track_color_options {
        0xffffad40, 0xffff8738, 0xffffd747, 0xff40d98a, 0xff29c58e,
        0xff4d9dff, 0xffaa78ff, 0xffff639e, 0xffff5757
    };
    inline static const std::array<juce::Colour, 7> browser_folder_colors {{
        juce::Colour (0xfff44336), juce::Colour (0xffff9800), juce::Colour (0xffffeb3b),
        juce::Colour (0xff4caf50), juce::Colour (0xff2196f3), juce::Colour (0xff9c27b0),
        juce::Colour (0xff9e9e9e)
    }};

    static int variantIndex (Variant variant)
    {
        return std::clamp (static_cast<int> (variant), 0,
                           static_cast<int> (palettes.size()) - 1);
    }

    static Variant variantFromIndex (int index)
    {
        return static_cast<Variant> (std::clamp (index, 0,
            static_cast<int> (palettes.size()) - 1));
    }

    static const char* variantName (Variant variant)
    {
        switch (variant)
        {
            case Variant::deepCarbonCoolSilver: return "Deep Carbon & Cool Silver";
            case Variant::darkTitaniumWarmAsh: return "Dark Titanium & Warm Ash";
            default: return "Neutral Studio Graphite";
        }
    }

    static const Palette& paletteFor (Variant variant)
    {
        return palettes[static_cast<std::size_t> (variantIndex (variant))];
    }

    static const Palette& activePalette()
    {
        return paletteFor (activeVariant);
    }

    static void setVariant (Variant variant)
    {
        activeVariant = variantFromIndex (variantIndex (variant));
        const auto& palette = activePalette();
        bg_canvas = palette.bg_canvas;
        bg_panel = palette.bg_panel;
        pill_inactive_bg = palette.pill_inactive_bg;
        bg_surface_hover = palette.bg_surface_hover;
        pill_inactive_border = palette.pill_inactive_border;
        pill_inactive_fg = palette.pill_inactive_fg;
        pill_active_bg = palette.pill_active_bg;
        pill_active_border = palette.pill_active_border;
        pill_active_fg = palette.pill_active_fg;
        accent_neutral = palette.accent_neutral;
        text_secondary = palette.text_secondary;
        bg_surface = pill_inactive_bg;
        bg_surface_active = pill_active_bg;
        border_subtle = pill_inactive_border;
        border_active = pill_active_border;
        text_primary = pill_inactive_fg;
    }

    static juce::Colour buttonBackground (bool active)
    {
        return active ? pill_active_bg : pill_inactive_bg;
    }

    static juce::Colour buttonBorder (bool active)
    {
        return active ? pill_active_border : pill_inactive_border;
    }

    static juce::Colour buttonForeground (bool active)
    {
        return active ? pill_active_fg : pill_inactive_fg;
    }

    static juce::Colour background()    { return bg_canvas; }
    static juce::Colour panel()         { return bg_panel; }
    static juce::Colour panelLight()    { return bg_surface; }
    static juce::Colour work()          { return bg_panel; }
    static juce::Colour workAlternate() { return bg_surface; }
    static juce::Colour control()       { return bg_surface; }
    static juce::Colour hover()         { return bg_surface_hover; }
    static juce::Colour pressed()       { return bg_surface_hover.darker (0.12f); }
    static juce::Colour border()        { return border_subtle; }
    static juce::Colour controlBorder() { return border_subtle; }
    static juce::Colour gridLine()      { return border_subtle.withAlpha (0.55f); }
    static juce::Colour text()          { return text_primary; }
    static juce::Colour textDim()       { return text_secondary; }
    static juce::Colour textTertiary()  { return text_secondary; }
    static juce::Colour accent()        { return accent_neutral; }
    static juce::Colour accentHover()   { return accent_neutral; }
    static juce::Colour midiTrack()     { return default_track_colors[0]; }
    static juce::Colour audioTrack()    { return default_track_colors[5]; }
    static juce::Colour taskActive()    { return text_secondary; }
    static juce::Colour soloActive()    { return solo; }
    static juce::Colour recording()     { return transport_record; }
    static juce::Colour warning()       { return text_secondary; }
    static juce::Colour cyan()          { return accent_neutral; }
    static juce::Colour violet()        { return accent_neutral; }
    static juce::Colour magenta()       { return accent_neutral; }
    static juce::Colour amber()         { return accent_neutral; }
    static juce::Colour emerald()       { return transport_play; }
    static juce::Colour noteFill()      { return accent_neutral; }
    static juce::Colour noteSelected()  { return accent_neutral.brighter (0.12f); }
    static juce::Colour rowWhite()      { return bg_panel; }
    static juce::Colour rowBlack()      { return bg_canvas; }
    static juce::Colour rowInScale()    { return bg_surface_active; }
    static juce::Colour playhead()      { return accent_neutral; }

    static juce::Colour meterColour (float amount, bool overZeroDb = false)
    {
        if (overZeroDb)
            return transport_record;

        return transport_play.interpolatedWith (
            meter_yellow, juce::jlimit (0.0f, 1.0f, amount));
    }
};

void refreshComponentColors (juce::Component&, const ThemeColors::Palette& previous,
                            const ThemeColors::Palette& current);

inline juce::Colour background()    { return ThemeColors::background(); }
inline juce::Colour panel()         { return ThemeColors::panel(); }
inline juce::Colour panelLight()    { return ThemeColors::panelLight(); }
inline juce::Colour work()          { return ThemeColors::work(); }
inline juce::Colour workAlternate() { return ThemeColors::workAlternate(); }
inline juce::Colour control()       { return ThemeColors::control(); }
inline juce::Colour hover()         { return ThemeColors::hover(); }
inline juce::Colour pressed()       { return ThemeColors::pressed(); }
inline juce::Colour border()        { return ThemeColors::border(); }
inline juce::Colour controlBorder() { return ThemeColors::controlBorder(); }
inline juce::Colour gridLine()      { return ThemeColors::gridLine(); }
inline juce::Colour text()          { return ThemeColors::text(); }
inline juce::Colour textDim()       { return ThemeColors::textDim(); }
inline juce::Colour textTertiary()  { return ThemeColors::textTertiary(); }
inline juce::Colour accent()        { return ThemeColors::accent(); }
inline juce::Colour accentHover()   { return ThemeColors::accentHover(); }
inline juce::Colour midiTrack()     { return ThemeColors::midiTrack(); }
inline juce::Colour audioTrack()    { return ThemeColors::audioTrack(); }
inline juce::Colour taskActive()    { return ThemeColors::taskActive(); }
inline juce::Colour soloActive()    { return ThemeColors::soloActive(); }
inline juce::Colour recording()     { return ThemeColors::recording(); }
inline juce::Colour warning()       { return ThemeColors::warning(); }
inline juce::Colour cyan()          { return ThemeColors::cyan(); }
inline juce::Colour violet()        { return ThemeColors::violet(); }
inline juce::Colour magenta()       { return ThemeColors::magenta(); }
inline juce::Colour amber()         { return ThemeColors::amber(); }
inline juce::Colour emerald()       { return ThemeColors::emerald(); }
inline juce::Colour noteFill()      { return ThemeColors::noteFill(); }
inline juce::Colour noteSelected()  { return ThemeColors::noteSelected(); }
inline juce::Colour rowWhite()      { return ThemeColors::rowWhite(); }
inline juce::Colour rowBlack()      { return ThemeColors::rowBlack(); }
inline juce::Colour rowInScale()    { return ThemeColors::rowInScale(); }
inline juce::Colour playhead()      { return ThemeColors::playhead(); }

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
    return ThemeColors::meterColour (amount, overZeroDb);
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
            : ThemeColors::bg_surface);
        g.fillRoundedRectangle (segment, radius);
    }
}
}
