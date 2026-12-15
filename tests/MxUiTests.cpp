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

TEST_CASE ("MxUi uses the dark skin and its embedded assets", "[mx-ui]")
{
    const auto originalVariant = mx::MxTheme::activePluginVariant;
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
    const auto dark = mx::MxSkin::current (40, 40);
    const auto& palette = mx::MxTheme::paletteFor (
        mx::MxTheme::Variant::neutralStudioGraphite);
    const auto buttonFace = mx::MxAssets::getOriginalImage (mx::Asset::buttonFaceDark);
    const auto brightKnobFace = mx::MxAssets::getOriginalImage (mx::Asset::knobFaceBright);
    const auto silverKnobFace = mx::MxAssets::getOriginalImage (mx::Asset::knobFaceSilver);
    const auto silverKnobBezel = mx::MxAssets::getOriginalImage (mx::Asset::knobBezelSilver);
    const auto darkKnobFace = mx::MxAssets::getOriginalImage (mx::Asset::knobCapDark);
    const auto lavaBackplate = mx::MxAssets::getOriginalImage (
        mx::Asset::lavaKnobBackplate72);
    const auto lavaCap = mx::MxAssets::getOriginalImage (mx::Asset::lavaKnobCap72);
    const auto lavaCapHiDpi = mx::MxAssets::getImage (
        mx::Asset::lavaKnobCap72, 72, 72, 2.0f);

    REQUIRE_FALSE (buttonFace.isNull());
    REQUIRE_FALSE (brightKnobFace.isNull());
    REQUIRE_FALSE (silverKnobFace.isNull());
    REQUIRE_FALSE (silverKnobBezel.isNull());
    REQUIRE_FALSE (darkKnobFace.isNull());
    REQUIRE_FALSE (lavaBackplate.isNull());
    REQUIRE_FALSE (lavaCap.isNull());
    REQUIRE_FALSE (lavaCapHiDpi.isNull());
    REQUIRE (dark.lavaDropdownNormalImage.isValid());
    REQUIRE (dark.lavaPushButtonNormalImage.isValid());
    REQUIRE (dark.lavaPushButtonDisabledImage.isValid());
    REQUIRE (dark.lavaToggleOnImage.isValid());
    REQUIRE (dark.lavaModePillActiveImage.isValid());
    REQUIRE (dark.lavaTabActiveImage.isValid());
    REQUIRE (dark.lavaMeterScaleImage.isValid());
    REQUIRE (dark.lavaDisplayScreenFrameImage.isValid());
    REQUIRE (dark.lavaPanelCardImage.isValid());
    REQUIRE (dark.lavaHeaderBarImage.isValid());
    REQUIRE_FALSE (dark.capImage.isNull());
    REQUIRE_FALSE (dark.ledOffImage.isNull());
    REQUIRE_FALSE (dark.ledOnImage.isNull());
    REQUIRE_FALSE (dark.panelTexture.isNull());
    REQUIRE_FALSE (dark.sectionTexture.isNull());
    CHECK (dark.capImage.getWidth() == 40);
    CHECK (lavaBackplate.getWidth() == 72);
    CHECK (lavaCap.getWidth() == 72);
    CHECK (lavaCapHiDpi.getWidth() == 144);
    CHECK (dark.capImage.getPixelAt (0, 0).getAlpha() == 0);
    CHECK (dark.capImage.getPixelAt (20, 20).getAlpha() > 0);
    const auto darkCapAtSize = mx::MxAssets::getImage (
        mx::Asset::knobCapDark, 40, 40, 1.0f);
    CHECK (dark.capImage.getPixelAt (20, 20) == darkCapAtSize.getPixelAt (20, 20));
    CHECK_FALSE (dark.bezelImage.isValid());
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
    CHECK (dark.panelTexture.getWidth() == 512);
    CHECK (dark.panelTexture.getHeight() == 512);
    CHECK (dark.sectionTexture.getWidth() == 512);
    CHECK (dark.sectionTexture.getHeight() == 512);
    CHECK (dark.panelTexture == mx::MxAssets::getOriginalImage (
        mx::Asset::lavaCarbonWeave));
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
    CHECK (dark.textureOpacity == 0.20f);
    CHECK (dark.windowBackground == palette.bg_canvas);
    CHECK (dark.windowTextureTint == palette.text_secondary.withAlpha (0.05f));
    CHECK (dark.panelGradientTop == palette.bg_panel);
    CHECK (dark.panelGradientBottom == palette.bg_panel);
    CHECK (dark.plateTopHighlight == palette.pill_inactive_fg.withAlpha (0.12f));
    CHECK (dark.plateBottomShadow == palette.bg_canvas.withAlpha (0.5f));
    CHECK (dark.indicatorColour == palette.accent_neutral);
    CHECK (dark.metalKnobTickColour == palette.text_secondary);
    CHECK (dark.metalKnobIndicatorColour == mx::MxSkin::lavaCore);
    CHECK (dark.capRimTop == palette.pill_active_fg.withAlpha (0.55f));
    CHECK (dark.capRimBottom == palette.pill_active_fg.withAlpha (0.08f));
    CHECK (dark.pillInactiveBg == palette.pill_inactive_bg);
    CHECK (dark.accentStart == mx::MxSkin::lavaEmber);
    CHECK (dark.accentEnd == mx::MxSkin::lavaCore);
    CHECK (dark.actionBorderTop == palette.pill_inactive_fg.withAlpha (0.70f));
    CHECK (dark.actionBorderBottom == palette.pill_inactive_fg.withAlpha (0.25f));
    CHECK (dark.meterGreen == mx::MxTheme::meter_green);
    CHECK (dark.meterYellow == mx::MxTheme::meter_yellow);
    CHECK (dark.meterRed == mx::MxTheme::meter_red);
    CHECK (dark.meterSegmentOff == palette.pill_inactive_bg);
    CHECK (dark.lavaMeterScaleImage.getWidth() == 36);
    CHECK (dark.lavaDisplayScreenFrameImage.getWidth() == 340);
    CHECK (dark.lavaHeaderBarImage.getHeight() == 44);
    CHECK (dark.panelTop == dark.panelBottom);
    CHECK (dark.accentGlow.getAlpha() > 0);
    mx::MxTheme::setPluginVariant (originalVariant);
}

TEST_CASE ("Lava accents are limited to Dark while Silver stays blue", "[mx-ui]")
{
    const auto originalVariant = mx::MxTheme::activePluginVariant;
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
    const auto lava = mx::MxSkin::current();
    CHECK (lava.isLava);
    CHECK (lava.lavaEmberToken == juce::Colour (0xffb3200f));
    CHECK (lava.lavaOrangeToken == juce::Colour (0xffff6a1a));
    CHECK (lava.lavaAmberToken == juce::Colour (0xffffc24a));
    CHECK (lava.lavaCoreToken == juce::Colour (0xffffe2a8));
    CHECK (lava.lavaTrackToken == juce::Colour (0xff2a1612));
    CHECK (lava.lavaGlowToken == juce::Colour (0x8cff6a1a));
    CHECK (lava.accent == lava.lavaOrangeToken);
    CHECK (lava.accentGlow == lava.lavaGlowToken);
    CHECK (lava.accentStart == lava.lavaEmberToken);
    CHECK (lava.accentEnd == lava.lavaCoreToken);
    CHECK (lava.accentGradientStart == lava.lavaEmberToken);
    CHECK (lava.accentGradientEnd == lava.lavaAmberToken);
    CHECK (std::abs (mx::lavaArcThicknessForDiameter (72.0f) - 4.6656f) < 0.001f);
    CHECK (std::abs (mx::lavaArcThicknessForDiameter (48.0f) - 3.1104f) < 0.001f);
    CHECK (std::abs (mx::lavaArcThicknessForDiameter (36.0f) - 2.3328f) < 0.001f);
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxLavaKnob::Role::Hero) == 72);
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxLavaKnob::Role::Standard) == 48);
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxLavaKnob::Role::Compact) == 36);
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxPluginKnobSize::Hero) == 72);
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxPluginKnobSize::Main) == 48);
    CHECK (mx::MxLavaKnob::diameterFor (mx::MxPluginKnobSize::Secondary) == 36);
    CHECK (mx::lavaKnobCapRadius (72.0f) / mx::lavaKnobCapRadius (36.0f) >= 1.6f);
    CHECK ((mx::MxSkin::lavaArcGlowWidthIncrease
            == std::array<float, 3> { 8.0f, 5.0f, 2.0f }));
    CHECK ((mx::MxSkin::lavaArcGlowAlpha
            == std::array<float, 3> { 0.08f, 0.15f, 0.28f }));
    for (const auto diameter : { 72.0f, 48.0f, 36.0f })
    {
        const auto capRadius = mx::lavaKnobCapRadius (diameter);
        const auto outerRadius = mx::lavaKnobOuterRadius (diameter);
        const auto arcRadius = mx::lavaKnobArcRadius (diameter);
        const auto thickness = mx::lavaArcThicknessForDiameter (diameter);
        CHECK (std::abs (2.0f * capRadius / diameter - 0.72f) < 0.001f);
        CHECK (arcRadius - thickness * 0.5f > capRadius);
        CHECK (arcRadius + thickness * 0.5f < outerRadius);
        for (std::size_t layer = 0; layer < mx::MxSkin::lavaArcGlowAlpha.size(); ++layer)
            CHECK (arcRadius + mx::lavaArcGlowStrokeWidth (diameter, layer) * 0.5f
                   <= outerRadius + 0.001f);
    }

    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::silver);
    const auto silver = mx::MxSkin::current();
    const auto& palette = mx::MxTheme::paletteFor (mx::MxTheme::PluginVariant::silver);
    CHECK (silver.accent == palette.accent_active);
    CHECK (silver.accentGlow == palette.accent_active);
    CHECK (silver.accentGradientStart == palette.accent_active);
    CHECK (silver.accentGradientEnd == palette.accent_active);
    CHECK_FALSE (silver.isLava);
    CHECK (silver.lavaEmberToken == lava.lavaEmberToken);
    CHECK (silver.lavaOrangeToken == lava.lavaOrangeToken);
    CHECK (silver.lavaAmberToken == lava.lavaAmberToken);
    CHECK (silver.lavaTrackToken == lava.lavaTrackToken);
    CHECK (silver.lavaGlowToken == lava.lavaGlowToken);
    mx::MxTheme::setPluginVariant (originalVariant);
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
    CHECK (theme::ThemeColors::variantFromIndex (2)
           == theme::ThemeColors::Variant::neutralStudioGraphite);
    CHECK (juce::String (theme::ThemeColors::variantName (
        theme::ThemeColors::Variant::neutralStudioGraphite)) == "Neutral Studio Graphite");
    CHECK (juce::String (theme::ThemeColors::variantName (
        theme::ThemeColors::Variant::darkTitaniumWarmAsh)) == "Dark Titanium & Warm Ash");
    const auto& silver = mx::MxTheme::paletteFor (mx::MxTheme::PluginVariant::silver);
    CHECK (juce::String (mx::MxTheme::pluginVariantName (
        mx::MxTheme::PluginVariant::silver)) == "Silver");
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
    CHECK (silverSkin.textureOpacity == silver.panel_texture_opacity);
    CHECK (silverSkin.panelTexture.getWidth() == 1024);
    CHECK (silverSkin.sectionTexture.getWidth() == 1024);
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

    CHECK (mx::MxTheme::pluginVariantIndex (mx::MxTheme::PluginVariant::silver) == 1);
    CHECK (mx::MxTheme::pluginVariantFromIndex (1)
           == mx::MxTheme::PluginVariant::silver);
    CHECK (mx::MxTheme::pluginVariantFromIndex (-1)
           == mx::MxTheme::PluginVariant::dark);
    CHECK (mx::MxTheme::pluginVariantFromIndex (3)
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
    theme::ThemeColors::setVariant (theme::ThemeColors::Variant::darkTitaniumWarmAsh);
    mx::MxValueField field ("LIVE THEME");
    field.setSize (140, 28);
    const auto darkText = field.findColour (juce::Label::textColourId);
    CHECK_FALSE (mx::MxSkin::current().isSilver);
    CHECK_FALSE (mx::MxSkin::currentAppTheme().isSilver);

    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::silver);
    mx::MxSkinManager::getInstance().notifyThemeChanged();
    const auto silverText = field.findColour (juce::Label::textColourId);
    CHECK (silverText != darkText);
    CHECK (mx::MxSkin::current().isSilver);
    CHECK_FALSE (mx::MxSkin::currentAppTheme().isSilver);

    theme::ThemeColors::setVariant (theme::ThemeColors::Variant::neutralStudioGraphite);
    mx::MxSkinManager::getInstance().notifyThemeChanged();
    CHECK (field.findColour (juce::Label::textColourId) == silverText);
    CHECK (mx::MxSkin::current().isSilver);
    CHECK_FALSE (mx::MxSkin::currentAppTheme().isSilver);

    theme::ThemeColors::setVariant (originalAppVariant);
    mx::MxTheme::setPluginVariant (originalPluginVariant);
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

    const auto originalVariant = mx::MxTheme::activePluginVariant;
    for (const auto variant : { mx::MxTheme::PluginVariant::dark,
                                mx::MxTheme::PluginVariant::silver })
    {
        mx::MxTheme::setPluginVariant (variant);
        const auto skin = mx::MxSkin::current();
        CHECK (contrast (skin.textPrimary, skin.panelBottom)
               >= Fonts::TextTokens::normalTextContrast);
        CHECK (contrast (skin.textSecondary, skin.panelBottom)
               >= Fonts::TextTokens::secondaryTextContrast);
    }
    mx::MxTheme::setPluginVariant (originalVariant);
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

TEST_CASE ("MxKnob value arcs render on 36px controls in Dark and Silver", "[mx-ui]")
{
    const auto originalVariant = mx::MxTheme::activePluginVariant;
    for (const auto variant : { mx::MxTheme::PluginVariant::dark,
                                mx::MxTheme::PluginVariant::silver })
    {
        mx::MxTheme::setPluginVariant (variant);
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
    mx::MxTheme::setPluginVariant (originalVariant);
}

TEST_CASE ("MxKnob modulation range arc renders in the current skin", "[mx-ui]")
{
    const auto originalVariant = mx::MxTheme::activePluginVariant;
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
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
    const auto originalVariant = mx::MxTheme::activePluginVariant;
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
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

    mx::MxTheme::setPluginVariant (originalVariant);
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
    const auto originalVariant = mx::MxTheme::activePluginVariant;
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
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
    mx::MxTheme::setPluginVariant (originalVariant);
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
    const auto originalVariant = mx::MxTheme::activePluginVariant;
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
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
    mx::MxTheme::setPluginVariant (originalVariant);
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
    const auto originalVariant = mx::MxTheme::activePluginVariant;
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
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
    mx::MxTheme::setPluginVariant (originalVariant);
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

TEST_CASE ("Dark texture tiles wrap cleanly while Silver keeps its original textures",
           "[mx-ui]")
{
    const auto originalVariant = mx::MxTheme::activePluginVariant;
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
    const auto lava = mx::MxSkin::current();
    CHECK (lava.textureOpacity >= 0.15f);
    CHECK (lava.textureOpacity <= 0.25f);
    CHECK (lava.panelTexture.getWidth() == 512);
    CHECK (lava.sectionTexture.getWidth() == 512);

    const auto averageDifference = [] (const juce::Image& image, bool horizontal,
                                       bool acrossTileSeam)
    {
        const auto first = acrossTileSeam ? 0 : 1;
        const auto second = acrossTileSeam
            ? (horizontal ? image.getWidth() - 1 : image.getHeight() - 1)
            : 2;
        const auto count = horizontal ? image.getHeight() : image.getWidth();
        double difference = 0.0;
        for (int position = 0; position < count; ++position)
        {
            const auto firstPixel = horizontal
                ? image.getPixelAt (first, position)
                : image.getPixelAt (position, first);
            const auto secondPixel = horizontal
                ? image.getPixelAt (second, position)
                : image.getPixelAt (position, second);
            difference += std::abs (firstPixel.getRed() - secondPixel.getRed());
            difference += std::abs (firstPixel.getGreen() - secondPixel.getGreen());
            difference += std::abs (firstPixel.getBlue() - secondPixel.getBlue());
        }
        return difference / (static_cast<double> (count) * 3.0);
    };
    for (const auto* texture : { &lava.panelTexture, &lava.sectionTexture })
        for (const auto horizontal : { true, false })
            CHECK (averageDifference (*texture, horizontal, true)
                   <= averageDifference (*texture, horizontal, false) * 2.0 + 1.0);

    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::silver);
    const auto silver = mx::MxSkin::current();
    CHECK (silver.textureOpacity
           == mx::MxTheme::paletteFor (mx::MxTheme::PluginVariant::silver).panel_texture_opacity);
    CHECK (silver.panelTexture.getWidth() == 1024);
    CHECK (silver.sectionTexture.getWidth() == 1024);
    mx::MxTheme::setPluginVariant (originalVariant);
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

    const auto originalVariant = mx::MxTheme::activePluginVariant;
    mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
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

    mx::MxTheme::setPluginVariant (originalVariant);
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
