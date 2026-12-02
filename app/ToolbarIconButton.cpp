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
    const bool active = getToggleState();
    const bool playControl = icon == icons::IconId::Play || icon == icons::IconId::Pause;
    const bool recordControl = icon == icons::IconId::Record;
    const bool semanticControl = playControl || recordControl;

    if (enabled)
    {
        juce::Colour fill;
        bool drawFill = true;
        if (buttonDown)
            fill = theme::pressed();
        else if (playControl && active)
            fill = theme::emerald().withAlpha (mouseOver ? 0.24f : 0.16f);
        else if (recordControl && active)
            fill = theme::recording().withAlpha (mouseOver ? 0.24f : 0.16f);
        else if (active && ! semanticControl)
            fill = theme::accent().withAlpha (mouseOver ? 0.16f : 0.08f);
        else if (mouseOver)
            fill = theme::hover();
        else if (active)
            fill = theme::accent().withAlpha (0.08f);
        else
            drawFill = false;

        if (drawFill)
        {
            graphics.setColour (fill);
            graphics.fillRoundedRectangle (plate, theme::toolbarButtonRadius);
        }
    }

    juce::Colour iconColour = theme::textDim();
    if (! enabled)
        iconColour = theme::textTertiary();
    else if (playControl)
    {
        iconColour = theme::emerald();
        if (active || mouseOver)
            iconColour = iconColour.brighter (0.18f);
    }
    else if (recordControl)
    {
        iconColour = theme::recording();
        if (active || mouseOver)
            iconColour = iconColour.brighter (0.18f);
    }
    else if (active)
        iconColour = theme::text();
    else if (mouseOver || buttonDown)
        iconColour = theme::text();

    const auto iconBounds = bounds.withSizeKeepingCentre (
        static_cast<float> (theme::toolbarIconSize),
        static_cast<float> (theme::toolbarIconSize));
    const auto iconAccent = enabled && active
        ? semanticControl ? theme::accent().withAlpha (0.72f) : theme::text()
        : enabled ? theme::accent() : theme::textTertiary();
    icons::draw (graphics, icon, iconBounds, iconColour, iconAccent, active && enabled);

    if (enabled && active && ! semanticControl)
    {
        const auto indicator = juce::Rectangle<float> (
            bounds.getCentreX() - static_cast<float> (theme::toolbarActiveIndicatorWidth) * 0.5f,
            bounds.getBottom() - static_cast<float> (theme::toolbarActiveIndicatorHeight) - 2.0f,
            static_cast<float> (theme::toolbarActiveIndicatorWidth),
            static_cast<float> (theme::toolbarActiveIndicatorHeight));
        graphics.setColour (theme::text());
        graphics.fillRoundedRectangle (indicator, 1.0f);
    }
}
