#include "MxSkin.h"

#include "MxTheme.h"
#include "Theme.h"

namespace mx
{
namespace
{
MxSkin makeSkin (MxTheme::Variant, MxTheme::PluginVariant, int, int, float,
                 bool usePluginAccent = true);
}

MxSkin MxSkin::current (int imageWidth, int imageHeight, float scaleFactor)
{
    return makeSkin (MxTheme::Variant::neutralStudioGraphite,
                     MxTheme::activePluginVariant,
                     imageWidth, imageHeight, scaleFactor);
}

namespace
{
MxSkin makeSkin (MxTheme::Variant variant, MxTheme::PluginVariant pluginVariant,
                 int imageWidth, int imageHeight, float scaleFactor,
                 bool usePluginAccent)
{
    const auto isSilver = usePluginAccent
                     && pluginVariant == MxTheme::PluginVariant::silver;
    const auto& palette = isSilver
        ? MxTheme::paletteFor (MxTheme::PluginVariant::silver)
        : MxTheme::paletteFor (variant);
    const auto& silverKnobPalette = MxTheme::paletteFor (
        MxTheme::PluginVariant::silver);
    const auto isWarm = ! isSilver
                     && variant == MxTheme::Variant::darkTitaniumWarmAsh;
    const auto isLava = usePluginAccent && ! isSilver
                     && pluginVariant == MxTheme::PluginVariant::dark;
    const auto warmTint = isWarm ? MxTheme::warmTint (palette)
                                 : juce::Colours::transparentBlack;

    MxSkin skin;
    skin.isSilver = isSilver;
    skin.isLava = isLava;
    skin.showScrews = isSilver && palette.show_screws;
    skin.bgSurfaceHover = palette.bg_surface_hover;
    skin.pillInactiveBg = palette.pill_inactive_bg;
    skin.pillInactiveBorder = palette.pill_inactive_border;
    skin.pillInactiveFg = palette.pill_inactive_fg;
    skin.pillActiveBg = palette.pill_active_bg;
    skin.pillActiveBorder = palette.pill_active_border;
    skin.pillActiveFg = palette.pill_active_fg;
    skin.capTint = warmTint;
    skin.ringTop = palette.bg_surface_hover;
    skin.ringBottom = palette.bg_canvas;
    skin.ringOuterTop = isSilver ? palette.groove_dark : palette.pill_inactive_border;
    skin.ringOuterBottom = isSilver ? palette.groove_dark : palette.bg_canvas;
    skin.rimDark = isSilver ? palette.groove_dark : palette.bg_canvas;
    skin.rimLight = isSilver ? palette.value_field_border_light.withAlpha (0.72f)
                             : palette.pill_inactive_fg.withAlpha (0.72f);
    skin.tickColour = isSilver ? palette.label_text
                               : palette.accent_neutral.withAlpha (0.8f);
    skin.indicatorColour = isSilver ? palette.label_text : palette.accent_neutral;
    skin.metalKnobTickColour = isSilver ? palette.label_text
        : isLava ? palette.text_secondary : silverKnobPalette.label_text;
    skin.metalKnobIndicatorColour = isSilver ? palette.label_text
        : isLava ? MxSkin::lavaCore : silverKnobPalette.label_text;
    skin.panelTop = palette.bg_panel;
    skin.panelBottom = palette.bg_panel;
    skin.panelBorder = palette.pill_inactive_border;
    skin.panelTint = warmTint;
    skin.plateTopHighlight = isSilver ? palette.groove_light
                                      : palette.pill_inactive_fg.withAlpha (0.12f);
    skin.plateBottomShadow = isSilver ? palette.groove_dark
                                      : palette.bg_canvas.withAlpha (0.5f);
    skin.plateCornerGlow = palette.accent_neutral.withAlpha (0.04f);
    skin.windowBackground = palette.bg_canvas;
    skin.windowTextureTint = palette.text_secondary.withAlpha (0.05f);
    skin.actionBorderTop = palette.pill_inactive_fg.withAlpha (0.7f);
    skin.actionBorderBottom = palette.pill_inactive_fg.withAlpha (0.25f);
    skin.textPrimary = isSilver ? palette.label_text : palette.pill_inactive_fg;
    skin.textSecondary = palette.text_secondary;
    skin.textureOpacity = isLava ? 0.20f : palette.panel_texture_opacity;
    skin.capImage = MxAssets::getImage (
        isSilver ? Asset::knobFaceSilver : Asset::knobCapDark,
        imageWidth, imageHeight, scaleFactor);
    skin.bezelImage = isSilver
        ? MxAssets::getImage (Asset::knobBezelSilver, imageWidth, imageHeight, scaleFactor)
        : juce::Image();
    skin.capRimTop = palette.pill_active_fg.withAlpha (0.55f);
    skin.capRimBottom = palette.pill_active_fg.withAlpha (0.08f);
    skin.buttonFaceImage = MxAssets::getOriginalImage (Asset::buttonFaceDark);
    skin.ledOffImage = MxAssets::getImage (Asset::ledOffDark, 16, 16, scaleFactor);
    skin.ledOnImage = MxAssets::getImage (Asset::ledOnDark, 16, 16, scaleFactor);
    skin.panelTexture = MxAssets::getOriginalImage (
        isSilver ? Asset::panelSilver
                 : isLava ? Asset::lavaCarbonWeave : Asset::panelDark);
    skin.sectionTexture = MxAssets::getOriginalImage (
        isSilver ? Asset::panelSilverSoft
                 : isLava ? Asset::lavaCarbonWeave : Asset::sectionGraphite);
    skin.panelGradientTop = palette.panel_gradient_top.isTransparent()
        ? palette.bg_panel : palette.panel_gradient_top;
    skin.panelGradientBottom = palette.panel_gradient_bottom.isTransparent()
        ? palette.bg_panel : palette.panel_gradient_bottom;
    skin.sectionGradientTop = palette.section_gradient_top.isTransparent()
        ? skin.panelGradientTop : palette.section_gradient_top;
    skin.sectionGradientBottom = palette.section_gradient_bottom.isTransparent()
        ? skin.panelGradientBottom : palette.section_gradient_bottom;
    skin.headerGradientTop = palette.bg_surface_hover;
    skin.headerGradientBottom = palette.bg_panel;
    skin.accentStart = isSilver ? palette.accent_active
        : isLava ? MxSkin::lavaEmber : palette.accent_neutral;
    skin.accentEnd = isSilver ? palette.accent_active
        : isLava ? MxSkin::lavaCore : palette.accent_neutral;
    skin.accent = isSilver ? palette.accent_active
        : isLava ? MxSkin::lavaOrange : palette.accent_neutral;
    skin.accentGlow = isSilver ? palette.accent_active
        : isLava ? MxSkin::lavaGlow : skin.accent.withAlpha (0.72f);
    skin.accentGradientStart = isSilver ? palette.accent_active
        : isLava ? MxSkin::lavaEmber : palette.accent_neutral;
    skin.accentGradientEnd = isSilver ? palette.accent_active
        : isLava ? MxSkin::lavaAmber : palette.accent_neutral;
    skin.accentActive = isLava ? MxSkin::lavaOrange
        : palette.accent_active.isTransparent() ? MxTheme::state_active
                                                : palette.accent_active;
    skin.lavaEmberToken = MxSkin::lavaEmber;
    skin.lavaOrangeToken = MxSkin::lavaOrange;
    skin.lavaAmberToken = MxSkin::lavaAmber;
    skin.lavaCoreToken = MxSkin::lavaCore;
    skin.lavaClipToken = MxSkin::lavaClip;
    skin.lavaTrackToken = MxSkin::lavaTrack;
    skin.lavaGlowToken = MxSkin::lavaGlow;
    if (isLava)
    {
        skin.lavaMeterFillImage = MxAssets::getImage (
            Asset::lavaMeterFill, 8, 174, scaleFactor);
        skin.lavaMeterWellImage = MxAssets::getImage (
            Asset::lavaMeterWell, 12, 180, scaleFactor);
        skin.lavaMeterScaleImage = MxAssets::getImage (
            Asset::lavaMeterScaleDb, 36, 180, scaleFactor);
        skin.lavaDisplayScreenFrameImage = MxAssets::getImage (
            Asset::lavaDisplayScreenFrame, 340, 180, scaleFactor);
        skin.lavaPanelCardImage = MxAssets::getImage (
            Asset::lavaPanelCard, 240, 160, scaleFactor);
        skin.lavaHeaderBarImage = MxAssets::getImage (
            Asset::lavaHeaderBarBackground, 600, 44, scaleFactor);
        skin.lavaDropdownNormalImage = MxAssets::getImage (
            Asset::lavaDropdownNormal, 164, 30, scaleFactor);
        skin.lavaDropdownHoverImage = MxAssets::getImage (
            Asset::lavaDropdownHover, 164, 30, scaleFactor);
        skin.lavaPushButtonNormalImage = MxAssets::getImage (
            Asset::lavaPushButtonNormal, 56, 22, scaleFactor);
        skin.lavaPushButtonHoverImage = MxAssets::getImage (
            Asset::lavaPushButtonHover, 56, 22, scaleFactor);
        skin.lavaPushButtonActiveImage = MxAssets::getImage (
            Asset::lavaPushButtonActive, 56, 22, scaleFactor);
        skin.lavaPushButtonDisabledImage = MxAssets::getImage (
            Asset::lavaPushButtonDisabled, 56, 22, scaleFactor);
        skin.lavaToggleOffImage = MxAssets::getImage (
            Asset::lavaToggleOff, 38, 22, scaleFactor);
        skin.lavaToggleOnImage = MxAssets::getImage (
            Asset::lavaToggleOn, 38, 22, scaleFactor);
        skin.lavaModePillInactiveImage = MxAssets::getImage (
            Asset::lavaModePillInactive, 112, 32, scaleFactor);
        skin.lavaModePillActiveImage = MxAssets::getImage (
            Asset::lavaModePillActive, 112, 32, scaleFactor);
        skin.lavaTabBarBackgroundImage = MxAssets::getImage (
            Asset::lavaTabBarBackground, 240, 28, scaleFactor);
        skin.lavaTabInactiveImage = MxAssets::getImage (
            Asset::lavaTabInactive, 100, 28, scaleFactor);
        skin.lavaTabHoverImage = MxAssets::getImage (
            Asset::lavaTabHover, 100, 28, scaleFactor);
        skin.lavaTabActiveImage = MxAssets::getImage (
            Asset::lavaTabActive, 100, 28, scaleFactor);
        skin.lavaTabDisabledImage = MxAssets::getImage (
            Asset::lavaTabDisabled, 100, 28, scaleFactor);
    }
    skin.accentWarning = palette.accent_warning.isTransparent()
        ? MxTheme::state_warning : palette.accent_warning;
    skin.accentClip = palette.accent_clip.isTransparent()
        ? MxTheme::state_clip : palette.accent_clip;
    skin.labelText = palette.label_text.isTransparent()
        ? palette.pill_inactive_fg : palette.label_text;
    skin.grooveDark = palette.groove_dark.isTransparent()
        ? palette.pill_inactive_border : palette.groove_dark;
    skin.grooveLight = palette.groove_light.isTransparent()
        ? palette.pill_inactive_fg.withAlpha (0.35f) : palette.groove_light;
    skin.screwHead = palette.bg_surface_hover;
    skin.screwSlot = skin.grooveDark;
    skin.meterWell = palette.meter_well.isTransparent()
        ? palette.bg_canvas : palette.meter_well;
    skin.meterScale = isSilver ? palette.label_text : palette.text_secondary;
    skin.meterGreen = MxTheme::meter_green;
    skin.meterYellow = MxTheme::meter_yellow;
    skin.meterRed = MxTheme::meter_red;
    skin.meterSegmentOff = palette.pill_inactive_bg;
    skin.valueFieldBackground = palette.value_field_background.isTransparent()
        ? palette.bg_canvas.withAlpha (0.28f) : palette.value_field_background;
    skin.valueFieldBorderDark = palette.value_field_border_dark.isTransparent()
        ? palette.bg_canvas.withAlpha (0.42f) : palette.value_field_border_dark;
    skin.valueFieldBorderLight = palette.value_field_border_light.isTransparent()
        ? palette.pill_inactive_fg.withAlpha (0.16f) : palette.value_field_border_light;
    skin.shadowColour = palette.shadow.isTransparent()
        ? palette.bg_canvas.withAlpha (0.35f) : palette.shadow.withAlpha (0.25f);
    return skin;
}
}

MxSkin MxSkin::currentAppTheme (int imageWidth, int imageHeight, float scaleFactor)
{
    return makeSkin (theme::ThemeColors::activeVariant,
                     MxTheme::PluginVariant::dark,
                     imageWidth, imageHeight, scaleFactor, false);
}
}
