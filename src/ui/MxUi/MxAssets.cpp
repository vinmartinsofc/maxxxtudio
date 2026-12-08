#include "MxAssets.h"

#include <MxUiBinaryData.h>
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

void MxAssets::clearCache()
{
    const juce::ScopedLock lock (cacheLock);
    imageCache.clear();
    originalImageCache.clear();
}
}
