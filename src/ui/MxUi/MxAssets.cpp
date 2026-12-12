#include "MxAssets.h"

#include <MxUiBinaryData.h>
#include <functional>
#include <map>
#include <tuple>

namespace
{
using CacheKey = std::tuple<int, int, int, int, int, int>;

juce::CriticalSection cacheLock;
std::map<CacheKey, juce::Image> imageCache;
std::map<int, juce::Image> originalImageCache;

const char* resourceName (mx::Asset asset)
{
    switch (asset)
    {
        case mx::Asset::buttonFaceDark: return "button_face_png";
        case mx::Asset::knobFaceBright: return "knob_face_bright_png";
        case mx::Asset::knobFaceSilver: return "knob_face_silver_png";
        case mx::Asset::knobBezelSilver: return "knob_bezel_png";
        case mx::Asset::knobCapDark: return "knob_cap_dark_png";
        case mx::Asset::ledOffDark:  return "led_off_dark_png";
        case mx::Asset::ledOnDark:   return "led_on_dark_png";
        case mx::Asset::panelDark:   return "panel_dark_2_jpg";
        case mx::Asset::panelSilver: return "panel_silver_jpg";
        case mx::Asset::panelSilverSoft: return "panel_silver_2_jpg";
        case mx::Asset::sectionGraphite: return "section_graphite_jpg";
        case mx::Asset::panelDarkSeamless: return "panel_dark_seamless_png";
        case mx::Asset::sectionGraphiteSeamless: return "section_graphite_seamless_png";
        case mx::Asset::lavaKnobBackplate36: return "knob_backplate_36_png";
        case mx::Asset::lavaKnobBackplate36HighRes: return "knob_backplate_36_2x_png";
        case mx::Asset::lavaKnobBackplate48: return "knob_backplate_48_png";
        case mx::Asset::lavaKnobBackplate48HighRes: return "knob_backplate_48_2x_png";
        case mx::Asset::lavaKnobBackplate72: return "knob_backplate_72_png";
        case mx::Asset::lavaKnobBackplate72HighRes: return "knob_backplate_72_2x_png";
        case mx::Asset::lavaKnobCap36: return "knob_cap_nopointer_36_png";
        case mx::Asset::lavaKnobCap36HighRes: return "knob_cap_nopointer_36_2x_png";
        case mx::Asset::lavaKnobCap48: return "knob_cap_nopointer_48_png";
        case mx::Asset::lavaKnobCap48HighRes: return "knob_cap_nopointer_48_2x_png";
        case mx::Asset::lavaKnobCap72: return "knob_cap_nopointer_72_png";
        case mx::Asset::lavaKnobCap72HighRes: return "knob_cap_nopointer_72_2x_png";
        case mx::Asset::lavaCarbonWeave: return "carbon_weave_512_png";
        case mx::Asset::lavaPanelCard: return "panel_card_9slice_png";
        case mx::Asset::lavaPanelCardHighRes: return "panel_card_9slice_2x_png";
        case mx::Asset::lavaMeterFillHighRes: return "meter_fill_lava_2x_png";
        case mx::Asset::lavaMeterWellHighRes: return "meter_well_bg_2x_png";
        case mx::Asset::lavaMeterFill: return "meter_fill_lava_png";
        case mx::Asset::lavaMeterWell: return "meter_well_bg_png";
        case mx::Asset::lavaDropdownNormal: return "dropdown_bg_normal_png";
        case mx::Asset::lavaDropdownNormalHighRes: return "dropdown_bg_normal_2x_png";
        case mx::Asset::lavaDropdownHover: return "dropdown_bg_hover_png";
        case mx::Asset::lavaDropdownHoverHighRes: return "dropdown_bg_hover_2x_png";
        case mx::Asset::lavaPushButtonNormal: return "push_btn_small_normal_png";
        case mx::Asset::lavaPushButtonNormalHighRes: return "push_btn_small_normal_2x_png";
        case mx::Asset::lavaPushButtonHover: return "push_btn_small_hover_png";
        case mx::Asset::lavaPushButtonHoverHighRes: return "push_btn_small_hover_2x_png";
        case mx::Asset::lavaPushButtonActive: return "push_btn_small_active_png";
        case mx::Asset::lavaPushButtonActiveHighRes: return "push_btn_small_active_2x_png";
        case mx::Asset::lavaPushButtonDisabled: return "push_btn_small_disabled_png";
        case mx::Asset::lavaPushButtonDisabledHighRes: return "push_btn_small_disabled_2x_png";
        case mx::Asset::lavaToggleOff: return "pill_toggle_off_png";
        case mx::Asset::lavaToggleOffHighRes: return "pill_toggle_off_2x_png";
        case mx::Asset::lavaToggleOn: return "pill_toggle_on_png";
        case mx::Asset::lavaToggleOnHighRes: return "pill_toggle_on_2x_png";
        case mx::Asset::lavaModePillInactive: return "mode_pill_inactive_png";
        case mx::Asset::lavaModePillInactiveHighRes: return "mode_pill_inactive_2x_png";
        case mx::Asset::lavaModePillActive: return "mode_pill_active_png";
        case mx::Asset::lavaModePillActiveHighRes: return "mode_pill_active_2x_png";
        case mx::Asset::lavaTabBarBackground: return "tab_bar_bg_png";
        case mx::Asset::lavaTabBarBackgroundHighRes: return "tab_bar_bg_2x_png";
        case mx::Asset::lavaTabInactive: return "tab_item_inactive_png";
        case mx::Asset::lavaTabInactiveHighRes: return "tab_item_inactive_2x_png";
        case mx::Asset::lavaTabHover: return "tab_item_hover_png";
        case mx::Asset::lavaTabHoverHighRes: return "tab_item_hover_2x_png";
        case mx::Asset::lavaTabActive: return "tab_item_active_png";
        case mx::Asset::lavaTabActiveHighRes: return "tab_item_active_2x_png";
        case mx::Asset::lavaTabDisabled: return "tab_item_disabled_png";
        case mx::Asset::lavaTabDisabledHighRes: return "tab_item_disabled_2x_png";
        case mx::Asset::lavaMeterScaleDb: return "meter_scale_db_png";
        case mx::Asset::lavaMeterScaleDbHighRes: return "meter_scale_db_2x_png";
        case mx::Asset::lavaDisplayScreenFrame: return "display_screen_frame_png";
        case mx::Asset::lavaDisplayScreenFrameHighRes: return "display_screen_frame_2x_png";
        case mx::Asset::lavaHeaderBarBackground: return "header_bar_bg_png";
        case mx::Asset::lavaHeaderBarBackgroundHighRes: return "header_bar_bg_2x_png";
        case mx::Asset::lavaPadEmpty: return "pad_empty_png";
        case mx::Asset::lavaPadEmptyHighRes: return "pad_empty_2x_png";
        case mx::Asset::lavaPadLoaded: return "pad_loaded_png";
        case mx::Asset::lavaPadLoadedHighRes: return "pad_loaded_2x_png";
        case mx::Asset::lavaPadHover: return "pad_hover_png";
        case mx::Asset::lavaPadHoverHighRes: return "pad_hover_2x_png";
        case mx::Asset::lavaPadSelected: return "pad_selected_png";
        case mx::Asset::lavaPadSelectedHighRes: return "pad_selected_2x_png";
        case mx::Asset::lavaPadPressed: return "pad_pressed_png";
        case mx::Asset::lavaPadPressedHighRes: return "pad_pressed_2x_png";
        case mx::Asset::lavaPadSelectedRimMask: return "pad_selected_rim_mask_png";
        case mx::Asset::lavaPadSelectedRimMaskHighRes: return "pad_selected_rim_mask_2x_png";
        case mx::Asset::lavaPadLedMask: return "pad_led_mask_png";
        case mx::Asset::lavaPadLedMaskHighRes: return "pad_led_mask_2x_png";
    }

    return "";
}

const char* resourceName (mx::MxSvgIcon icon, int size)
{
    switch (icon)
    {
        case mx::MxSvgIcon::previous: return size <= 20 ? "icon_prev_20_svg" : "icon_prev_24_svg";
        case mx::MxSvgIcon::next: return size <= 20 ? "icon_next_20_svg" : "icon_next_24_svg";
        case mx::MxSvgIcon::link: return size <= 20 ? "icon_link_20_svg" : "icon_link_24_svg";
        case mx::MxSvgIcon::settings: return size <= 20 ? "icon_settings_20_svg" : "icon_settings_24_svg";
        case mx::MxSvgIcon::select: return size <= 20 ? "icon_select_20_svg" : "icon_select_24_svg";
        case mx::MxSvgIcon::magnet: return size <= 20 ? "icon_magnet_20_svg" : "icon_magnet_24_svg";
        case mx::MxSvgIcon::pointToPoint: return size <= 20 ? "icon_point_to_point_20_svg" : "icon_point_to_point_24_svg";
        case mx::MxSvgIcon::curveLinear: return size <= 20 ? "icon_curve_linear_20_svg" : "icon_curve_linear_24_svg";
        case mx::MxSvgIcon::curveSmooth: return size <= 20 ? "icon_curve_smooth_20_svg" : "icon_curve_smooth_24_svg";
        case mx::MxSvgIcon::curveSCurve: return size <= 20 ? "icon_curve_scurve_20_svg" : "icon_curve_scurve_24_svg";
        case mx::MxSvgIcon::grid: return size <= 20 ? "icon_grid_20_svg" : "icon_grid_24_svg";
        case mx::MxSvgIcon::undo: return size <= 20 ? "icon_undo_20_svg" : "icon_undo_24_svg";
        case mx::MxSvgIcon::redo: return size <= 20 ? "icon_redo_20_svg" : "icon_redo_24_svg";
        case mx::MxSvgIcon::trash: return size <= 20 ? "icon_trash_20_svg" : "icon_trash_24_svg";
        case mx::MxSvgIcon::power: return size <= 20 ? "icon_power_20_svg" : "icon_power_24_svg";
        case mx::MxSvgIcon::eqBell: return "icon_eq_bell_svg";
        case mx::MxSvgIcon::eqHighShelf: return "icon_eq_highshelf_svg";
        case mx::MxSvgIcon::eqLowShelf: return "icon_eq_lowshelf_svg";
        case mx::MxSvgIcon::lfoSaw: return "icon_lfo_saw_svg";
        case mx::MxSvgIcon::lfoSine: return "icon_lfo_sine_svg";
        case mx::MxSvgIcon::lfoSquare: return "icon_lfo_square_svg";
        case mx::MxSvgIcon::lfoTriangle: return "icon_lfo_triangle_svg";
        case mx::MxSvgIcon::stereoWidth: return "icon_stereo_width_svg";
    }

    return "";
}

mx::Asset highResolutionAsset (mx::Asset asset)
{
    switch (asset)
    {
        case mx::Asset::lavaKnobBackplate36: return mx::Asset::lavaKnobBackplate36HighRes;
        case mx::Asset::lavaKnobBackplate48: return mx::Asset::lavaKnobBackplate48HighRes;
        case mx::Asset::lavaKnobBackplate72: return mx::Asset::lavaKnobBackplate72HighRes;
        case mx::Asset::lavaKnobCap36: return mx::Asset::lavaKnobCap36HighRes;
        case mx::Asset::lavaKnobCap48: return mx::Asset::lavaKnobCap48HighRes;
        case mx::Asset::lavaKnobCap72: return mx::Asset::lavaKnobCap72HighRes;
        case mx::Asset::lavaPanelCard: return mx::Asset::lavaPanelCardHighRes;
        case mx::Asset::lavaDropdownNormal: return mx::Asset::lavaDropdownNormalHighRes;
        case mx::Asset::lavaDropdownHover: return mx::Asset::lavaDropdownHoverHighRes;
        case mx::Asset::lavaPushButtonNormal: return mx::Asset::lavaPushButtonNormalHighRes;
        case mx::Asset::lavaPushButtonHover: return mx::Asset::lavaPushButtonHoverHighRes;
        case mx::Asset::lavaPushButtonActive: return mx::Asset::lavaPushButtonActiveHighRes;
        case mx::Asset::lavaPushButtonDisabled: return mx::Asset::lavaPushButtonDisabledHighRes;
        case mx::Asset::lavaToggleOff: return mx::Asset::lavaToggleOffHighRes;
        case mx::Asset::lavaToggleOn: return mx::Asset::lavaToggleOnHighRes;
        case mx::Asset::lavaModePillInactive: return mx::Asset::lavaModePillInactiveHighRes;
        case mx::Asset::lavaModePillActive: return mx::Asset::lavaModePillActiveHighRes;
        case mx::Asset::lavaTabBarBackground: return mx::Asset::lavaTabBarBackgroundHighRes;
        case mx::Asset::lavaTabInactive: return mx::Asset::lavaTabInactiveHighRes;
        case mx::Asset::lavaTabHover: return mx::Asset::lavaTabHoverHighRes;
        case mx::Asset::lavaTabActive: return mx::Asset::lavaTabActiveHighRes;
        case mx::Asset::lavaTabDisabled: return mx::Asset::lavaTabDisabledHighRes;
        case mx::Asset::lavaMeterScaleDb: return mx::Asset::lavaMeterScaleDbHighRes;
        case mx::Asset::lavaDisplayScreenFrame: return mx::Asset::lavaDisplayScreenFrameHighRes;
        case mx::Asset::lavaHeaderBarBackground: return mx::Asset::lavaHeaderBarBackgroundHighRes;
        case mx::Asset::lavaPadEmpty: return mx::Asset::lavaPadEmptyHighRes;
        case mx::Asset::lavaPadLoaded: return mx::Asset::lavaPadLoadedHighRes;
        case mx::Asset::lavaPadHover: return mx::Asset::lavaPadHoverHighRes;
        case mx::Asset::lavaPadSelected: return mx::Asset::lavaPadSelectedHighRes;
        case mx::Asset::lavaPadPressed: return mx::Asset::lavaPadPressedHighRes;
        case mx::Asset::lavaPadSelectedRimMask:
            return mx::Asset::lavaPadSelectedRimMaskHighRes;
        case mx::Asset::lavaPadLedMask: return mx::Asset::lavaPadLedMaskHighRes;
        case mx::Asset::lavaMeterFill: return mx::Asset::lavaMeterFillHighRes;
        case mx::Asset::lavaMeterWell: return mx::Asset::lavaMeterWellHighRes;
        default: return asset;
    }
}

juce::Image loadImage (const char* name)
{
    int dataSize = 0;
    const auto* data = MxUiBinaryData::getNamedResource (name, dataSize);
    if (data == nullptr || dataSize <= 0)
    {
        juce::Logger::writeToLog (juce::String ("MxUi: missing image resource: ") + name);
        return {};
    }

    juce::MemoryInputStream stream (data, static_cast<std::size_t> (dataSize), false);
    auto image = juce::ImageFileFormat::loadFrom (stream);
    if (image.isNull())
        juce::Logger::writeToLog (juce::String ("MxUi: failed to decode image resource: ") + name);

    return image;
}

juce::Image rescaleWithMipmaps (juce::Image image, int width, int height)
{
    while (image.getWidth() > width || image.getHeight() > height)
    {
        const auto nextWidth = image.getWidth() > width
            ? juce::jmax (width, image.getWidth() / 2)
            : image.getWidth();
        const auto nextHeight = image.getHeight() > height
            ? juce::jmax (height, image.getHeight() / 2)
            : image.getHeight();
        image = image.rescaled (
            nextWidth, nextHeight,
            juce::Graphics::ResamplingQuality::highResamplingQuality);
    }

    if (image.getWidth() != width || image.getHeight() != height)
        image = image.rescaled (
            width, height,
            juce::Graphics::ResamplingQuality::highResamplingQuality);

    return image;
}

}

namespace mx
{
juce::Image MxAssets::getOriginalImage (Asset asset)
{
    const auto key = static_cast<int> (asset);
    {
        const juce::ScopedLock lock (cacheLock);
        if (const auto found = originalImageCache.find (key); found != originalImageCache.end())
            return found->second;
    }

    auto image = loadImage (resourceName (asset));
    if (image.isNull())
        return {};

    const juce::ScopedLock lock (cacheLock);
    return originalImageCache.emplace (key, image).first->second;
}

juce::Image MxAssets::getImage (Asset asset, int width, int height, float scaleFactor)
{
    if (width <= 0 || height <= 0)
        return {};

    const auto scale = juce::jmax (0.25f, scaleFactor);
    const auto scaleKey = juce::roundToInt (scale * 1000.0f);
    const auto pixelWidth = juce::jmax (1, juce::roundToInt (static_cast<float> (width) * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (static_cast<float> (height) * scale));
    const CacheKey key { static_cast<int> (asset), width, height, scaleKey,
                         pixelWidth, pixelHeight };

    {
        const juce::ScopedLock lock (cacheLock);
        if (const auto found = imageCache.find (key); found != imageCache.end())
            return found->second;
    }

    auto image = getOriginalImage (scale > 1.0f ? highResolutionAsset (asset) : asset);
    if (image.isNull())
        return {};

    image = asset != Asset::panelDark
        ? rescaleWithMipmaps (image, pixelWidth, pixelHeight)
        : image.rescaled (pixelWidth, pixelHeight,
                          juce::Graphics::ResamplingQuality::highResamplingQuality);

    const juce::ScopedLock lock (cacheLock);
    return imageCache.emplace (key, image).first->second;
}

std::unique_ptr<juce::Drawable> MxAssets::createSvgIcon (
    MxSvgIcon icon, juce::Colour colour, int size)
{
    const auto* name = resourceName (icon, size);
    int dataSize = 0;
    const auto* data = MxUiBinaryData::getNamedResource (name, dataSize);
    if (data == nullptr || dataSize <= 0)
    {
        juce::Logger::writeToLog (juce::String ("MxUi: missing SVG icon resource: ") + name);
        return {};
    }

    auto xml = juce::XmlDocument::parse (
        juce::String::fromUTF8 (static_cast<const char*> (data), dataSize));
    if (xml == nullptr)
    {
        juce::Logger::writeToLog (juce::String ("MxUi: failed to parse SVG icon: ") + name);
        return {};
    }

    const auto svgColour = juce::String ("#")
        + juce::String::toHexString (colour.getRed()).paddedLeft ('0', 2)
        + juce::String::toHexString (colour.getGreen()).paddedLeft ('0', 2)
        + juce::String::toHexString (colour.getBlue()).paddedLeft ('0', 2);
    std::function<void (juce::XmlElement&)> recolour = [&] (juce::XmlElement& element)
    {
        for (const auto* attribute : { "fill", "stroke" })
        {
            if (! element.hasAttribute (attribute))
                continue;

            const auto value = element.getStringAttribute (attribute);
            if (value != "none" && value != "transparent")
            {
                element.setAttribute (attribute, svgColour);
                if (colour.getAlpha() < 255)
                    element.setAttribute (juce::String (attribute) + "-opacity",
                                          static_cast<double> (colour.getAlpha()) / 255.0);
            }
        }

        for (auto* child = element.getFirstChildElement(); child != nullptr;
             child = child->getNextElement())
            recolour (*child);
    };
    recolour (*xml);

    auto drawable = juce::Drawable::createFromSVG (*xml);
    if (drawable == nullptr)
        juce::Logger::writeToLog (juce::String ("MxUi: failed to create SVG drawable: ") + name);
    return drawable;
}

juce::String MxAssets::getTextResource (const char* name)
{
    int dataSize = 0;
    const auto* data = MxUiBinaryData::getNamedResource (name, dataSize);
    if (data == nullptr || dataSize <= 0)
    {
        juce::Logger::writeToLog (juce::String ("MxUi: missing text resource: ") + name);
        return {};
    }
    return juce::String::fromUTF8 (static_cast<const char*> (data), dataSize);
}

void MxAssets::clearCache()
{
    const juce::ScopedLock lock (cacheLock);
    imageCache.clear();
    originalImageCache.clear();
}
}
