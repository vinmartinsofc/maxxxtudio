#pragma once

#include <juce_graphics/juce_graphics.h>
#include <array>
#include <algorithm>

namespace mx
{
struct MxTheme final
{
    inline static const juce::Colour state_active { 0xff218fc5 };
    inline static const juce::Colour state_warning { 0xffe3a23b };
    inline static const juce::Colour state_clip { 0xffdd4b4b };

    enum class Variant
    {
        neutralStudioGraphite,
        darkTitaniumWarmAsh,
        darkTitaniumAsh = darkTitaniumWarmAsh
    };

    enum class PluginVariant
    {
        dark,
        silver
    };

    inline static PluginVariant activePluginVariant = PluginVariant::dark;

    static int pluginVariantIndex (PluginVariant variant)
    {
        switch (variant)
        {
            case PluginVariant::dark: return 0;
            case PluginVariant::silver: return 1;
        }

        return 0;
    }

    static PluginVariant pluginVariantFromIndex (int index)
    {
        switch (index)
        {
            case 1: return PluginVariant::silver;
            default: return PluginVariant::dark;
        }
    }

    static const char* pluginVariantName (PluginVariant variant)
    {
        switch (variant)
        {
            case PluginVariant::dark: return "Dark (Lava)";
            case PluginVariant::silver: return "Silver";
        }

        return "Dark (Lava)";
    }

    static void setPluginVariant (PluginVariant variant)
    {
        activePluginVariant = pluginVariantFromIndex (pluginVariantIndex (variant));
    }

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
        juce::Colour panel_gradient_top {};
        juce::Colour panel_gradient_bottom {};
        juce::Colour shadow {};
        juce::Colour meter_well {};
        juce::Colour meter_low {};
        juce::Colour meter_mid {};
        juce::Colour meter_peak {};
        juce::Colour accent_active {};
        juce::Colour accent_warning {};
        juce::Colour accent_clip {};
        juce::Colour label_text {};
        juce::Colour section_gradient_top {};
        juce::Colour section_gradient_bottom {};
        juce::Colour groove_dark {};
        juce::Colour groove_light {};
        juce::Colour value_field_background {};
        juce::Colour value_field_border_dark {};
        juce::Colour value_field_border_light {};
        bool show_screws = false;
        float panel_texture_opacity = 0.30f;
    };

    inline static const std::array<Palette, 2> palettes {{
        {
            juce::Colour (0xff0c0c0e), juce::Colour (0xff151518),
            juce::Colour (0xff1f1f24), juce::Colour (0xff2e2e36),
            juce::Colour (0xff2b2b32), juce::Colour (0xffececef),
            juce::Colour (0xff2e2e36), juce::Colour (0xff5a5a66),
            juce::Colour (0xffffffff), juce::Colour (0xffd4d4dc),
            juce::Colour (0xff858592)
        },
        {
            juce::Colour (0xff100f0e), juce::Colour (0xff181716),
            juce::Colour (0xff232220), juce::Colour (0xff33312e),
            juce::Colour (0xff312f2c), juce::Colour (0xffeae7e1),
            juce::Colour (0xff33312e), juce::Colour (0xff6e6a63),
            juce::Colour (0xfff5f3ef), juce::Colour (0xffc8c3b8),
            juce::Colour (0xff8c877e)
        }
    }};

    inline static const Palette silverPluginPalette {
        juce::Colour (0xffb9bdc1), juce::Colour (0xffe2e4e6),
        juce::Colour (0xffd2d6d9), juce::Colour (0xfff3f4f5),
        juce::Colour (0xffa5aaaf), juce::Colour (0xff292e32),
        juce::Colour (0xffdce0e3), juce::Colour (0xff629bb2),
        juce::Colour (0xff202529), juce::Colour (0xff28a9d8),
        juce::Colour (0xff5b666e),
        juce::Colour (0xfff0f1f2), juce::Colour (0xffd2d5d8),
        juce::Colour (0xff394147), juce::Colour (0xff171b1f),
        juce::Colour (0xff34d399), juce::Colour (0xfffacc15),
        juce::Colour (0xffef4444),
        juce::Colour (0xff218fc5), juce::Colour (0xffe3a23b),
        juce::Colour (0xffdd4b4b), juce::Colour (0xff2a2d31),
        juce::Colour (0xffc9cdd0), juce::Colour (0xffb8bdc1),
        juce::Colour (0xff737b81), juce::Colour (0xfff5f6f7),
        juce::Colour (0xffe8ebed), juce::Colour (0xff899197),
        juce::Colour (0xfffafbfc), true, 0.16f
    };

    inline static const juce::Colour meter_green { 0xff34d399 };
    inline static const juce::Colour meter_yellow { 0xfffacc15 };
    inline static const juce::Colour meter_red { 0xffef4444 };

    static int variantIndex (Variant variant)
    {
        return std::clamp (static_cast<int> (variant), 0,
                           static_cast<int> (palettes.size()) - 1);
    }

    static const Palette& paletteFor (Variant variant)
    {
        return palettes[static_cast<std::size_t> (variantIndex (variant))];
    }

    static const Palette& paletteFor (PluginVariant variant)
    {
        return variant == PluginVariant::silver
            ? silverPluginPalette
            : paletteFor (Variant::neutralStudioGraphite);
    }

    static juce::Colour warmTint (const Palette& palette)
    {
        return palette.accent_neutral.withAlpha (0.055f);
    }
};

inline void drawEmbossedLabel (juce::Graphics& graphics, const juce::String& text,
                               juce::Rectangle<float> bounds, juce::Font font,
                               juce::Colour foreground, juce::Colour highlight,
                               juce::Justification justification, float tracking = 0.04f)
{
    font = font.withExtraKerningFactor (tracking);
    graphics.setFont (font);
    graphics.setColour (highlight);
    graphics.drawText (text, bounds.translated (0.0f, 1.0f), justification, true);
    graphics.setColour (foreground);
    graphics.drawText (text, bounds, justification, true);
}
}
