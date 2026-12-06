#include "MxAssets.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxPanel.h"
#include "MxSkin.h"
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <cmath>

TEST_CASE ("MxUi uses the silver skin and its embedded assets", "[mx-ui]")
{
    const auto silver = mx::MxSkin::silver (40, 40);

    REQUIRE_FALSE (silver.capImage.isNull());
    REQUIRE_FALSE (silver.bezelImage.isNull());
    REQUIRE_FALSE (silver.panelTexture.isNull());
    REQUIRE_FALSE (silver.glassTexture.isNull());
    CHECK (silver.capImage.getWidth() == 40);
    CHECK (silver.bezelImage.getWidth() == 40);
    CHECK (silver.capImage.getPixelAt (0, 0).getAlpha() == 0);
    CHECK (silver.capImage.getPixelAt (20, 20).getAlpha() > 0);
    CHECK (silver.bezelImage.getPixelAt (20, 20).getAlpha() == 0);
    CHECK (silver.panelTexture.getWidth() == 1024);
    CHECK (silver.panelTexture.getHeight() == 1024);
    CHECK (silver.glassTexture.getHeight() == 40);
    CHECK (silver.ringTop.getBrightness() > silver.ringBottom.getBrightness());
    CHECK (silver.panelTop.getBrightness() > silver.panelBottom.getBrightness());
    CHECK (mx::MxSkin::current (40, 40).ringTop == silver.ringTop);
}

TEST_CASE ("Glass texture preserves the full source image", "[mx-ui]")
{
    const auto original = mx::MxAssets::getOriginalImage (mx::Asset::displayGlass);
    const auto texture = mx::MxAssets::getImage (mx::Asset::displayGlass, 40, 40);
    REQUIRE_FALSE (original.isNull());
    REQUIRE_FALSE (texture.isNull());

    const auto expected = original.rescaled (
        40, 40, juce::Graphics::ResamplingQuality::highResamplingQuality);

    CHECK (texture.getWidth() == 40);
    CHECK (texture.getPixelAt (0, 0) == expected.getPixelAt (0, 0));
    CHECK (texture.getPixelAt (20, 20) == expected.getPixelAt (20, 20));
    CHECK (texture.getPixelAt (39, 39) == expected.getPixelAt (39, 39));
}

TEST_CASE ("Only the small silver knob face uses softened contrast", "[mx-ui]")
{
    const auto source = mx::MxAssets::getImage (mx::Asset::knobFaceSilver, 40, 40);
    const auto small = mx::MxSkin::silver (40, 40).capImage;
    const auto medium = mx::MxSkin::silver (80, 80).capImage;
    const auto mediumSource = mx::MxAssets::getImage (mx::Asset::knobFaceSilver, 80, 80);

    const auto contrastEnergy = [] (const juce::Image& image)
    {
        double energy = 0.0;
        int samples = 0;
        for (int y = 0; y < image.getHeight(); ++y)
        {
            for (int x = 0; x < image.getWidth(); ++x)
            {
                const auto pixel = image.getPixelAt (x, y);
                if (pixel.getAlpha() == 0)
                    continue;

                const auto average = (static_cast<float> (pixel.getRed())
                                    + static_cast<float> (pixel.getGreen())
                                    + static_cast<float> (pixel.getBlue())) / 3.0f;
                const auto distance = average - 127.5f;
                energy += distance * distance;
                ++samples;
            }
        }
        return energy / static_cast<double> (juce::jmax (1, samples));
    };

    REQUIRE_FALSE (source.isNull());
    CHECK (contrastEnergy (small) < contrastEnergy (source));
    CHECK (medium.getPixelAt (40, 40) == mediumSource.getPixelAt (40, 40));
}

TEST_CASE ("MxKnob arc endpoint matches its indicator angle", "[mx-ui]")
{
    constexpr std::array<float, 5> proportions { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
    const juce::Point<float> centre (100.0f, 100.0f);
    constexpr float radius = 72.0f;
    const auto angleFromTop = [centre] (juce::Point<float> point)
    {
        const auto angle = juce::radiansToDegrees (
            std::atan2 (point.y - centre.y, point.x - centre.x)) + 90.0f;
        return std::remainder (angle, 360.0f);
    };

    for (const auto proportion : proportions)
    {
        const auto expected = -135.0f + proportion * 270.0f;
        const auto arc = mx::detail::knobValueArcPath (centre, radius, proportion);
        const auto arcEndAngle = angleFromTop (arc.getCurrentPosition());
        const auto indicatorAngle = angleFromTop (
            mx::detail::knobIndicatorPoint (centre, radius, proportion));

        CHECK (std::abs (mx::knobAngle (proportion) - expected) <= 0.01f);
        CHECK (std::abs (arcEndAngle - indicatorAngle) <= 0.01f);
        CHECK (std::abs (arcEndAngle - expected) <= 0.01f);
    }

    CHECK (mx::detail::quantizedKnobProportionStep (0.0f) == 0);
    CHECK (mx::detail::quantizedKnobProportionStep (1.0f) == 256);
    CHECK (mx::detail::quantizedKnobProportionStep (0.996f) == 256);
}

TEST_CASE ("MxUi asset cache respects requested dimensions and scale", "[mx-ui]")
{
    mx::MxAssets::clearCache();
    const auto originalTexture = mx::MxAssets::getOriginalImage (mx::Asset::panelSilver);
    const auto standard = mx::MxAssets::getImage (mx::Asset::knobFaceSilver, 40, 32, 1.0f);
    const auto repeated = mx::MxAssets::getImage (mx::Asset::knobFaceSilver, 40, 32, 1.0f);
    const auto highDpi = mx::MxAssets::getImage (mx::Asset::knobFaceSilver, 40, 32, 2.0f);

    REQUIRE_FALSE (originalTexture.isNull());
    CHECK (originalTexture.getWidth() == 1024);
    CHECK (originalTexture.getHeight() == 1024);
    REQUIRE_FALSE (standard.isNull());
    CHECK (standard.getWidth() == 40);
    CHECK (standard.getHeight() == 32);
    CHECK (repeated.getWidth() == standard.getWidth());
    CHECK (repeated.getHeight() == standard.getHeight());
    CHECK (highDpi.getWidth() == 80);
    CHECK (highDpi.getHeight() == 64);
    mx::MxAssets::clearCache();
}

TEST_CASE ("MxPanel lays out visible controls below its header", "[mx-ui]")
{
    mx::MxPanel panel ("TEST PANEL", "Panel subtitle");
    juce::Component first;
    juce::Component second;
    panel.addAndMakeVisible (first);
    panel.addAndMakeVisible (second);
    panel.setSize (300, 160);

    const auto contentBounds = panel.getContentBounds();
    CHECK (contentBounds.contains (first.getBounds()));
    CHECK (contentBounds.contains (second.getBounds()));
    CHECK (first.getX() < second.getX());
}

TEST_CASE ("MxComboBox keeps its popup anchor compact inside a tall panel", "[mx-ui]")
{
    mx::MxComboBox combo ("mode");
    combo.setSize (180, 100);

    CHECK (combo.getComboBox().getHeight() == 32);
    CHECK (combo.getComboBox().getY() == 34);
}

TEST_CASE ("MxGlassDisplay paints callback content inside its frame", "[mx-ui]")
{
    mx::MxGlassDisplay display;
    display.setSize (240, 140);

    bool painterCalled = false;
    juce::Rectangle<float> paintedBounds;
    display.setContentPainter ([&] (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        painterCalled = true;
        paintedBounds = bounds;
        graphics.setColour (juce::Colours::white);
        graphics.drawLine (bounds.getX(), bounds.getCentreY(),
                           bounds.getRight(), bounds.getCentreY());
    });

    juce::Image image (juce::Image::ARGB, 240, 140, true);
    juce::Graphics graphics (image);
    display.paint (graphics);

    CHECK (painterCalled);
    CHECK (paintedBounds.getWidth() < 240.0f);
    CHECK (paintedBounds.getHeight() < 140.0f);
}
