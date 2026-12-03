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

    if (enabled)
    {
        graphics.setColour (theme::ThemeColors::buttonBackground (active));
        graphics.fillRoundedRectangle (plate, theme::toolbarButtonRadius);
        graphics.setColour (theme::ThemeColors::buttonBorder (active));
        graphics.drawRoundedRectangle (plate, theme::toolbarButtonRadius, 1.0f);
    }

    juce::Colour iconColour = enabled
        ? theme::ThemeColors::buttonForeground (active).withMultipliedAlpha (1.0f)
        : theme::ThemeColors::pill_inactive_fg.withMultipliedAlpha (0.4f);
    if (! active && enabled)
        iconColour = theme::ThemeColors::text_secondary;

    const auto iconBounds = bounds.withSizeKeepingCentre (
        static_cast<float> (theme::toolbarIconSize),
        static_cast<float> (theme::toolbarIconSize));
    const auto iconAccent = enabled && active
        ? theme::ThemeColors::pill_active_fg
        : enabled ? theme::ThemeColors::text_secondary
                  : theme::ThemeColors::text_secondary.withAlpha (0.4f);
    icons::draw (graphics, icon, iconBounds, iconColour, iconAccent, active && enabled);

    juce::ignoreUnused (mouseOver);
}
