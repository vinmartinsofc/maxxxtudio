#include "MxSkin.h"

#include "MxTheme.h"
#include "Theme.h"

namespace mx
{
namespace
{
MxSkin makeSkin (MxTheme::Variant, int, int, float,
                 bool usePluginAccent = true);
}

MxSkin MxSkin::current (int imageWidth, int imageHeight, float scaleFactor)
{
    return makeSkin (theme::ThemeColors::activeVariant,
                     imageWidth, imageHeight, scaleFactor, true);
}

namespace
{
MxSkin makeSkin (MxTheme::Variant variant,
                 int imageWidth, int imageHeight, float scaleFactor,
                 bool usePluginAccent)
{
    const auto& palette = MxTheme::paletteFor (variant);
    const auto isWarm = variant == MxTheme::Variant::darkTitaniumWarmAsh;
    const auto warmTint = isWarm ? MxTheme::warmTint (palette)
                                 : juce::Colours::transparentBlack;

    // Unified Matte Studio Graphite Precision tokens (replaces Dark Carbon Lava).
    const juce::Colour precisionBlueDeep   { 0xff2563eb };
    const juce::Colour precisionBlue       { 0xff38bdf8 };
    const juce::Colour precisionBlueBright { 0xff7dd3fc };
    const juce::Colour precisionCore       { 0xffe0f2fe };

    MxSkin skin;
    skin.isLava = false;
    skin.bgSurfaceHover = palette.bg_surface_hover;
    skin.pillInactiveBg = palette.pill_inactive_bg;
    skin.pillInactiveBorder = palette.pill_inactive_border;
    skin.pillInactiveFg = palette.pill_inactive_fg;
    skin.pillActiveBg = palette.pill_active_bg;
    skin.pillActiveBorder = usePluginAccent ? precisionBlue.withAlpha (0.85f)
                                            : palette.pill_active_border;
    skin.pillActiveFg = palette.pill_active_fg;
    skin.capTint = warmTint;
    skin.ringTop = palette.bg_surface_hover;
    skin.ringBottom = palette.bg_canvas;
    skin.ringOuterTop = palette.pill_inactive_border;
    skin.ringOuterBottom = palette.bg_canvas;
    skin.rimDark = palette.bg_canvas;
    skin.rimLight = palette.pill_inactive_fg.withAlpha (0.55f);
    skin.tickColour = palette.text_secondary;
    skin.indicatorColour = usePluginAccent ? precisionBlue : palette.accent_neutral;
    skin.metalKnobTickColour = palette.text_secondary;
    skin.metalKnobIndicatorColour = juce::Colours::white;
    skin.panelTop = palette.bg_panel;
    skin.panelBottom = palette.bg_panel;
    skin.panelBorder = palette.pill_inactive_border;
    skin.panelTint = warmTint;
    skin.plateTopHighlight = palette.pill_inactive_fg.withAlpha (0.08f);
    skin.plateBottomShadow = palette.bg_canvas.withAlpha (0.45f);
    skin.plateCornerGlow = juce::Colours::transparentBlack;
    skin.windowBackground = palette.bg_canvas;
    skin.windowTextureTint = palette.text_secondary.withAlpha (0.03f);
    skin.actionBorderTop = palette.pill_inactive_fg.withAlpha (0.55f);
    skin.actionBorderBottom = palette.pill_inactive_fg.withAlpha (0.20f);
    skin.textPrimary = palette.pill_inactive_fg;
    skin.textSecondary = palette.text_secondary;
    skin.textureOpacity = usePluginAccent ? 0.04f : palette.panel_texture_opacity;
    skin.capImage = MxAssets::getImage (
        Asset::knobCapDark, imageWidth, imageHeight, scaleFactor);
    skin.capRimTop = palette.pill_active_fg.withAlpha (0.35f);
    skin.capRimBottom = palette.pill_active_fg.withAlpha (0.06f);
    skin.buttonFaceImage = MxAssets::getOriginalImage (Asset::buttonFaceDark);
    skin.ledOffImage = MxAssets::getImage (Asset::ledOffDark, 16, 16, scaleFactor);
    skin.ledOnImage = MxAssets::getImage (Asset::ledOnDark, 16, 16, scaleFactor);
    skin.panelTexture = MxAssets::getOriginalImage (Asset::panelDark);
    skin.sectionTexture = MxAssets::getOriginalImage (Asset::sectionGraphite);
    skin.panelGradientTop = palette.panel_gradient_top.isTransparent()
        ? palette.bg_panel.brighter (0.03f) : palette.panel_gradient_top;
    skin.panelGradientBottom = palette.panel_gradient_bottom.isTransparent()
        ? palette.bg_panel.darker (0.04f) : palette.panel_gradient_bottom;
    skin.sectionGradientTop = palette.section_gradient_top.isTransparent()
        ? palette.bg_panel.brighter (0.025f) : palette.section_gradient_top;
    skin.sectionGradientBottom = palette.section_gradient_bottom.isTransparent()
        ? palette.bg_panel.darker (0.03f) : palette.section_gradient_bottom;
    skin.headerGradientTop = palette.bg_surface_hover;
    skin.headerGradientBottom = palette.bg_panel;
    skin.accentStart = usePluginAccent ? precisionBlueDeep : palette.accent_neutral;
    skin.accentEnd = usePluginAccent ? precisionBlueBright : palette.accent_neutral;
    skin.accent = usePluginAccent ? precisionBlue : palette.accent_neutral;
    skin.accentGlow = usePluginAccent ? precisionBlue.withAlpha (0.38f)
                                      : skin.accent.withAlpha (0.72f);
    skin.accentGradientStart = usePluginAccent ? precisionBlueDeep : palette.accent_neutral;
    skin.accentGradientEnd = usePluginAccent ? precisionBlue : palette.accent_neutral;
    skin.accentActive = usePluginAccent ? precisionBlue
        : palette.accent_active.isTransparent() ? MxTheme::state_active
                                                : palette.accent_active;
    skin.lavaEmberToken = precisionBlueDeep;
    skin.lavaOrangeToken = precisionBlue;
    skin.lavaAmberToken = precisionBlueBright;
    skin.lavaCoreToken = precisionCore;
    skin.lavaClipToken = MxSkin::lavaClip;
    skin.lavaTrackToken = palette.pill_inactive_bg;
    skin.lavaGlowToken = precisionBlue.withAlpha (0.38f);
    skin.accentWarning = palette.accent_warning.isTransparent()
        ? MxTheme::state_warning : palette.accent_warning;
    skin.accentClip = palette.accent_clip.isTransparent()
        ? MxTheme::state_clip : palette.accent_clip;
    skin.labelText = palette.label_text.isTransparent()
        ? palette.pill_inactive_fg : palette.label_text;
    skin.grooveDark = palette.groove_dark.isTransparent()
        ? palette.pill_inactive_border : palette.groove_dark;
    skin.grooveLight = palette.groove_light.isTransparent()
        ? palette.pill_inactive_fg.withAlpha (0.28f) : palette.groove_light;
    skin.meterWell = palette.meter_well.isTransparent()
        ? palette.bg_canvas.darker (0.12f) : palette.meter_well;
    skin.meterScale = palette.text_secondary;
    skin.meterGreen = MxTheme::meter_green;
    skin.meterYellow = MxTheme::meter_yellow;
    skin.meterRed = MxTheme::meter_red;
    skin.meterSegmentOff = palette.pill_inactive_bg;
    skin.valueFieldBackground = palette.value_field_background.isTransparent()
        ? palette.bg_canvas.darker (0.14f) : palette.value_field_background;
    skin.valueFieldBorderDark = palette.value_field_border_dark.isTransparent()
        ? palette.pill_inactive_border : palette.value_field_border_dark;
    skin.valueFieldBorderLight = palette.value_field_border_light.isTransparent()
        ? palette.pill_inactive_fg.withAlpha (0.12f) : palette.value_field_border_light;
    skin.shadowColour = palette.shadow.isTransparent()
        ? palette.bg_canvas.withAlpha (0.32f) : palette.shadow.withAlpha (0.22f);
    return skin;
}
}

MxSkin MxSkin::currentAppTheme (int imageWidth, int imageHeight, float scaleFactor)
{
    return makeSkin (theme::ThemeColors::activeVariant,
                     imageWidth, imageHeight, scaleFactor, false);
}
}
