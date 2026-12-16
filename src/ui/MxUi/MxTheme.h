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

    static juce::Colour warmTint (const Palette& palette)
    {
        return palette.accent_neutral.withAlpha (0.055f);
    }
};
}
