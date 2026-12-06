#include "MxSkin.h"

#include "MxTheme.h"
#include "Theme.h"

namespace mx
{
MxSkin MxSkin::current (int imageWidth, int imageHeight, float scaleFactor)
{
    const auto variant = theme::ThemeColors::activeVariant;
    const auto& palette = MxTheme::paletteFor (variant);
    const auto isWarm = variant == MxTheme::Variant::darkTitaniumWarmAsh;
    const auto warmTint = isWarm ? MxTheme::warmTint (palette)
                                 : juce::Colours::transparentBlack;

    MxSkin skin;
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
    skin.ringOuterTop = palette.pill_inactive_border;
    skin.ringOuterBottom = palette.bg_canvas;
    skin.rimDark = palette.bg_canvas;
    skin.rimLight = palette.pill_inactive_fg.withAlpha (0.72f);
    skin.tickColour = palette.accent_neutral.withAlpha (0.8f);
    skin.indicatorColour = palette.accent_neutral;
    skin.panelTop = palette.bg_panel;
    skin.panelBottom = palette.bg_panel;
    skin.panelBorder = palette.pill_inactive_border;
    skin.panelTint = warmTint;
    skin.plateTopHighlight = palette.pill_inactive_fg.withAlpha (0.12f);
    skin.plateBottomShadow = palette.bg_canvas.withAlpha (0.5f);
    skin.plateCornerGlow = palette.accent_neutral.withAlpha (0.04f);
    skin.windowBackground = palette.bg_canvas;
    skin.windowTextureTint = palette.text_secondary.withAlpha (0.05f);
    skin.actionBorderTop = palette.pill_inactive_fg.withAlpha (0.7f);
    skin.actionBorderBottom = palette.pill_inactive_fg.withAlpha (0.25f);
    skin.textPrimary = palette.pill_inactive_fg;
    skin.textSecondary = palette.text_secondary;
    skin.textureOpacity = 0.30f;
    skin.capImage = MxAssets::getImage (
        Asset::knobFaceBright, imageWidth, imageHeight, scaleFactor);
    skin.capRimTop = palette.pill_active_fg.withAlpha (0.55f);
    skin.capRimBottom = palette.pill_active_fg.withAlpha (0.08f);
    skin.buttonFaceImage = MxAssets::getOriginalImage (Asset::buttonFaceDark);
    skin.ledOffImage = MxAssets::getImage (Asset::ledOffDark, 16, 16, scaleFactor);
    skin.ledOnImage = MxAssets::getImage (Asset::ledOnDark, 16, 16, scaleFactor);
    skin.panelTexture = MxAssets::getOriginalImage (Asset::panelDark);
    skin.sectionTexture = MxAssets::getOriginalImage (Asset::sectionGraphite);
    skin.panelGradientTop = palette.bg_panel;
    skin.panelGradientBottom = palette.bg_panel;
    skin.headerGradientTop = palette.bg_surface_hover;
    skin.headerGradientBottom = palette.bg_panel;
    skin.accentStart = palette.accent_neutral;
    skin.accentEnd = palette.accent_neutral;
    skin.accentGlow = palette.accent_neutral;
    skin.meterWell = palette.bg_canvas;
    skin.meterScale = palette.text_secondary;
    skin.meterGreen = MxTheme::meter_green;
    skin.meterYellow = MxTheme::meter_yellow;
    skin.meterRed = MxTheme::meter_red;
    skin.meterSegmentOff = palette.pill_inactive_bg;
    skin.valueFieldBackground = palette.bg_canvas.withAlpha (0.28f);
    skin.valueFieldBorderDark = palette.bg_canvas.withAlpha (0.42f);
    skin.valueFieldBorderLight = palette.pill_inactive_fg.withAlpha (0.16f);
    skin.shadowColour = palette.bg_canvas.withAlpha (0.35f);
    return skin;
}
}
