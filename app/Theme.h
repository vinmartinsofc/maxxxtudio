#pragma once
#include <juce_graphics/juce_graphics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Single professional studio theme.
namespace theme
{
// Convert interface text from UTF-8 consistently across compilers.
inline juce::String ui (const char* utf8) { return juce::String::fromUTF8 (utf8); }

enum class Palette
{
    GraphiteOrange,
    BlackOrange,
    WhiteOrange,
    GraphiteBlue,
    BlackBlue,
    GraphiteRed,
    BlackRed,
    MatrixGraphite,
    MatrixBlack,
    HighTech,
    HighTechAmber,
    BlackTexturedBlue,
    HighTechLight,
    HighTechAmberLight,
    BlackTexturedBlueLight,
    GraphiteOrangeLight,
    GraphiteBlueLight,
    GraphiteRedLight,
    MatrixGraphiteLight
};

struct PaletteOption
{
    Palette palette;
    const char* key;
    const char* name;
};

inline constexpr std::array<PaletteOption, 2> paletteOptions {{
    { Palette::BlackTexturedBlue, "studio-dark", "Studio Dark" },
    { Palette::BlackTexturedBlue, "studio-dark", "Studio Dark" }
}};

enum class WaveformStyle
{
    Classic,
    Ultraviolet,
    Spectrum
};

enum class AccentStyle
{
    CyberpunkYellow,
    SynthwavePurple,
    NeonCyan,
    NeonMagenta,
    NeonGreen,
    NeonRed,
    NeonBlue,
    AmberBlue
};

inline juce::FontOptions fontOptions (float size, int style = juce::Font::plain)
{
#if defined(_WIN32)
    return juce::FontOptions ("Aptos", size, style);
#else
    return juce::FontOptions ("DejaVu Sans", size, style);
#endif
}

inline Palette& selectedPalette()
{
    static Palette palette = Palette::BlackTexturedBlue;
    return palette;
}

inline AccentStyle& selectedAccentStyle()
{
    static AccentStyle selected = AccentStyle::SynthwavePurple;
    return selected;
}

inline WaveformStyle& selectedWaveformStyle()
{
    static WaveformStyle selected = WaveformStyle::Classic;
    return selected;
}

inline juce::File preferencesFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("MaXXXtudio/preferences.xml");
}

inline std::unique_ptr<juce::XmlElement> readPreferences()
{
    auto xml = juce::XmlDocument::parse (preferencesFile());
    if (xml == nullptr || ! xml->hasTagName ("MAXXXTUDIO_PREFERENCES"))
        return std::make_unique<juce::XmlElement> ("MAXXXTUDIO_PREFERENCES");
    return xml;
}

inline void writePreferences (const juce::XmlElement& xml)
{
    const auto file = preferencesFile();
    file.getParentDirectory().createDirectory();
    if (! xml.writeTo (file))
        juce::Logger::writeToLog ("Theme: Could not save preferences.");
}

inline Palette current()
{
    return selectedPalette();
}

inline const char* paletteKey (Palette palette)
{
    const auto option = std::find_if (paletteOptions.begin(), paletteOptions.end(),
        [palette] (const PaletteOption& candidate) { return candidate.palette == palette; });
    return option != paletteOptions.end() ? option->key : "studio-dark";
}

inline juce::String paletteName (Palette palette)
{
    const auto option = std::find_if (paletteOptions.begin(), paletteOptions.end(),
        [palette] (const PaletteOption& candidate) { return candidate.palette == palette; });
    return option != paletteOptions.end() ? juce::String (option->name) : juce::String ("Studio Dark");
}

inline juce::String accentName (AccentStyle style)
{
    switch (style)
    {
        case AccentStyle::CyberpunkYellow: return "Cyberpunk Yellow";
        case AccentStyle::SynthwavePurple: return "Synthwave Purple";
        case AccentStyle::NeonCyan:        return "Neon Cyan";
        case AccentStyle::NeonMagenta:     return "Neon Magenta";
        case AccentStyle::NeonGreen:       return "Neon Green";
        case AccentStyle::NeonRed:         return "Neon Red";
        case AccentStyle::NeonBlue:        return "Neon Blue";
        case AccentStyle::AmberBlue:       return "Amber & Blue";
    }
    return "Neon Cyan";
}

inline void setPalette (Palette palette)
{
    juce::ignoreUnused (palette);
    selectedPalette() = Palette::BlackTexturedBlue;
}

inline WaveformStyle waveformStyle()
{
    return selectedWaveformStyle();
}

inline void setWaveformStyle (WaveformStyle style)
{
    juce::ignoreUnused (style);
    selectedWaveformStyle() = WaveformStyle::Classic;
}

inline AccentStyle accentStyle()
{
    return selectedAccentStyle();
}

inline void setAccentStyle (AccentStyle style)
{
    juce::ignoreUnused (style);
    selectedAccentStyle() = AccentStyle::NeonCyan;
}

inline bool isLight()
{
    switch (current())
    {
        case Palette::WhiteOrange:
        case Palette::HighTechLight:
        case Palette::HighTechAmberLight:
        case Palette::BlackTexturedBlueLight:
        case Palette::GraphiteOrangeLight:
        case Palette::GraphiteBlueLight:
        case Palette::GraphiteRedLight:
        case Palette::MatrixGraphiteLight:
            return true;
        default:
            return false;
    }
}

inline bool isHighTech()
{
    return current() == Palette::HighTech || current() == Palette::HighTechAmber
        || current() == Palette::BlackTexturedBlue || current() == Palette::HighTechLight
        || current() == Palette::HighTechAmberLight;
}

inline bool isHighTechAmber()
{
    return current() == Palette::HighTechAmber || current() == Palette::HighTechAmberLight;
}

inline bool isBlackTexturedBlue()
{
    return current() == Palette::BlackTexturedBlue;
}

inline bool isAmberBlue()
{
    return accentStyle() == AccentStyle::AmberBlue;
}

inline void load()
{
    const auto xml = readPreferences();
    juce::ignoreUnused (xml);
    selectedWaveformStyle() = WaveformStyle::Classic;
    selectedAccentStyle() = AccentStyle::NeonCyan;
    selectedPalette() = Palette::BlackTexturedBlue;
}

inline juce::Colour background()
{
    if (isLight())
    {
        if (isAmberBlue()) return juce::Colour (0xffedf3fa);
        return isHighTech() ? juce::Colour (0xffeaf1f8) : juce::Colour (0xfff1f3f6);
    }
    if (isBlackTexturedBlue() && isAmberBlue()) return juce::Colour (0xff0e1013);
    if (isBlackTexturedBlue()) return juce::Colour (0xff0e1013);
    if (isHighTech()) return juce::Colour (0xff060a10);
    if (current() == Palette::WhiteOrange) return juce::Colour (0xfff2f2f2);
    if (current() == Palette::BlackOrange) return juce::Colour (0xff101112);
    if (current() == Palette::BlackBlue) return juce::Colour (0xff101112);
    if (current() == Palette::BlackRed) return juce::Colour (0xff101112);
    if (current() == Palette::MatrixBlack) return juce::Colour (0xff101112);
    return juce::Colour (0xff343638);
}
inline juce::Colour panel()
{
    if (isLight()) return isAmberBlue() ? juce::Colour (0xfff8fbff)
                                        : juce::Colour (0xfffbfcfe);
    if (isBlackTexturedBlue() && isAmberBlue()) return juce::Colour (0xff171a1f);
    if (isBlackTexturedBlue()) return juce::Colour (0xff171a1f);
    if (isHighTech()) return juce::Colour (0xff0a111b);
    if (current() == Palette::WhiteOrange) return juce::Colour (0xffffffff);
    if (current() == Palette::BlackOrange) return juce::Colour (0xff191b1d);
    if (current() == Palette::BlackBlue) return juce::Colour (0xff191b1d);
    if (current() == Palette::BlackRed) return juce::Colour (0xff191b1d);
    if (current() == Palette::MatrixBlack) return juce::Colour (0xff191b1d);
    return juce::Colour (0xff292b2d);
}
inline juce::Colour panelLight()
{
    if (isLight()) return isAmberBlue() ? juce::Colour (0xffe8f0fa)
                                        : juce::Colour (0xfff1f4f8);
    if (isBlackTexturedBlue() && isAmberBlue()) return juce::Colour (0xff1d2229);
    if (isBlackTexturedBlue()) return juce::Colour (0xff1d2229);
    if (isHighTech()) return juce::Colour (0xff101a27);
    if (current() == Palette::WhiteOrange) return juce::Colour (0xfffafafa);
    if (current() == Palette::BlackOrange) return juce::Colour (0xff202224);
    if (current() == Palette::BlackBlue) return juce::Colour (0xff202224);
    if (current() == Palette::BlackRed) return juce::Colour (0xff202224);
    if (current() == Palette::MatrixBlack) return juce::Colour (0xff202224);
    return juce::Colour (0xff303234);
}
inline juce::Colour control()
{
    if (isLight()) return isAmberBlue() ? juce::Colour (0xffdce8f5)
                                        : juce::Colour (0xffe5eaf0);
    if (isBlackTexturedBlue() && isAmberBlue()) return juce::Colour (0xff11151a);
    if (isBlackTexturedBlue()) return juce::Colour (0xff11151a);
    if (isHighTech()) return juce::Colour (0xff070c13);
    if (current() == Palette::WhiteOrange) return juce::Colour (0xffebebeb);
    if (current() == Palette::BlackOrange) return juce::Colour (0xff090a0b);
    if (current() == Palette::BlackBlue) return juce::Colour (0xff090a0b);
    if (current() == Palette::BlackRed) return juce::Colour (0xff090a0b);
    if (current() == Palette::MatrixBlack) return juce::Colour (0xff090a0b);
    return juce::Colour (0xff242628);
}
inline juce::Colour hover()
{
    if (isLight()) return isAmberBlue() ? juce::Colour (0xffd1e1f2)
                                        : juce::Colour (0xffdce4ed);
    if (isBlackTexturedBlue() && isAmberBlue()) return juce::Colour (0xff193754);
    if (isBlackTexturedBlue()) return juce::Colour (0xff181b20); // Hovered control surface.
    if (isHighTech()) return juce::Colour (0xff142333);
    if (current() == Palette::WhiteOrange) return juce::Colour (0xffdedede);
    if (current() == Palette::BlackOrange) return juce::Colour (0xff252729);
    if (current() == Palette::BlackBlue) return juce::Colour (0xff252729);
    if (current() == Palette::BlackRed) return juce::Colour (0xff252729);
    if (current() == Palette::MatrixBlack) return juce::Colour (0xff252729);
    return juce::Colour (0xff2c2e31);
}
inline juce::Colour pressed()
{
    if (isLight()) return isAmberBlue() ? juce::Colour (0xffc7d9ec)
                                        : juce::Colour (0xffd1dae5);
    if (isBlackTexturedBlue() && isAmberBlue()) return juce::Colour (0xff04101e);
    if (isBlackTexturedBlue()) return juce::Colour (0xff090a0c); // Pressed control surface.
    if (isHighTech()) return juce::Colour (0xff05080d);
    if (current() == Palette::WhiteOrange) return juce::Colour (0xffd2d2d2);
    if (current() == Palette::BlackOrange) return juce::Colour (0xff050606);
    if (current() == Palette::BlackBlue) return juce::Colour (0xff050606);
    if (current() == Palette::BlackRed) return juce::Colour (0xff050606);
    if (current() == Palette::MatrixBlack) return juce::Colour (0xff050606);
    return juce::Colour (0xff1d1f21);
}
inline juce::Colour border()
{
    if (isLight())
    {
        if (isAmberBlue()) return juce::Colour (0xffabc2dc);
        return isHighTech() ? juce::Colour (0xff9db7cf) : juce::Colour (0xffc4ccd6);
    }
    if (isBlackTexturedBlue() && isAmberBlue()) return juce::Colour (0xff2a3038);
    if (isBlackTexturedBlue()) return juce::Colour (0xff2a3038);
    if (isHighTech()) return juce::Colour (0xff1b4c73);
    if (current() == Palette::WhiteOrange) return juce::Colour (0xffb8b8b8);
    if (current() == Palette::BlackOrange) return juce::Colour (0xff34373a);
    if (current() == Palette::BlackBlue) return juce::Colour (0xff34373a);
    if (current() == Palette::BlackRed) return juce::Colour (0xff34373a);
    if (current() == Palette::MatrixBlack) return juce::Colour (0xff34373a);
    return juce::Colour (0xff45484a);
}
inline juce::Colour gridLine()
{
    if (isAmberBlue() && isLight()) return juce::Colour (0xffc7d9ed);
    if (isBlackTexturedBlue() && isAmberBlue()) return juce::Colour (0xff193b5d);
    if (isBlackTexturedBlue()) return juce::Colour (0xff1d2023); // Low-contrast grid line.
    return isHighTech() ? juce::Colour (0xff102031) : border();
}
inline juce::Colour controlBorder() { return border(); }
inline juce::Colour text()
{
    if (isLight()) return juce::Colour (0xff1e2935);
    if (isBlackTexturedBlue()) return juce::Colour (0xffedf1f5);
    if (isHighTech()) return juce::Colour (0xffedf4fb);
    if (current() == Palette::WhiteOrange) return juce::Colour (0xff202124);
    return juce::Colour (0xfff1f1f1);
}
inline juce::Colour textDim()
{
    if (isAmberBlue() && isLight()) return juce::Colour (0xff526a82);
    if (isBlackTexturedBlue() && isAmberBlue()) return juce::Colour (0xffa4bad2);
    if (isLight()) return juce::Colour (0xff586574);
    if (isBlackTexturedBlue()) return juce::Colour (0xff929ba6);
    if (isHighTech()) return juce::Colour (0xff9aacc0);
    if (current() == Palette::WhiteOrange) return juce::Colour (0xff56585b);
    if (current() == Palette::BlackOrange) return juce::Colour (0xffb8bbbe);
    if (current() == Palette::BlackBlue) return juce::Colour (0xffb8bbbe);
    if (current() == Palette::BlackRed) return juce::Colour (0xffb8bbbe);
    if (current() == Palette::MatrixBlack) return juce::Colour (0xffb8bbbe);
    return juce::Colour (0xffa5a7a8);
}
inline juce::Colour accent()
{
    if (isLight())
    {
        if (current() == Palette::HighTechAmberLight) return juce::Colour (0xffb76500);
        if (current() == Palette::HighTechLight) return juce::Colour (0xff087da5);
        if (current() == Palette::GraphiteBlueLight) return juce::Colour (0xff1769aa);
        if (current() == Palette::GraphiteRedLight) return juce::Colour (0xffb52b35);
        if (current() == Palette::MatrixGraphiteLight) return juce::Colour (0xff11834a);
        if (current() == Palette::BlackTexturedBlueLight)
        {
            switch (accentStyle())
            {
                case AccentStyle::CyberpunkYellow: return juce::Colour (0xff9c6a00);
                case AccentStyle::SynthwavePurple: return juce::Colour (0xff8536b6);
                case AccentStyle::NeonCyan:        return juce::Colour (0xff007d91);
                case AccentStyle::NeonMagenta:     return juce::Colour (0xffb31491);
                case AccentStyle::NeonGreen:       return juce::Colour (0xff087b40);
                case AccentStyle::NeonRed:         return juce::Colour (0xffc3293a);
                case AccentStyle::NeonBlue:        return juce::Colour (0xff2369c3);
                case AccentStyle::AmberBlue:       return juce::Colour (0xffa65e00);
            }
        }
        return juce::Colour (0xffbd5900);
    }
    if (isBlackTexturedBlue())
    {
        return juce::Colour (0xff69afc8);
    }
    if (isHighTechAmber()) return juce::Colour (0xffff8500);
    if (isHighTech()) return juce::Colour (0xff25c2e6);
    if (current() == Palette::GraphiteBlue || current() == Palette::BlackBlue)
        return juce::Colour (0xff1685ff);
    if (current() == Palette::GraphiteRed || current() == Palette::BlackRed)
        return juce::Colour (0xffe53935);
    if (current() == Palette::MatrixGraphite || current() == Palette::MatrixBlack)
        return juce::Colour (0xff27c96b);
    return juce::Colour (0xffff6b00);
}
inline juce::Colour accentHover()
{
    if (isLight())
        return accentStyle() == AccentStyle::AmberBlue
            ? juce::Colour (0xffc17a10) : accent().brighter (0.18f);
    if (isBlackTexturedBlue())
        return juce::Colour (0xff8bc2d5);
    if (isHighTechAmber()) return juce::Colour (0xffffab32);
    if (isHighTech()) return juce::Colour (0xff398dff);
    if (current() == Palette::GraphiteBlue || current() == Palette::BlackBlue)
        return juce::Colour (0xff3d9cff);
    if (current() == Palette::GraphiteRed || current() == Palette::BlackRed)
        return juce::Colour (0xffff625c);
    if (current() == Palette::MatrixGraphite || current() == Palette::MatrixBlack)
        return juce::Colour (0xff4adf88);
    return juce::Colour (0xffff8524);
}
inline juce::Colour taskActive()   { return accent(); }
inline juce::Colour recording()    { return juce::Colour (0xffff4058); }
inline juce::Colour warning()
{
    return isHighTech() ? juce::Colour (0xffffa23b) : accentHover();
}
inline juce::Colour cyan()         { return juce::Colour (0xff00cce8); }
inline juce::Colour violet()       { return juce::Colour (0xffa675ff); }
inline juce::Colour magenta()      { return juce::Colour (0xffff4fa3); }
inline juce::Colour amber()        { return juce::Colour (0xffffa23b); }
inline juce::Colour emerald()      { return juce::Colour (0xff38d99b); }
inline juce::Colour noteFill()     { return accent(); }
inline juce::Colour noteSelected() { return recording(); }
inline juce::Colour rowWhite()     { return panel(); }
inline juce::Colour rowBlack()     { return control(); }
inline juce::Colour rowInScale()
{
    if (isLight() && isAmberBlue()) return juce::Colour (0xffe2edf9);
    if (isLight()) return juce::Colour (0xffe7edf3);
    if (isBlackTexturedBlue() && isAmberBlue()) return juce::Colour (0xff112c49);
    if (isBlackTexturedBlue()) return juce::Colour (0xff101116);
    if (isHighTech()) return juce::Colour (0xff142333);
    if (current() == Palette::WhiteOrange) return juce::Colour (0xffe6e6e6);
    if (current() == Palette::BlackOrange) return juce::Colour (0xff202224);
    if (current() == Palette::BlackRed) return juce::Colour (0xff202224);
    return juce::Colour (0xff303234);
}
inline void drawChromeSurface (juce::Graphics& g, juce::Rectangle<float> bounds,
                               float cornerRadius, juce::Colour fill)
{
    if (bounds.isEmpty())
        return;

    const float radius = juce::jmax (0.0f, juce::jmin (cornerRadius, bounds.getHeight() * 0.5f));
    juce::Path surface;
    surface.addRoundedRectangle (bounds, radius);
    if (isBlackTexturedBlue())
    {
        g.setColour (fill);
    }
    else
    {
        juce::ColourGradient gradient (fill.brighter (0.12f), bounds.getX(), bounds.getY(),
                                       fill.darker (0.12f), bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill (gradient);
    }
    g.fillPath (surface);

    if (! isBlackTexturedBlue())
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (surface);
        for (float y = bounds.getY() + 2.0f; y < bounds.getBottom(); y += 4.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.025f));
            g.drawLine (bounds.getX() + radius * 0.5f, y,
                        bounds.getRight() - radius * 0.5f, y, 0.5f);
        }
    }

    if (! isBlackTexturedBlue())
    {
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawLine (bounds.getX() + radius, bounds.getY() + 0.5f,
                    bounds.getRight() - radius, bounds.getY() + 0.5f, 0.7f);
    }
    g.setColour (border());
    g.drawRoundedRectangle (bounds, radius, 1.0f);
}

inline float meterAmount (float gain)
{
    const float db = gain > 0.000001f
        ? 20.0f * std::log10 (gain) : -100.0f;
    return juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
}

inline juce::Colour meterColour (float amount)
{
    static constexpr std::array<std::uint32_t, 6> colours {{
        0xff2878ff, 0xff348fd1, 0xff4cae91, 0xffc1bd62, 0xffc58a4b, 0xffd66a66
    }};
    const float scaled = juce::jlimit (0.0f, 1.0f, amount) * static_cast<float> (colours.size() - 1);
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
    const float gap = 1.0f;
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
        const bool active = position < amount;
        g.setColour (active ? meterColour (position) : control().brighter (0.12f));
        g.fillRoundedRectangle (segment, juce::jmin (1.5f, segment.getHeight() * 0.5f));
    }

    g.setColour (border().withAlpha (0.8f));
    g.drawRoundedRectangle (bounds, 2.0f, 1.0f);
}

inline juce::Colour playhead()     { return text(); }
} // namespace theme
