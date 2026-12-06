#include "MxAssets.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxMeter.h"
#include "MxPanel.h"
#include "MxSkin.h"
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <cmath>

TEST_CASE ("MxUi uses the dark skin and its embedded assets", "[mx-ui]")
{
    const auto dark = mx::MxSkin::current (40, 40);
    const auto buttonFace = mx::MxAssets::getOriginalImage (mx::Asset::buttonFaceDark);
    const auto brightKnobFace = mx::MxAssets::getOriginalImage (mx::Asset::knobFaceBright);
    const auto darkKnobFace = mx::MxAssets::getOriginalImage (mx::Asset::knobCapDark);

    REQUIRE_FALSE (buttonFace.isNull());
    REQUIRE_FALSE (brightKnobFace.isNull());
    REQUIRE_FALSE (darkKnobFace.isNull());
    REQUIRE_FALSE (dark.capImage.isNull());
    REQUIRE_FALSE (dark.ledOffImage.isNull());
    REQUIRE_FALSE (dark.ledOnImage.isNull());
    REQUIRE_FALSE (dark.panelTexture.isNull());
    CHECK (dark.capImage.getWidth() == 40);
    CHECK (dark.capImage.getPixelAt (0, 0).getAlpha() == 0);
    CHECK (dark.capImage.getPixelAt (20, 20).getAlpha() > 0);
    CHECK (brightKnobFace.getPixelAt (brightKnobFace.getWidth() / 2,
                                      brightKnobFace.getHeight() / 2).getBrightness()
           > darkKnobFace.getPixelAt (darkKnobFace.getWidth() / 2,
                                      darkKnobFace.getHeight() / 2).getBrightness());
    const auto averageSaturation = [] (const juce::Image& image)
    {
        double total = 0.0;
        int samples = 0;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
            {
                const auto pixel = image.getPixelAt (x, y);
                if (pixel.getAlpha() > 240)
                {
                    total += pixel.getSaturation();
                    ++samples;
                }
            }
        return samples > 0 ? total / samples : 0.0;
    };
    CHECK (averageSaturation (brightKnobFace)
           < averageSaturation (darkKnobFace) * 0.5);
    CHECK (dark.panelTexture.getWidth() == 1024);
    CHECK (dark.panelTexture.getHeight() == 1024);
    CHECK (buttonFace.getPixelAt (0, 0).getAlpha() == 0);
    CHECK (buttonFace.getPixelAt (0, buttonFace.getHeight() / 2).getAlpha() == 0);
    CHECK (buttonFace.getPixelAt (buttonFace.getWidth() / 2, 1).getBrightness() < 0.5f);
    CHECK (buttonFace.getPixelAt (buttonFace.getWidth() / 2,
                                  buttonFace.getHeight() - 2).getBrightness() < 0.5f);
    CHECK (buttonFace.getPixelAt (buttonFace.getWidth() / 2,
                                  buttonFace.getHeight() / 2).getAlpha() == 255);
    CHECK (dark.ledOnImage.getPixelAt (8, 8).getRed()
           > dark.ledOnImage.getPixelAt (8, 8).getBlue());
    CHECK (dark.ringTop.getBrightness() > dark.ringBottom.getBrightness());
    CHECK (dark.panelTop == juce::Colour (0xff15171a));
    CHECK (dark.panelBorder == juce::Colour (0xff2a2d33));
    CHECK (dark.textureOpacity == 0.30f);
    CHECK (dark.windowBackground == juce::Colour (0xff0a0b0d));
    CHECK (dark.windowTextureTint == juce::Colours::white.withAlpha (0.05f));
    CHECK (dark.panelGradientTop == juce::Colour (0xff17191c));
    CHECK (dark.panelGradientBottom == juce::Colour (0xff121316));
    CHECK (dark.plateTopHighlight == juce::Colours::white.withAlpha (0.12f));
    CHECK (dark.plateBottomShadow == juce::Colours::black.withAlpha (0.50f));
    CHECK (dark.plateCornerGlow == juce::Colours::white.withAlpha (0.04f));
    CHECK (dark.indicatorColour == juce::Colour (0xffffb36b));
    CHECK (dark.capRimTop == juce::Colours::white.withAlpha (0.55f));
    CHECK (dark.capRimBottom == juce::Colours::white.withAlpha (0.08f));
    CHECK (dark.trackDim == juce::Colour (0xff3a1d18));
    CHECK (dark.accentStart == juce::Colour (0xffffb36b));
    CHECK (dark.accentEnd == juce::Colour (0xffe0482a));
    CHECK (dark.actionBorderTop == juce::Colour (0xffb8bcc2).withAlpha (0.70f));
    CHECK (dark.actionBorderBottom == juce::Colour (0xffb8bcc2).withAlpha (0.25f));
    CHECK (dark.meterSegmentOff == juce::Colour (0xff1f2024));
    CHECK (dark.panelTop == dark.panelBottom);
    CHECK (dark.accentStart.getRed() > dark.accentStart.getBlue());
    CHECK (dark.accentGlow.getAlpha() > 0);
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
    const auto originalTexture = mx::MxAssets::getOriginalImage (mx::Asset::panelDark);
    const auto standard = mx::MxAssets::getImage (mx::Asset::knobCapDark, 40, 32, 1.0f);
    const auto repeated = mx::MxAssets::getImage (mx::Asset::knobCapDark, 40, 32, 1.0f);
    const auto highDpi = mx::MxAssets::getImage (mx::Asset::knobCapDark, 40, 32, 2.0f);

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

TEST_CASE ("MxMeter supports stereo values and keeps setValue compatible", "[mx-ui]")
{
    mx::MxMeter meter { 12, mx::MxMeter::Mode::stereo };
    meter.setStereoLevels (-0.2f, 1.4f);

    CHECK (meter.getLeftValue() == 0.0f);
    CHECK (meter.getRightValue() == 1.0f);

    meter.setValue (0.42f);
    CHECK (meter.getValue() == 0.42f);
    CHECK (meter.getLeftValue() == 0.42f);
    CHECK (meter.getRightValue() == 0.42f);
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
