#include "MxAssets.h"
#include "MxBipolarMeter.h"
#include "MxCard.h"
#include "MxComboBox.h"
#include "MxDynamicRangeMeter.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxMeter.h"
#include "MxMeterBar.h"
#include "MxVuMeter.h"
#include "MxMetalPlate.h"
#include "MxPanel.h"
#include "MxPluginShell.h"
#include "MxSkin.h"
#include "MxSkinManager.h"
#include "MxTheme.h"
#include "MxValueField.h"
#include "MxValuePill.h"
#include "Fonts.h"
#include "Theme.h"
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <cmath>
#include <limits>

TEST_CASE ("MxUi uses the Matte Studio Graphite Precision skin and its embedded assets", "[mx-ui]")
{
    const auto originalVariant = theme::ThemeColors::activeVariant;
    theme::ThemeColors::setVariant (theme::ThemeColors::Variant::neutralStudioGraphite);
    const auto dark = mx::MxSkin::current (40, 40);
    const auto& palette = mx::MxTheme::paletteFor (
        mx::MxTheme::Variant::neutralStudioGraphite);
    const auto buttonFace = mx::MxAssets::getOriginalImage (mx::Asset::buttonFaceDark);
    const auto brightKnobFace = mx::MxAssets::getOriginalImage (mx::Asset::knobFaceBright);
    const auto darkKnobFace = mx::MxAssets::getOriginalImage (mx::Asset::knobCapDark);

    REQUIRE_FALSE (buttonFace.isNull());
    REQUIRE_FALSE (brightKnobFace.isNull());
    REQUIRE_FALSE (darkKnobFace.isNull());
    REQUIRE_FALSE (dark.isLava);
    REQUIRE_FALSE (dark.capImage.isNull());
    REQUIRE_FALSE (dark.ledOffImage.isNull());
    REQUIRE_FALSE (dark.ledOnImage.isNull());
    REQUIRE_FALSE (dark.panelTexture.isNull());
    REQUIRE_FALSE (dark.sectionTexture.isNull());
    CHECK (dark.capImage.getWidth() == 40);
    CHECK (dark.capImage.getPixelAt (0, 0).getAlpha() == 0);
    CHECK (dark.capImage.getPixelAt (20, 20).getAlpha() > 0);
    const auto darkCapAtSize = mx::MxAssets::getImage (
        mx::Asset::knobCapDark, 40, 40, 1.0f);
    CHECK (dark.capImage.getPixelAt (20, 20) == darkCapAtSize.getPixelAt (20, 20));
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
    CHECK (dark.panelTexture == mx::MxAssets::getOriginalImage (mx::Asset::panelDark));
    CHECK (dark.sectionTexture == mx::MxAssets::getOriginalImage (mx::Asset::sectionGraphite));
    CHECK (buttonFace.getPixelAt (0, 0).getAlpha() == 0);
    CHECK (buttonFace.getPixelAt (0, buttonFace.getHeight() / 2).getAlpha() == 0);
    CHECK (buttonFace.getPixelAt (buttonFace.getWidth() / 2, 1).getBrightness() < 0.5f);
    CHECK (buttonFace.getPixelAt (buttonFace.getWidth() / 2,
                                  buttonFace.getHeight() - 2).getBrightness() < 0.5f);
    CHECK (buttonFace.getPixelAt (buttonFace.getWidth() / 2,
                                  buttonFace.getHeight() / 2).getAlpha() == 255);
    CHECK (dark.ringTop.getBrightness() > dark.ringBottom.getBrightness());
    CHECK (dark.panelTop == palette.bg_panel);
    CHECK (dark.panelBorder == palette.pill_inactive_border);
    CHECK (dark.textureOpacity == 0.04f);
    CHECK (dark.windowBackground == palette.bg_canvas);
    CHECK (dark.windowTextureTint == palette.text_secondary.withAlpha (0.03f));
    CHECK (dark.panelGradientTop.getBrightness() >= palette.bg_panel.getBrightness());
    CHECK (dark.panelGradientBottom.getBrightness() <= palette.bg_panel.getBrightness());
    CHECK (dark.indicatorColour == juce::Colour (0xff38bdf8));
    CHECK (dark.metalKnobTickColour == palette.text_secondary);
    CHECK (dark.metalKnobIndicatorColour == juce::Colours::white);
    CHECK (dark.pillInactiveBg == palette.pill_inactive_bg);
    CHECK (dark.accent == juce::Colour (0xff38bdf8));
    CHECK (dark.accentStart == juce::Colour (0xff2563eb));
    CHECK (dark.accentEnd == juce::Colour (0xff7dd3fc));
    CHECK (dark.meterGreen == mx::MxTheme::meter_green);
    CHECK (dark.meterYellow == mx::MxTheme::meter_yellow);
    CHECK (dark.meterRed == mx::MxTheme::meter_red);
    CHECK (dark.meterSegmentOff == palette.pill_inactive_bg);
    CHECK (dark.accentGlow.getAlpha() > 0);
    theme::ThemeColors::setVariant (originalVariant);
}

TEST_CASE ("Analytical blue tokens and knob geometry match Precision Graphite", "[mx-ui]")
{
    const auto precision = mx::MxSkin::current();
    CHECK_FALSE (precision.isLava);
    CHECK (precision.lavaEmberToken == juce::Colour (0xff2563eb));
    CHECK (precision.lavaOrangeToken == juce::Colour (0xff38bdf8));
    CHECK (precision.lavaAmberToken == juce::Colour (0xff7dd3fc));
    CHECK (precision.lavaCoreToken == juce::Colour (0xffe0f2fe));
    CHECK (precision.accent == juce::Colour (0xff38bdf8));
    CHECK (precision.accentStart == juce::Colour (0xff2563eb));
    CHECK (precision.accentEnd == juce::Colour (0xff7dd3fc));
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxLavaKnob::Role::Hero) == 72);
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxLavaKnob::Role::Standard) == 48);
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxLavaKnob::Role::Compact) == 36);
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxPluginKnobSize::Hero) == 72);
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxPluginKnobSize::Main) == 48);
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxPluginKnobSize::Secondary) == 36);
}

TEST_CASE ("MxTheme provides the documented palettes and warm material tint", "[mx-ui]")
{
    const auto& graphite = mx::MxTheme::paletteFor (
        mx::MxTheme::Variant::neutralStudioGraphite);
    const auto& warmAsh = mx::MxTheme::paletteFor (
        mx::MxTheme::Variant::darkTitaniumWarmAsh);
    CHECK (graphite.bg_canvas == juce::Colour (0xff0c0c0e));
    CHECK (graphite.bg_panel == juce::Colour (0xff151518));
    CHECK (graphite.pill_inactive_bg == juce::Colour (0xff1f1f24));
    CHECK (graphite.bg_surface_hover == juce::Colour (0xff2e2e36));
    CHECK (graphite.pill_inactive_border == juce::Colour (0xff2b2b32));
    CHECK (graphite.pill_inactive_fg == juce::Colour (0xffececef));
    CHECK (graphite.pill_active_bg == juce::Colour (0xff2e2e36));
    CHECK (graphite.pill_active_border == juce::Colour (0xff5a5a66));
    CHECK (graphite.pill_active_fg == juce::Colour (0xffffffff));
    CHECK (graphite.accent_neutral == juce::Colour (0xffd4d4dc));
    CHECK (graphite.text_secondary == juce::Colour (0xff858592));
    CHECK (warmAsh.bg_canvas == juce::Colour (0xff100f0e));
    CHECK (warmAsh.bg_panel == juce::Colour (0xff181716));
    CHECK (warmAsh.pill_inactive_bg == juce::Colour (0xff232220));
    CHECK (warmAsh.bg_surface_hover == juce::Colour (0xff33312e));
    CHECK (warmAsh.pill_inactive_border == juce::Colour (0xff312f2c));
    CHECK (warmAsh.pill_inactive_fg == juce::Colour (0xffeae7e1));
    CHECK (warmAsh.pill_active_bg == juce::Colour (0xff33312e));
    CHECK (warmAsh.pill_active_border == juce::Colour (0xff6e6a63));
    CHECK (warmAsh.pill_active_fg == juce::Colour (0xfff5f3ef));
    CHECK (warmAsh.accent_neutral == juce::Colour (0xffc8c3b8));
    CHECK (warmAsh.text_secondary == juce::Colour (0xff8c877e));
    CHECK (theme::ThemeColors::palettes.size() == 2);
    CHECK (theme::ThemeColors::variantIndex (
               theme::ThemeColors::Variant::neutralStudioGraphite) == 0);
    CHECK (theme::ThemeColors::variantIndex (
               theme::ThemeColors::Variant::darkTitaniumWarmAsh) == 1);
    CHECK (theme::ThemeColors::variantFromIndex (99)
           == theme::ThemeColors::Variant::neutralStudioGraphite);
    CHECK (juce::String (theme::ThemeColors::variantName (
        theme::ThemeColors::Variant::neutralStudioGraphite)) == "Neutral Studio Graphite");
    CHECK (juce::String (theme::ThemeColors::variantName (
        theme::ThemeColors::Variant::darkTitaniumWarmAsh)) == "Dark Titanium & Warm Ash");

    const auto originalVariant = theme::ThemeColors::activeVariant;
    theme::ThemeColors::setVariant (theme::ThemeColors::Variant::neutralStudioGraphite);
    const auto graphiteSkin = mx::MxSkin::current();
    CHECK (graphiteSkin.panelTint.getAlpha() == 0);
    theme::ThemeColors::setVariant (theme::ThemeColors::Variant::darkTitaniumWarmAsh);
    const auto warmSkin = mx::MxSkin::currentAppTheme();
    CHECK (warmSkin.panelTint == mx::MxTheme::warmTint (warmAsh));
    CHECK (warmSkin.capTint == mx::MxTheme::warmTint (warmAsh));
    theme::ThemeColors::setVariant (originalVariant);
}

TEST_CASE ("Open MxUi controls follow active app color theme", "[mx-ui]")
{
    const auto originalAppVariant = theme::ThemeColors::activeVariant;
    auto& messageManager = *juce::MessageManager::getInstance();
    juce::ignoreUnused (messageManager);

    theme::ThemeColors::setVariant (theme::ThemeColors::Variant::darkTitaniumWarmAsh);
    mx::MxValueField field ("LIVE THEME");
    field.setSize (140, 28);
    const auto warmText = field.findColour (juce::Label::textColourId);

    theme::ThemeColors::setVariant (theme::ThemeColors::Variant::neutralStudioGraphite);
    mx::MxSkinManager::getInstance().notifyThemeChanged();
    CHECK (field.findColour (juce::Label::textColourId) != warmText);

    theme::ThemeColors::setVariant (originalAppVariant);
    mx::MxSkinManager::getInstance().notifyThemeChanged();
}

TEST_CASE ("Minimum text tokens and theme contrast remain readable", "[mx-ui]")
{
    CHECK (Fonts::TextTokens::minimumText >= 10.0f);
    CHECK (Fonts::TextTokens::controlLabel >= 11.0f);
    CHECK (Fonts::TextTokens::valueText >= 11.0f);
    CHECK (Fonts::TextTokens::sectionTitle >= 11.0f);
    CHECK (Fonts::TextTokens::secondaryText >= 10.0f);
    CHECK (mx::MxLayoutTokens::labelFontSize >= Fonts::TextTokens::controlLabel);
    CHECK (mx::MxLayoutTokens::valueFontSize >= Fonts::TextTokens::valueText);
    CHECK (mx::MxLayoutTokens::valueFontSize == 12.0f);
    CHECK (mx::MxLayoutTokens::headerSubtitleFontSize
           >= Fonts::TextTokens::secondaryText);
    CHECK (juce::Font (Fonts::label (8.0f)).getHeight()
           >= Fonts::TextTokens::secondaryText);
    CHECK (juce::Font (Fonts::mono (8.0f)).getHeight()
           >= Fonts::TextTokens::valueText);
    CHECK (juce::Font (Fonts::strong (8.0f)).getHeight()
           >= Fonts::TextTokens::sectionTitle);
    CHECK (juce::Font (theme::fontOptions (8.0f)).getHeight()
           >= Fonts::TextTokens::minimumText);

    const auto luminance = [] (juce::Colour colour)
    {
        const auto linear = [] (float channel)
        {
            return channel <= 0.04045f
                ? channel / 12.92f
                : std::pow ((channel + 0.055f) / 1.055f, 2.4f);
        };
        return 0.2126f * linear (colour.getFloatRed())
             + 0.7152f * linear (colour.getFloatGreen())
             + 0.0722f * linear (colour.getFloatBlue());
    };
    const auto contrast = [&luminance] (juce::Colour first, juce::Colour second)
    {
        const auto light = std::max (luminance (first), luminance (second));
        const auto dark = std::min (luminance (first), luminance (second));
        return (light + 0.05f) / (dark + 0.05f);
    };

    const auto skin = mx::MxSkin::current();
    CHECK (contrast (skin.textPrimary, skin.panelBottom)
           >= Fonts::TextTokens::normalTextContrast);
    CHECK (contrast (skin.textSecondary, skin.panelBottom)
           >= Fonts::TextTokens::secondaryTextContrast);
}

TEST_CASE ("MxValueField transparent labels have no box", "[mx-ui]")
{
    mx::MxValueField label ("TEXT LABEL");
    label.setTransparentBackground (true);
    label.setSize (120, 24);

    const auto background = juce::Colour (0xff123456);
    juce::Image image (juce::Image::ARGB, 120, 24, true);
    {
        juce::Graphics graphics (image);
        graphics.fillAll (background);
        label.paint (graphics);
    }

    CHECK (image.getPixelAt (5, 12) == background);
}

TEST_CASE ("MxValueField value role increases only numeric text", "[mx-ui]")
{
    mx::MxValueField value ("270.0 ms");
    value.setTextRole (mx::MxValueField::TextRole::Value);
    CHECK (value.getFont().getHeight()
           == juce::Font (Fonts::mono (mx::MxLayoutTokens::valueFontSize)).getHeight());

    mx::MxValueField label ("PRESET");
    const auto originalLabelHeight = label.getFont().getHeight();
    label.setTextRole (mx::MxValueField::TextRole::Secondary);
    CHECK (label.getFont().getHeight() == originalLabelHeight);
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

TEST_CASE ("MxKnob bipolar arcs start at centre and grow in either direction", "[mx-ui]")
{
    const juce::Point<float> centre (100.0f, 100.0f);
    constexpr float radius = 72.0f;
    const auto zero = mx::detail::knobValueArcPath (centre, radius, 0.5f, 0.5f);
    const auto positive = mx::detail::knobValueArcPath (centre, radius, 0.5f, 0.75f);
    const auto negative = mx::detail::knobValueArcPath (centre, radius, 0.5f, 0.25f);
    const auto expectedOrigin = mx::detail::knobIndicatorPoint (centre, radius, 0.5f);
    const auto expectedPositiveEnd = mx::detail::knobIndicatorPoint (centre, radius, 0.75f);
    const auto expectedNegativeEnd = mx::detail::knobIndicatorPoint (centre, radius, 0.25f);

    CHECK (zero.getLength() == 0.0f);
    CHECK (std::abs (positive.getLength() - negative.getLength()) < 0.01f);
    CHECK (std::abs (positive.getLength() - radius * juce::MathConstants<float>::pi * 0.375f)
           < 0.1f);
    CHECK (positive.getPointAlongPath (0.0f).getDistanceFrom (expectedOrigin) < 0.01f);
    CHECK (positive.getCurrentPosition().getDistanceFrom (expectedPositiveEnd) < 0.01f);
    CHECK (negative.getPointAlongPath (0.0f).getDistanceFrom (expectedOrigin) < 0.01f);
    CHECK (negative.getCurrentPosition().getDistanceFrom (expectedNegativeEnd) < 0.01f);
}

TEST_CASE ("MxKnob refreshes its value text after silent parameter updates", "[mx-ui]")
{
    mx::MxKnob knob ("eq_frequency", "FREQ", mx::KnobSize::S);
    juce::String parameterText = "60 Hz";
    knob.setValueTextOverride ([&parameterText] { return parameterText; });

    juce::Label* valueField = nullptr;
    for (int index = 0; index < knob.getNumChildComponents(); ++index)
        if (auto* label = dynamic_cast<juce::Label*> (knob.getChildComponent (index));
            label != nullptr && label->getName() == "eq_frequency_value")
            valueField = label;

    REQUIRE (valueField != nullptr);
    CHECK (valueField->getText() == "60 Hz");
    parameterText = "90.2 Hz";
    knob.getSlider().setValue (0.75, juce::dontSendNotification);
    CHECK (valueField->getText() == "60 Hz");
    knob.refreshValueDisplay();
    CHECK (valueField->getText() == "90.2 Hz");
}

TEST_CASE ("MxKnob value arcs render on 36px controls in Dark", "[mx-ui]")
{
    const auto skin = mx::MxSkin::current();
    const auto radius = skin.isLava
        ? mx::lavaKnobArcRadius (36.0f) : 17.5f;
    juce::Image image (juce::Image::ARGB, 48, 48, true);
    {
        juce::Graphics graphics (image);
        graphics.fillAll (skin.windowBackground);
        mx::detail::drawKnobValueArc (
            graphics, { 24.0f, 24.0f }, radius, 0.5f, skin, 36.0f);
    }

    const auto valuePixel = image.getPixelAt (
        24, juce::roundToInt (24.0f - radius));
    const auto unlitPixel = image.getPixelAt (
        juce::roundToInt (24.0f + radius), 24);
    CHECK (valuePixel != skin.windowBackground);
    CHECK (unlitPixel != skin.windowBackground);
    CHECK (valuePixel != unlitPixel);
}

TEST_CASE ("MxKnob modulation range arc renders in the current skin", "[mx-ui]")
{
    const auto skin = mx::MxSkin::current();
    juce::Image image (juce::Image::ARGB, 48, 48, true);
    {
        juce::Graphics graphics (image);
        graphics.fillAll (skin.windowBackground);
        mx::detail::drawKnobModulationRange (
            graphics, { 24.0f, 24.0f }, 15.0f, 0.25f, 0.75f, skin);
    }

    int changedPixels = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            changedPixels += image.getPixelAt (x, y) != skin.windowBackground;
    CHECK (changedPixels > 0);
}

TEST_CASE ("MxInsetSection draws optional dark and light grooves", "[mx-ui]")
{
    const auto skin = mx::MxSkin::current();
    mx::MxInsetSection section;
    section.setSkin (skin);
    section.setSize (24, 24);

    juce::Image image (juce::Image::ARGB, 24, 24, true);
    {
        juce::Graphics graphics (image);
        section.paintEntireComponent (graphics, false);
    }
    CHECK (image.getPixelAt (0, 12).getBrightness()
           < image.getPixelAt (1, 12).getBrightness());

    section.setGrooveVisible (false);
    image.clear (image.getBounds(), juce::Colours::transparentBlack);
    {
        juce::Graphics graphics (image);
        section.paintEntireComponent (graphics, false);
    }
    CHECK (image.getPixelAt (0, 12).getAlpha() == 0);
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

TEST_CASE ("MxUi pack assets support semantic SVG tinting and nine-slice caps", "[mx-ui]")
{
    const auto icon = mx::MxAssets::createSvgIcon (
        mx::MxSvgIcon::lfoSine, juce::Colour (0xffe6e8ed));
    REQUIRE (icon != nullptr);

    juce::Image source (juce::Image::ARGB, 3, 3, true);
    source.setPixelAt (0, 0, juce::Colours::red);
    source.setPixelAt (2, 0, juce::Colours::green);
    source.setPixelAt (0, 2, juce::Colours::blue);
    source.setPixelAt (2, 2, juce::Colours::yellow);
    juce::Image destination (juce::Image::ARGB, 9, 9, true);
    {
        juce::Graphics graphics (destination);
        mx::drawNineSliceImage (graphics, source, { 0.0f, 0.0f, 9.0f, 9.0f },
                                3.0f, 3.0f, { 1.0f, 1.0f, 1.0f, 1.0f });
    }

    CHECK (destination.getPixelAt (0, 0) == juce::Colours::red);
    CHECK (destination.getPixelAt (8, 0) == juce::Colours::green);
    CHECK (destination.getPixelAt (0, 8) == juce::Colours::blue);
    CHECK (destination.getPixelAt (8, 8) == juce::Colours::yellow);
}

TEST_CASE ("MxMeter supports stereo values and keeps setValue compatible", "[mx-ui]")
{
    mx::MxMeter meter { mx::MxMeter::Mode::stereo };
    meter.setStereoLevels (-0.2f, 1.4f);

    CHECK (meter.getLeftValue() == 0.0f);
    CHECK (meter.getRightValue() == 1.0f);

    meter.setValue (0.42f);
    CHECK (meter.getValue() == 0.42f);
    CHECK (meter.getLeftValue() == 0.42f);
    CHECK (meter.getRightValue() == 0.42f);
}

TEST_CASE ("MxMeter hold markers expire against a simulated clock", "[mx-ui]")
{
    mx::MxMeter meter { mx::MxMeter::Mode::stereo };
    meter.setSize (160, 180);
    meter.setStereoLevelsWithPeakHold (0.3f, 0.2f, false, 1000.0);
    meter.setStereoLevelsWithPeakHold (0.8f, 0.6f, false, 2000.0);
    meter.setStereoLevelsWithPeakHold (0.4f, 0.3f, false, 3999.0);
    CHECK (meter.getLeftPeakHoldMarker() == 0.8f);
    CHECK (meter.getRightPeakHoldMarker() == 0.6f);

    meter.setStereoLevelsWithPeakHold (0.1f, 0.2f, false, 5001.0);
    CHECK (meter.getLeftPeakHoldMarker() == 0.4f);
    CHECK (meter.getRightPeakHoldMarker() == 0.3f);

    meter.resetPeakHoldMarkers();
    CHECK (meter.getLeftPeakHoldMarker() == 0.0f);
    CHECK (meter.getRightPeakHoldMarker() == 0.0f);
}

TEST_CASE ("MxMeter hides a hold marker for a silent stereo channel", "[mx-ui]")
{
    const auto skin = mx::MxSkin::current();
    mx::MxMeter meter { mx::MxMeter::Mode::stereo };
    meter.setThemeTokenStyle (true);
    meter.setSize (160, 180);
    meter.setStereoLevelsWithPeakHold (0.5f, 0.0f, false, 1000.0);

    juce::Image image (juce::Image::ARGB, 160, 180, true);
    {
        juce::Graphics graphics (image);
        meter.paint (graphics);
    }

    CHECK (meter.getRightPeakHoldMarker() == 0.0f);
    CHECK (image.getPixelAt (120, 169) != skin.lavaCoreToken);
}

TEST_CASE ("MxBipolarMeter clamps readings and renders with the active skin", "[mx-ui]")
{
    mx::MxBipolarMeter meter;
    meter.setSize (180, 24);
    meter.setValue (1.5f);
    CHECK (meter.getValue() == 1.0f);
    meter.setValue (-1.5f);
    CHECK (meter.getValue() == -1.0f);
    meter.setValue (std::numeric_limits<float>::quiet_NaN());
    CHECK (meter.getValue() == 0.0f);

    juce::Image image (juce::Image::ARGB, 180, 24, true);
    juce::Graphics graphics (image);
    meter.paint (graphics);
    CHECK (image.isValid());
}

TEST_CASE ("MxBipolarMeter colors positive correlation green and negative red", "[mx-ui]")
{
    const auto skin = mx::MxSkin::current();
    mx::MxBipolarMeter meter;
    meter.setSkin (skin);
    meter.setColourMode (mx::MxBipolarMeter::ColourMode::correlation);
    meter.setSize (180, 36);

    juce::Image image (juce::Image::ARGB, 180, 36, true);
    meter.setValue (1.0f);
    {
        juce::Graphics graphics (image);
        meter.paint (graphics);
    }
    CHECK (image.getPixelAt (160, 9) == skin.meterGreen);

    image.clear (image.getBounds(), juce::Colours::transparentBlack);
    meter.setValue (-1.0f);
    {
        juce::Graphics graphics (image);
        meter.paint (graphics);
    }
    CHECK (image.getPixelAt (20, 9) == skin.meterRed);
}

TEST_CASE ("MxDynamicRangeMeter maps 0 to 12 dB into cyan vertical fills", "[mx-ui]")
{
    mx::MxDynamicRangeMeter meter;
    meter.setSize (160, 110);
    meter.setValues (0.0f, 12.0f);

    juce::Image image (juce::Image::ARGB, 160, 110, true);
    {
        juce::Graphics graphics (image);
        meter.paint (graphics);
    }

    CHECK (image.getPixelAt (73, 50) != mx::MxTheme::state_active);
    CHECK (image.getPixelAt (103, 50) == mx::MxTheme::state_active);

    image.clear (image.getBounds(), juce::Colours::transparentBlack);
    meter.setValues (6.0f, 0.0f);
    {
        juce::Graphics graphics (image);
        meter.paint (graphics);
    }

    CHECK (image.getPixelAt (73, 68) == mx::MxTheme::state_active);
    CHECK (image.getPixelAt (73, 28) != mx::MxTheme::state_active);
}

TEST_CASE ("MxMeterBar keeps its dB scale optional", "[mx-ui]")
{
    mx::MxMeterBar meter;
    meter.setSkin (mx::MxSkin::current());
    CHECK_FALSE (meter.isDbScaleVisible());
    CHECK (meter.getPreferredWidth() == mx::MxMeterBar::preferredWidth (false));

    meter.setDbScaleVisible (true);
    CHECK (meter.isDbScaleVisible());
    CHECK (meter.getPreferredWidth() == mx::MxMeterBar::preferredWidth (true));
    meter.setSize (meter.getPreferredWidth(), 180);
    CHECK (meter.getWidth() == mx::MxMeterBar::preferredWidth (true));
    CHECK (meter.getHeight() == 180);

    meter.setValue (0.75f);
    CHECK (meter.getValue() == 0.75f);
    meter.setValue (1.5f);
    CHECK (meter.getValue() == 1.0f);
    meter.setDbRange (20.0f);
    CHECK (meter.getDbRange() == 20.0f);
    meter.setPeakHoldEnabled (true);
    CHECK (meter.isPeakHoldEnabled());
    meter.setPeakHoldSeconds (0.70f);
}

TEST_CASE ("MxVuMeter exposes its thermodynamic constants and peak state", "[mx-ui]")
{
    mx::MxVuMeter meter;
    meter.setName ("vu_meter");
    meter.setSize (96, 96);
    meter.setTitle ("VU INPUT");
    meter.setValue (0.5f);
    CHECK (meter.getName() == "vu_meter");
    CHECK (meter.getWidth() == 96);
    CHECK (meter.getHeight() == 96);
    CHECK (meter.getValue() < 0.0f);
    CHECK (mx::MxVuMeter::vuAttackSeconds == 0.300f);
    CHECK (mx::MxVuMeter::vuReleaseSeconds == 0.300f);
    CHECK (mx::MxVuMeter::vuOvershootDecaySeconds == 0.180f);
}

TEST_CASE ("Lava spectrum draws layered heat curves and the meter latches clips", "[mx-ui]")
{
    const auto skin = mx::MxSkin::current();
    const std::vector<float> samples {
        0.08f, 0.14f, 0.22f, 0.52f, 0.35f, 0.88f, 0.43f, 0.2f, 0.11f
    };
    juce::Image image (juce::Image::ARGB, 200, 100, true);
    {
        juce::Graphics graphics (image);
        mx::drawLavaSpectrum (graphics, { 8.0f, 8.0f, 184.0f, 84.0f },
                              samples, skin);
        mx::drawLavaCurve (graphics, { 8.0f, 8.0f, 184.0f, 84.0f },
                           samples, skin);
    }

    int visiblePixels = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            visiblePixels += image.getPixelAt (x, y).getAlpha() > 0;
    CHECK (visiblePixels > 500);
    CHECK (skin.lavaClipToken == juce::Colour (0xffff3b1f));

    juce::Image curveImage (juce::Image::ARGB, 200, 100, true);
    {
        juce::Graphics graphics (curveImage);
        mx::drawLavaCurveDisplay (graphics, { 8.0f, 8.0f, 184.0f, 84.0f },
                                  samples, skin, juce::Point<float> { 100.0f, 50.0f });
    }
    CHECK (curveImage.getPixelAt (100, 50) == skin.lavaCoreToken);

    mx::MxMeter meter { mx::MxMeter::Mode::mono };
    meter.setSkin (skin);
    meter.setSize (40, 180);
    meter.setValue (0.94f);
    CHECK_FALSE (meter.isClipLatched());
    meter.setValue (1.0f);
    CHECK (meter.isClipLatched());
    CHECK (mx::MxMeter::lavaClipReleaseMilliseconds == 250);
}

TEST_CASE ("MxValuePill formats units and keeps text-readable dimensions", "[mx-ui]")
{
    CHECK (mx::MxValuePill::formatValue (
               42.0, mx::MxValuePill::Unit::percent) == "42 %");
    CHECK (mx::MxValuePill::formatValue (
               -12.0, mx::MxValuePill::Unit::decibels) == "-12.0 dB");
    CHECK (mx::MxValuePill::formatValue (
               125.5, mx::MxValuePill::Unit::milliseconds) == "125.5 ms");
    CHECK (mx::MxValuePill::formatValue (
               8200.0, mx::MxValuePill::Unit::hertz) == "8.2 kHz");
    CHECK (mx::MxValuePill::formatValue (
               270.0, mx::MxValuePill::Unit::milliseconds) == "270.0 ms");
    CHECK (mx::MxValuePill::formatValue (
               -9.4, mx::MxValuePill::Unit::decibels) == "-9.4 dB");
    CHECK (mx::MxValuePill::formatValue (
               16000.0, mx::MxValuePill::Unit::hertz) == "16.0 kHz");
    CHECK (mx::MxValuePill::formatValue (
               0.8, mx::MxValuePill::Unit::hertz) == "0.8 Hz");
    CHECK (mx::MxValuePill::formatValue (
               0.05, mx::MxValuePill::Unit::hertz) == "0.05 Hz");
    CHECK (mx::MxValuePill::formatValue (
               -0.5, mx::MxValuePill::Unit::number) == "-0.50");
    CHECK (mx::MxValuePill::preferredWidth (52.0f) >= 60);
    CHECK (mx::MxValuePill::preferredWidth (
               52.0f, mx::MxValuePill::formatValue (
                          60000.0, mx::MxValuePill::Unit::milliseconds))
           > mx::MxValuePill::preferredWidth (52.0f));
    CHECK (mx::MxValuePill::preferredHeight (52.0f) >= 18);

    mx::MxValuePill pill { mx::MxValuePill::Unit::decibels, -3.0 };
    pill.setValue (-6.5);
    CHECK (pill.getValue() == -6.5);
    CHECK (pill.getFormattedText() == "-6.5 dB");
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

TEST_CASE ("MxCard draws a cached recessed surface and lays out its icon slot", "[mx-ui]")
{
    juce::Component icon;
    mx::MxCard card ("CHARACTER", "HARMONICS");
    card.setSkin (mx::MxSkin::current());
    card.setIconComponent (&icon);
    card.setSize (320, 180);
    card.resized();

    CHECK (card.getContentBounds().getY() >= 58);
    CHECK (icon.getBounds().getWidth() == 16);
    CHECK (icon.getBounds().getHeight() == 16);

    juce::Image image (juce::Image::ARGB, 320, 180, true);
    {
        juce::Graphics graphics (image);
        card.paintEntireComponent (graphics, false);
    }
    CHECK (image.getPixelAt (160, 90).getAlpha() > 0);
}

TEST_CASE ("MxPanel texture follows the shared root origin and refreshes its cache",
           "[mx-ui]")
{
    juce::Component showcase;
    showcase.setSize (320, 520);

    mx::MxPanel first ({});
    mx::MxPanel second ({});
    mx::MxPanel third ({});
    showcase.addAndMakeVisible (first);
    showcase.addAndMakeVisible (second);
    showcase.addAndMakeVisible (third);

    const auto skin = mx::MxSkin::current();
    const auto renderPanel = [] (mx::MxPanel& panel)
    {
        juce::Image image (juce::Image::ARGB, panel.getWidth(), panel.getHeight(), true);
        juce::Graphics g (image);
        panel.paintEntireComponent (g, false);
        return image;
    };
    const auto renderExpected = [&] (int width, int height, juce::Point<int> position)
    {
        juce::Image image (juce::Image::ARGB, width, height, true);
        juce::Graphics g (image);
        mx::drawMetalPlate (g, juce::Rectangle<float> (0.0f, 0.0f,
                                                        static_cast<float> (width),
                                                        static_cast<float> (height)),
                            skin, skin.sectionTexture, { -position.x, -position.y });
        return image;
    };
    const auto imagesMatch = [] (const juce::Image& actual, const juce::Image& expected)
    {
        if (actual.getWidth() != expected.getWidth()
            || actual.getHeight() != expected.getHeight())
            return false;

        for (int y = 12; y < actual.getHeight() - 12; ++y)
            for (int x = 12; x < actual.getWidth() - 12; ++x)
                if (actual.getPixelAt (x, y) != expected.getPixelAt (x, y))
                    return false;
        return true;
    };

    first.setBounds (16, 16, 240, 120);
    second.setBounds (16, 140, 240, 120);
    third.setBounds (16, 264, 240, 120);
    CHECK (imagesMatch (renderPanel (first), renderExpected (240, 120, { 16, 16 })));
    CHECK (imagesMatch (renderPanel (second), renderExpected (240, 120, { 16, 140 })));
    CHECK (imagesMatch (renderPanel (third), renderExpected (240, 120, { 16, 264 })));

    const auto beforeMove = renderPanel (second);
    second.setTopLeftPosition (36, 156);
    const auto afterMove = renderPanel (second);
    CHECK_FALSE (imagesMatch (beforeMove, afterMove));
    CHECK (imagesMatch (afterMove, renderExpected (240, 120, { 36, 156 })));

    showcase.setSize (360, 620);
    first.setBounds (24, 20, 280, 132);
    second.setBounds (24, 156, 280, 132);
    third.setBounds (24, 292, 280, 132);
    CHECK (imagesMatch (renderPanel (first), renderExpected (280, 132, { 24, 20 })));
    CHECK (imagesMatch (renderPanel (second), renderExpected (280, 132, { 24, 156 })));
    CHECK (imagesMatch (renderPanel (third), renderExpected (280, 132, { 24, 292 })));
}

TEST_CASE ("Dark panel surfaces expose clean matte opacity and valid textures",
           "[mx-ui]")
{
    const auto skin = mx::MxSkin::current();
    CHECK (skin.textureOpacity >= 0.04f);
    CHECK (skin.textureOpacity <= 0.12f);
    CHECK (skin.panelTexture.isValid());
    CHECK (skin.sectionTexture.isValid());
}

TEST_CASE ("Dark panel and glass caches rebuild at S/M/L sizes and 100-150 percent DPI",
           "[mx-ui]")
{
    struct RestoreGlobalScale
    {
        float scale = juce::Desktop::getInstance().getGlobalScaleFactor();
        ~RestoreGlobalScale()
        {
            juce::Desktop::getInstance().setGlobalScaleFactor (scale);
        }
    } restoreScale;

    const auto skin = mx::MxSkin::current();
    constexpr std::array<mx::MxSizeClass, 3> sizes {
        mx::MxSizeClass::S, mx::MxSizeClass::M, mx::MxSizeClass::L
    };
    constexpr std::array<float, 3> scales { 1.0f, 1.25f, 1.5f };
    const auto render = [] (juce::Component& component, float scale)
    {
        juce::Image image (juce::Image::ARGB,
            juce::roundToInt (component.getWidth() * scale),
            juce::roundToInt (component.getHeight() * scale), true);
        juce::Graphics graphics (image);
        graphics.addTransform (juce::AffineTransform::scale (scale));
        component.paintEntireComponent (graphics, false);
        return image;
    };
    const auto imagesMatch = [] (const juce::Image& first, const juce::Image& second)
    {
        if (first.getWidth() != second.getWidth()
            || first.getHeight() != second.getHeight())
            return false;
        for (int y = 0; y < first.getHeight(); ++y)
            for (int x = 0; x < first.getWidth(); ++x)
                if (first.getPixelAt (x, y) != second.getPixelAt (x, y))
                    return false;
        return true;
    };

    for (const auto sizeClass : sizes)
    {
        const auto window = mx::MxPluginShell::sizeForClass (sizeClass);
        const auto panelWidth = window.x - 24;
        const auto panelHeight = window.y - 24;
        const auto displayWidth = window.x * 2 / 3;
        const auto displayHeight = window.y / 2;
        mx::MxPanel panel ({});
        mx::MxGlassDisplay display;
        panel.setSkin (skin);
        display.setSkin (skin);

        for (const auto scale : scales)
        {
            juce::Desktop::getInstance().setGlobalScaleFactor (scale);
            CHECK (std::abs (panel.getDesktopScaleFactor() - scale) < 0.001f);
            CHECK (std::abs (display.getDesktopScaleFactor() - scale) < 0.001f);
            panel.setSize (panelWidth / 2, panelHeight / 2);
            display.setSize (displayWidth / 2, displayHeight / 2);
            juce::ignoreUnused (render (panel, scale), render (display, scale));

            panel.setSize (panelWidth, panelHeight);
            display.setSize (displayWidth, displayHeight);
            const auto resizedPanel = render (panel, scale);
            const auto resizedDisplay = render (display, scale);

            mx::MxPanel freshPanel ({});
            mx::MxGlassDisplay freshDisplay;
            freshPanel.setSkin (skin);
            freshDisplay.setSkin (skin);
            freshPanel.setSize (panelWidth, panelHeight);
            freshDisplay.setSize (displayWidth, displayHeight);
            CHECK (imagesMatch (resizedPanel, render (freshPanel, scale)));
            CHECK (imagesMatch (resizedDisplay, render (freshDisplay, scale)));
        }
    }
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
