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
    }

    return "";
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

    auto image = getOriginalImage (asset);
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
