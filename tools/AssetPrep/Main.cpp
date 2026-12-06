#include <juce_graphics/juce_graphics.h>
#include <iostream>

namespace
{
constexpr int cropX = 260;
constexpr int cropY = 257;
constexpr int cropSize = 506;
constexpr int supersampling = 4;
constexpr float bezelCentreX = 512.0f;
constexpr float bezelCentreY = 510.0f;
constexpr float bezelOuterRadius = 418.5f;
constexpr float bezelCropSide = 1024.0f * 0.82f;
constexpr float bezelInnerRadius = bezelCropSide * 0.58f * 0.5f;

bool writePng (const juce::File& file, const juce::Image& image)
{
    if (file.existsAsFile())
    {
        std::cerr << "Refusing to overwrite: " << file.getFullPathName() << '\n';
        return false;
    }

    const auto directoryResult = file.getParentDirectory().createDirectory();
    if (directoryResult.failed())
    {
        std::cerr << directoryResult.getErrorMessage() << '\n';
        return false;
    }

    auto output = file.createOutputStream();
    if (output == nullptr)
    {
        std::cerr << "Could not create: " << file.getFullPathName() << '\n';
        return false;
    }

    juce::PNGImageFormat png;
    const auto written = png.writeImageToStream (image, *output);
    output->flush();
    if (! written || output->getStatus().failed())
    {
        std::cerr << "Could not write PNG: " << file.getFullPathName() << '\n';
        return false;
    }

    return true;
}

juce::Image makeCleanCap (const juce::Image& source)
{
    const auto highSize = cropSize * supersampling;
    juce::Image highResolution (juce::Image::ARGB, highSize, highSize, true);
    {
        juce::Graphics graphics (highResolution);
        juce::Path circularMask;
        circularMask.addEllipse (0.0f, 0.0f,
                                 static_cast<float> (highSize),
                                 static_cast<float> (highSize));
        graphics.reduceClipRegion (circularMask);
        graphics.drawImage (source, 0, 0, highSize, highSize,
                            cropX, cropY, cropSize, cropSize);
    }

    return highResolution.rescaled (
        cropSize, cropSize,
        juce::Graphics::ResamplingQuality::highResamplingQuality);
}

juce::Image makePreview (const juce::Image& cap, juce::Colour background)
{
    juce::Image preview (juce::Image::RGB, cap.getWidth(), cap.getHeight(), false);
    juce::Graphics graphics (preview);
    graphics.fillAll (background);
    graphics.drawImageAt (cap, 0, 0);
    return preview;
}

juce::Image makeCleanBezel (const juce::Image& source)
{
    constexpr int highScale = supersampling;
    constexpr int highSize = 1024 * highScale;
    juce::Image highResolution (juce::Image::ARGB, highSize, highSize, true);
    {
        juce::Graphics graphics (highResolution);
        juce::Path annulus;
        annulus.addEllipse (
            (bezelCentreX - bezelOuterRadius) * highScale,
            (bezelCentreY - bezelOuterRadius) * highScale,
            bezelOuterRadius * 2.0f * highScale,
            bezelOuterRadius * 2.0f * highScale);
        annulus.addEllipse (
            (bezelCentreX - bezelInnerRadius) * highScale,
            (bezelCentreY - bezelInnerRadius) * highScale,
            bezelInnerRadius * 2.0f * highScale,
            bezelInnerRadius * 2.0f * highScale);
        annulus.setUsingNonZeroWinding (false);
        graphics.reduceClipRegion (annulus);
        graphics.drawImage (source, 0, 0, highSize, highSize,
                            0, 0, source.getWidth(), source.getHeight());
    }

    return highResolution.rescaled (
        1024, 1024,
        juce::Graphics::ResamplingQuality::highResamplingQuality);
}

bool runCleanBezel (const juce::StringArray& args)
{
    if (args.size() != 6)
        return false;

    const juce::File sourceFile (args[1]);
    const juce::File capFile (args[2]);
    const juce::File outputFile (args[3]);
    const juce::File darkPreviewFile (args[4]);
    const juce::File lightPreviewFile (args[5]);
    if (! sourceFile.existsAsFile() || ! capFile.existsAsFile())
    {
        std::cerr << "Bezel source or approved cap image is missing.\n";
        return false;
    }

    const auto source = juce::ImageFileFormat::loadFrom (sourceFile);
    const auto cap = juce::ImageFileFormat::loadFrom (capFile);
    if (source.isNull() || source.getWidth() != 1024 || source.getHeight() != 1024
        || cap.isNull() || cap.getWidth() != cropSize || cap.getHeight() != cropSize)
    {
        std::cerr << "Expected 1024x1024 bezel source and 506x506 cap image.\n";
        return false;
    }

    const auto bezel = makeCleanBezel (source);
    const auto makeCompositePreview = [&] (juce::Colour background)
    {
        juce::Image preview (juce::Image::RGB, 1024, 1024, false);
        juce::Graphics graphics (preview);
        graphics.fillAll (background);
        const auto capSize = bezelInnerRadius * 2.0f;
        const auto capX = bezelCentreX - bezelInnerRadius;
        const auto capY = bezelCentreY - bezelInnerRadius;
        graphics.drawImage (cap, juce::roundToInt (capX), juce::roundToInt (capY),
                            juce::roundToInt (capSize), juce::roundToInt (capSize),
                            0, 0, cropSize, cropSize);
        graphics.drawImageAt (bezel, 0, 0);
        return preview;
    };

    if (! writePng (outputFile, bezel)
        || ! writePng (darkPreviewFile, makeCompositePreview (juce::Colour (0xff111214)))
        || ! writePng (lightPreviewFile, makeCompositePreview (juce::Colour (0xffc8cbd0))))
        return false;

    std::cout << "Wrote " << outputFile.getFullPathName()
              << " with 4x-supersampled annular transparency.\n"
              << "Wrote bezel composite previews: " << darkPreviewFile.getFullPathName()
              << " and " << lightPreviewFile.getFullPathName() << '\n';
    return true;
}
}

int main (int argc, char* argv[])
{
    const auto command = argc > 1 ? juce::String (argv[1]) : juce::String();
    if (command == "clean-bezel")
    {
        juce::StringArray args;
        for (int index = 1; index < argc; ++index)
            args.add (argv[index]);
        return runCleanBezel (args) ? 0 : 1;
    }

    if (argc != 6 || command != "clean-cap")
    {
        std::cerr << "Usage: MxUiAssetPrep clean-cap <source.jpg> <output.png>"
                     " <preview-dark.png> <preview-light.png>\n"
                     "   or: MxUiAssetPrep clean-bezel <source.jpg> <cap.png> <output.png>"
                     " <preview-dark.png> <preview-light.png>\n";
        return 2;
    }

    const juce::File sourceFile (argv[2]);
    if (! sourceFile.existsAsFile())
    {
        std::cerr << "Source file not found: " << sourceFile.getFullPathName() << '\n';
        return 1;
    }

    auto input = sourceFile.createInputStream();
    if (input == nullptr)
    {
        std::cerr << "Could not read: " << sourceFile.getFullPathName() << '\n';
        return 1;
    }

    const auto source = juce::ImageFileFormat::loadFrom (*input);
    if (source.isNull()
        || source.getWidth() < cropX + cropSize
        || source.getHeight() < cropY + cropSize)
    {
        std::cerr << "Source image is invalid or smaller than the requested crop.\n";
        return 1;
    }

    const auto cap = makeCleanCap (source);
    const auto darkPreview = makePreview (cap, juce::Colour (0xff111214));
    const auto lightPreview = makePreview (cap, juce::Colour (0xffc8cbd0));
    if (! writePng (juce::File (argv[3]), cap)
        || ! writePng (juce::File (argv[4]), darkPreview)
        || ! writePng (juce::File (argv[5]), lightPreview))
        return 1;

    std::cout << "Wrote " << argv[3] << " (" << cropSize << "x" << cropSize
              << ", 4x supersampled edge)\n"
              << "Wrote previews: " << argv[4] << " and " << argv[5] << '\n';
    return 0;
}
