#include "Fonts.h"
#include <mutex>

#if MAXXXTUDIO_EMBEDDED_FONTS
 #include <BinaryData.h>
#endif

namespace
{
struct TypefaceCache
{
    juce::Typeface::Ptr interRegular;
    juce::Typeface::Ptr interMedium;
    juce::Typeface::Ptr interSemiBold;
    juce::Typeface::Ptr interBold;
    juce::Typeface::Ptr jetBrainsMonoMedium;
};

TypefaceCache& typefaces()
{
    static TypefaceCache cache;
    return cache;
}

std::once_flag initialisationFlag;

#if MAXXXTUDIO_EMBEDDED_FONTS
juce::Typeface::Ptr loadTypeface (const char* resourceName, const char* displayName)
{
    int dataSize = 0;
    const auto* data = BinaryData::getNamedResource (resourceName, dataSize);
    if (data == nullptr || dataSize <= 0)
    {
        juce::Logger::writeToLog (juce::String ("MaXXXtudio: Could not load embedded ")
                                  + displayName + " font resource.");
        return {};
    }

    auto typeface = juce::Typeface::createSystemTypefaceFor (
        data, static_cast<std::size_t> (dataSize));
    if (typeface == nullptr)
        juce::Logger::writeToLog (juce::String ("MaXXXtudio: Could not create embedded ")
                                  + displayName + " typeface.");

    return typeface;
}
#endif

juce::FontOptions optionsFor (const juce::Typeface::Ptr& typeface, float size,
                              int fallbackStyle = juce::Font::plain)
{
    if (typeface != nullptr)
        return juce::FontOptions (typeface).withHeight (size);

    return juce::FontOptions (size, fallbackStyle);
}
}

namespace Fonts
{
void initialise()
{
    std::call_once (initialisationFlag, []
    {
#if MAXXXTUDIO_EMBEDDED_FONTS
        auto& cache = typefaces();
        cache.interRegular = loadTypeface ("InterRegular_ttf", "Inter Regular");
        cache.interMedium = loadTypeface ("InterMedium_ttf", "Inter Medium");
        cache.interSemiBold = loadTypeface ("InterSemiBold_ttf", "Inter SemiBold");
        cache.interBold = loadTypeface ("InterBold_ttf", "Inter Bold");
        cache.jetBrainsMonoMedium = loadTypeface ("JetBrainsMonoMedium_ttf",
                                                  "JetBrains Mono Medium");
#else
        juce::Logger::writeToLog (
            "MaXXXtudio: Embedded fonts are not available; using JUCE default fonts.");
#endif
    });
}

juce::FontOptions body (float size)
{
    initialise();
    return optionsFor (typefaces().interRegular,
                       TextTokens::atLeast (size, TextTokens::secondaryText));
}

juce::FontOptions label (float size)
{
    initialise();
    return optionsFor (typefaces().interMedium,
                       TextTokens::atLeast (size, TextTokens::secondaryText));
}

juce::FontOptions heading (float size)
{
    initialise();
    return optionsFor (typefaces().interSemiBold,
                       TextTokens::atLeast (size, TextTokens::sectionTitle),
                       juce::Font::bold);
}

juce::FontOptions strong (float size)
{
    initialise();
    return optionsFor (typefaces().interBold,
                       TextTokens::atLeast (size, TextTokens::sectionTitle),
                       juce::Font::bold);
}

juce::FontOptions mono (float size)
{
    initialise();
    return optionsFor (typefaces().jetBrainsMonoMedium,
                       TextTokens::atLeast (size, TextTokens::valueText));
}
}
