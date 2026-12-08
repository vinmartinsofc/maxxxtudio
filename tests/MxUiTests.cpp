#include "MxAssets.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxMeter.h"
#include "MxMetalPlate.h"
#include "MxPanel.h"
#include "MxSkin.h"
#include "MxSkinManager.h"
#include "MxTheme.h"
#include "MxValueField.h"
#include "Theme.h"
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <cmath>

TEST_CASE ("MxUi uses the dark skin and its embedded assets", "[mx-ui]")
{
    const auto dark = mx::MxSkin::current (40, 40);
    const auto& palette = mx::MxTheme::paletteFor (
        mx::MxTheme::Variant::neutralStudioGraphite);
    const auto& silverPalette = mx::MxTheme::paletteFor (mx::MxTheme::Variant::silver);
    const auto buttonFace = mx::MxAssets::getOriginalImage (mx::Asset::buttonFaceDark);
    const auto brightKnobFace = mx::MxAssets::getOriginalImage (mx::Asset::knobFaceBright);
    const auto silverKnobFace = mx::MxAssets::getOriginalImage (mx::Asset::knobFaceSilver);
    const auto silverKnobBezel = mx::MxAssets::getOriginalImage (mx::Asset::knobBezelSilver);
    const auto darkKnobFace = mx::MxAssets::getOriginalImage (mx::Asset::knobCapDark);

    REQUIRE_FALSE (buttonFace.isNull());
    REQUIRE_FALSE (brightKnobFace.isNull());
    REQUIRE_FALSE (silverKnobFace.isNull());
    REQUIRE_FALSE (silverKnobBezel.isNull());
    REQUIRE_FALSE (darkKnobFace.isNull());
    REQUIRE_FALSE (dark.capImage.isNull());
    REQUIRE_FALSE (dark.ledOffImage.isNull());
    REQUIRE_FALSE (dark.ledOnImage.isNull());
    REQUIRE_FALSE (dark.panelTexture.isNull());
    REQUIRE_FALSE (dark.sectionTexture.isNull());
    CHECK (dark.capImage.getWidth() == 40);
    CHECK (dark.capImage.getPixelAt (0, 0).getAlpha() == 0);
    CHECK (dark.capImage.getPixelAt (20, 20).getAlpha() > 0);
    CHECK (silverKnobFace.getPixelAt (silverKnobFace.getWidth() / 2,
                                      silverKnobFace.getHeight() / 2).getAlpha() > 0);
    CHECK (silverKnobBezel.getPixelAt (silverKnobBezel.getWidth() / 2,
                                       silverKnobBezel.getHeight() / 2).getAlpha() == 0);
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
    CHECK (dark.sectionTexture.getWidth() == 1024);
    CHECK (dark.sectionTexture.getHeight() == 1024);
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
    CHECK (dark.textureOpacity == 0.30f);
    CHECK (dark.windowBackground == palette.bg_canvas);
    CHECK (dark.windowTextureTint == palette.text_secondary.withAlpha (0.05f));
    CHECK (dark.panelGradientTop == palette.bg_panel);
    CHECK (dark.panelGradientBottom == palette.bg_panel);
    CHECK (dark.plateTopHighlight == palette.pill_inactive_fg.withAlpha (0.12f));
    CHECK (dark.plateBottomShadow == palette.bg_canvas.withAlpha (0.5f));
    CHECK (dark.indicatorColour == palette.accent_neutral);
    CHECK (dark.metalKnobTickColour == silverPalette.label_text);
    CHECK (dark.metalKnobIndicatorColour == silverPalette.label_text);
    CHECK (dark.capRimTop == palette.pill_active_fg.withAlpha (0.55f));
    CHECK (dark.capRimBottom == palette.pill_active_fg.withAlpha (0.08f));
    CHECK (dark.pillInactiveBg == palette.pill_inactive_bg);
    CHECK (dark.accentStart == palette.accent_neutral);
    CHECK (dark.accentEnd == palette.accent_neutral);
    CHECK (dark.actionBorderTop == palette.pill_inactive_fg.withAlpha (0.70f));
    CHECK (dark.actionBorderBottom == palette.pill_inactive_fg.withAlpha (0.25f));
    CHECK (dark.meterGreen == mx::MxTheme::meter_green);
    CHECK (dark.meterYellow == mx::MxTheme::meter_yellow);
    CHECK (dark.meterRed == mx::MxTheme::meter_red);
    CHECK (dark.meterSegmentOff == palette.pill_inactive_bg);
    CHECK (dark.panelTop == dark.panelBottom);
    CHECK (dark.accentGlow.getAlpha() > 0);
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
    const auto& silver = mx::MxTheme::paletteFor (mx::MxTheme::Variant::silver);
    CHECK (theme::ThemeColors::variantIndex (theme::ThemeColors::Variant::silver) == 2);
    CHECK (juce::String (theme::ThemeColors::variantName (
        theme::ThemeColors::Variant::silver)) == "Silver");
    CHECK (silver.accent_neutral == juce::Colour (0xff28a9d8));
    CHECK (silver.accent_active == juce::Colour (0xff218fc5));
    CHECK (silver.accent_warning == juce::Colour (0xffe3a23b));
    CHECK (silver.accent_clip == juce::Colour (0xffdd4b4b));
    CHECK (silver.label_text == juce::Colour (0xff2a2d31));
    CHECK (silver.show_screws);
    CHECK (silver.meter_low == mx::MxTheme::meter_green);
    CHECK (silver.meter_mid == mx::MxTheme::meter_yellow);
    CHECK (silver.meter_peak == mx::MxTheme::meter_red);
    CHECK (silver.panel_gradient_top.getBrightness()
           > silver.panel_gradient_bottom.getBrightness());
    CHECK (silver.meter_well.getBrightness() < silver.bg_panel.getBrightness());

    const auto originalVariant = theme::ThemeColors::activeVariant;
    const auto originalPluginVariant = mx::MxTheme::activePluginVariant;
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
    theme::ThemeColors::setVariant (theme::ThemeColors::Variant::neutralStudioGraphite);
    const auto graphiteSkin = mx::MxSkin::current();
    CHECK (graphiteSkin.panelTint.getAlpha() == 0);
    theme::ThemeColors::setVariant (theme::ThemeColors::Variant::darkTitaniumWarmAsh);
    const auto warmSkin = mx::MxSkin::currentAppTheme();
    CHECK (warmSkin.panelTint == mx::MxTheme::warmTint (warmAsh));
    CHECK (warmSkin.capTint == mx::MxTheme::warmTint (warmAsh));
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::silver);
    const auto silverSkin = mx::MxSkin::current();
    CHECK (silverSkin.windowBackground == silver.bg_canvas);
    CHECK (silverSkin.isSilver);
    CHECK (silverSkin.showScrews);
    CHECK (silverSkin.capImage.getWidth() == 256);
    CHECK (silverSkin.bezelImage.isValid());
    CHECK (silverSkin.panelGradientTop == silver.panel_gradient_top);
    CHECK (silverSkin.sectionGradientTop == silver.section_gradient_top);
    CHECK (silverSkin.meterWell == silver.meter_well);
    CHECK (silverSkin.meterScale == silver.label_text);
    CHECK (silverSkin.accentActive == silver.accent_active);
    CHECK (silverSkin.accentWarning == silver.accent_warning);
    CHECK (silverSkin.accentClip == silver.accent_clip);
    CHECK (silverSkin.meterGreen == mx::MxTheme::meter_green);
    CHECK (silverSkin.meterYellow == mx::MxTheme::meter_yellow);
    CHECK (silverSkin.meterRed == mx::MxTheme::meter_red);
    CHECK (silverSkin.inactiveButtonText().getBrightness()
           < silverSkin.labelText.getBrightness());
    CHECK (silverSkin.inactiveTabText().getBrightness()
           < silverSkin.textSecondary.getBrightness());
    CHECK (silverSkin.inactiveTabText() != silverSkin.pillActiveFg);
    theme::ThemeColors::setVariant (originalVariant);
    mx::MxTheme::setPluginVariant (originalPluginVariant);
}

TEST_CASE ("Plugin interface theme selection is persisted independently", "[mx-ui]")
{
    for (const auto variant : { mx::MxTheme::PluginVariant::dark,
                                mx::MxTheme::PluginVariant::silver })
    {
        const auto storedIndex = mx::MxTheme::pluginVariantIndex (variant);
        CHECK (mx::MxTheme::pluginVariantFromIndex (storedIndex) == variant);
    }

    CHECK (mx::MxTheme::pluginVariantFromIndex (-1)
           == mx::MxTheme::PluginVariant::dark);
    CHECK (mx::MxTheme::pluginVariantFromIndex (2)
           == mx::MxTheme::PluginVariant::dark);
}

TEST_CASE ("Open MxUi controls follow plugin theme, not app color theme", "[mx-ui]")
{
    const auto originalAppVariant = theme::ThemeColors::activeVariant;
    const auto originalPluginVariant = mx::MxTheme::activePluginVariant;
    auto& messageManager = *juce::MessageManager::getInstance();
    juce::ignoreUnused (messageManager);

    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
    theme::ThemeColors::setVariant (theme::ThemeColors::Variant::silver);
    mx::MxValueField field ("LIVE THEME");
    field.setSize (140, 28);
    const auto darkText = field.findColour (juce::Label::textColourId);
    CHECK_FALSE (mx::MxSkin::current().isSilver);
    CHECK (mx::MxSkin::currentAppTheme().isSilver);

    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::silver);
    mx::MxSkinManager::getInstance().notifyThemeChanged();
    const auto silverText = field.findColour (juce::Label::textColourId);
    CHECK (silverText != darkText);
    CHECK (mx::MxSkin::current().isSilver);

    theme::ThemeColors::setVariant (theme::ThemeColors::Variant::neutralStudioGraphite);
    mx::MxSkinManager::getInstance().notifyThemeChanged();
    CHECK (field.findColour (juce::Label::textColourId) == silverText);
    CHECK (mx::MxSkin::current().isSilver);

    theme::ThemeColors::setVariant (originalAppVariant);
    mx::MxTheme::setPluginVariant (originalPluginVariant);
    mx::MxSkinManager::getInstance().notifyThemeChanged();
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

TEST_CASE ("MxKnob value arcs render on 36px controls in Dark and Silver", "[mx-ui]")
{
    const auto originalVariant = mx::MxTheme::activePluginVariant;
    for (const auto variant : { mx::MxTheme::PluginVariant::dark,
                                mx::MxTheme::PluginVariant::silver })
    {
        mx::MxTheme::setPluginVariant (variant);
        const auto skin = mx::MxSkin::current();
        juce::Image image (juce::Image::ARGB, 48, 48, true);
        {
            juce::Graphics graphics (image);
            graphics.fillAll (skin.windowBackground);
            mx::detail::drawKnobValueArc (
                graphics, { 24.0f, 24.0f }, 17.5f, 0.5f, skin);
        }

        const auto valuePixel = image.getPixelAt (24, 7);
        const auto unlitPixel = image.getPixelAt (42, 24);
        CHECK (valuePixel != skin.windowBackground);
        CHECK (unlitPixel != skin.windowBackground);
        CHECK (valuePixel != unlitPixel);
    }
    mx::MxTheme::setPluginVariant (originalVariant);
}

TEST_CASE ("MxInsetSection draws optional dark and light grooves", "[mx-ui]")
{
    const auto originalVariant = mx::MxTheme::activePluginVariant;
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::silver);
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
    mx::MxTheme::setPluginVariant (originalVariant);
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
    mx::MxMeter meter { mx::MxMeter::Mode::stereo };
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
