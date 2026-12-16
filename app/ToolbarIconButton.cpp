#include "ToolbarIconButton.h"
#include "Theme.h"

ToolbarIconButton::ToolbarIconButton (icons::IconId iconToUse, const juce::String& name)
    : juce::Button (name), icon (iconToUse)
{
    setTooltip (name);
    setMouseClickGrabsKeyboardFocus (false);
}

void ToolbarIconButton::setIcon (icons::IconId newIcon)
{
    if (icon == newIcon)
        return;

    icon = newIcon;
    if (icon == icons::IconId::Play)
    {
        setName ("Play");
        setTooltip ("Play from the current position");
    }
    else if (icon == icons::IconId::Pause)
    {
        setName ("Pause");
        setTooltip ("Pause playback at the current position");
    }

    repaint();
}

void ToolbarIconButton::paintButton (juce::Graphics& graphics, bool mouseOver, bool buttonDown)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto plate = bounds.reduced (2.0f);
    const bool enabled = isEnabled();
    const bool active = getToggleState() || buttonDown;
    const bool isPlay = icon == icons::IconId::Play || icon == icons::IconId::Pause;
    const bool isRecord = icon == icons::IconId::Record;
    const auto ledAccent = isRecord ? theme::recording()
                         : isPlay   ? theme::ThemeColors::transport_play
                                    : theme::accent();

    if (enabled)
    {
        auto base = theme::ThemeColors::buttonBackground (active);
        if (active && (isPlay || isRecord))
            base = base.interpolatedWith (ledAccent, 0.22f);
        else if (mouseOver && ! active)
            base = theme::hover();

        juce::ColourGradient face (base.brighter (mouseOver ? 0.08f : 0.04f), plate.getX(), plate.getY(),
                                   base.darker (0.08f), plate.getX(), plate.getBottom(), false);
        graphics.setGradientFill (face);
        graphics.fillRoundedRectangle (plate, theme::toolbarButtonRadius);

        const auto border = active && (isPlay || isRecord)
            ? ledAccent.withAlpha (0.85f)
            : (mouseOver ? theme::ThemeColors::buttonBorder (active).brighter (0.20f)
                         : theme::ThemeColors::buttonBorder (active));
        graphics.setColour (border);
        graphics.drawRoundedRectangle (plate, theme::toolbarButtonRadius, 1.0f);

        graphics.setColour (theme::text().withAlpha (active ? 0.14f : 0.06f));
        graphics.drawHorizontalLine (juce::roundToInt (plate.getY() + 1.0f),
                                     plate.getX() + 3.0f, plate.getRight() - 3.0f);

        if (getToggleState())
        {
            graphics.setColour (ledAccent);
            graphics.fillRoundedRectangle (
                plate.getCentreX() - static_cast<float> (theme::toolbarActiveIndicatorWidth) * 0.5f,
                plate.getBottom() - 3.0f,
                static_cast<float> (theme::toolbarActiveIndicatorWidth),
                static_cast<float> (theme::toolbarActiveIndicatorHeight),
                1.0f);
        }
    }

    juce::Colour iconColour = enabled
        ? (active && (isPlay || isRecord) ? ledAccent.brighter (0.25f) : theme::ThemeColors::buttonForeground (active))
        : theme::ThemeColors::pill_inactive_fg.withMultipliedAlpha (0.4f);
    if (! active && enabled)
        iconColour = mouseOver ? theme::text() : theme::ThemeColors::text_secondary;

    const auto iconBounds = bounds.withSizeKeepingCentre (
        static_cast<float> (theme::toolbarIconSize),
        static_cast<float> (theme::toolbarIconSize));
    const auto iconAccent = enabled && active
        ? ((isPlay || isRecord) ? ledAccent : theme::ThemeColors::pill_active_fg)
        : enabled ? (mouseOver ? theme::text() : theme::ThemeColors::text_secondary)
                  : theme::ThemeColors::text_secondary.withAlpha (0.4f);
    icons::draw (graphics, icon, iconBounds, iconColour, iconAccent, active && enabled);
}
