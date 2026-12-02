#include "IconActionButton.h"
#include "Fonts.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>
#include <utility>

IconActionButton::IconActionButton (icons::IconId iconToUse, const juce::String& name,
                                    juce::String labelToShow, float size)
    : juce::Button (name), icon (iconToUse), label (std::move (labelToShow)), iconSize (size)
{
    setTooltip (name);
    setMouseClickGrabsKeyboardFocus (false);
}

void IconActionButton::setIcon (icons::IconId newIcon)
{
    if (icon == newIcon)
        return;

    stopTimer();
    icon = newIcon;
    rotation = 0.0f;
    targetRotation = 0.0f;
    repaint();
}

void IconActionButton::setCollapsed (bool collapsed, bool animate)
{
    if (icon != icons::IconId::ChevronDown)
        return;

    const auto newTarget = collapsed ? -juce::MathConstants<float>::halfPi : 0.0f;
    if (std::abs (newTarget - targetRotation) < 0.001f)
        return;

    targetRotation = newTarget;
    if (! animate)
    {
        stopTimer();
        rotation = targetRotation;
        repaint();
        return;
    }

    startRotation = rotation;
    animationStartMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

void IconActionButton::paintButton (juce::Graphics& graphics, bool mouseOver, bool buttonDown)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto plate = bounds.reduced (1.0f);
    const bool enabled = isEnabled();
    const auto fill = ! enabled ? theme::control().withAlpha (0.25f)
                    : buttonDown ? theme::pressed()
                    : mouseOver ? theme::hover()
                                : theme::control().withAlpha (0.45f);
    graphics.setColour (fill);
    graphics.fillRoundedRectangle (plate, theme::controlRadius);

    const auto iconColour = ! enabled ? theme::textTertiary()
                           : mouseOver || buttonDown ? theme::text()
                                                     : theme::textDim();
    auto iconBounds = bounds.withSizeKeepingCentre (iconSize, iconSize);
    if (label.isNotEmpty())
    {
        iconBounds.setX (bounds.getX() + 5.0f);
        iconBounds.setY (bounds.getCentreY() - iconSize * 0.5f);
        graphics.setColour (iconColour);
        graphics.setFont (Fonts::label (11.5f));
        graphics.drawText (label,
                           juce::Rectangle<float> (iconBounds.getRight() + 3.0f,
                                                   bounds.getY(),
                                                   bounds.getRight() - iconBounds.getRight() - 6.0f,
                                                   bounds.getHeight()),
                           juce::Justification::centredLeft, true);
    }

    juce::Graphics::ScopedSaveState savedState (graphics);
    if (std::abs (rotation) > 0.001f)
        graphics.addTransform (juce::AffineTransform::rotation (
            rotation, iconBounds.getCentreX(), iconBounds.getCentreY()));
    icons::draw (graphics, icon, iconBounds, iconColour, theme::accent(), false);
}

void IconActionButton::timerCallback()
{
    constexpr double durationMs = 140.0;
    const auto progress = std::clamp (
        (juce::Time::getMillisecondCounterHiRes() - animationStartMs) / durationMs, 0.0, 1.0);
    const auto eased = static_cast<float> (progress * progress * (3.0 - 2.0 * progress));
    rotation = startRotation + (targetRotation - startRotation) * eased;
    repaint();

    if (progress >= 1.0)
    {
        stopTimer();
        rotation = targetRotation;
    }
}
