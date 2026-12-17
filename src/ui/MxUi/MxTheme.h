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

    inline static const Palette matteStudioGraphitePalette {
        juce::Colour (0xff0d0f13), juce::Colour (0xff16181e),
        juce::Colour (0xff1c1f27), juce::Colour (0xff2a2e38),
        juce::Colour (0xff282c36), juce::Colour (0xffedf0f5),
        juce::Colour (0xff2a2e38), juce::Colour (0xff3b4150),
        juce::Colour (0xffffffff), juce::Colour (0xff8ec5f0),
        juce::Colour (0xff8d95a5)
    };

    inline static const juce::Colour meter_green { 0xff34d399 };
    inline static const juce::Colour meter_yellow { 0xfffacc15 };
    inline static const juce::Colour meter_red { 0xffef4444 };

    static const Palette& palette() noexcept
    {
        return matteStudioGraphitePalette;
    }
};
}
