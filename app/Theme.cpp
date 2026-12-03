#include "Theme.h"
#include "PanelCard.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <optional>
#include <utility>

namespace
{
void updateColour (juce::Component& component, int colourId,
                   const theme::ThemeColors::Palette& previous,
                   const theme::ThemeColors::Palette& current,
                   std::optional<std::pair<juce::Colour, juce::Colour>> preferredToken = {})
{
    if (! component.isColourSpecified (colourId))
        return;

    const auto existing = component.findColour (colourId, false);
    const auto opaqueExisting = existing.withAlpha (1.0f);
    const auto updateTo = [&] (juce::Colour previousColour, juce::Colour currentColour)
    {
        if (opaqueExisting != previousColour.withAlpha (1.0f))
            return false;

        component.setColour (colourId, currentColour.withAlpha (existing.getFloatAlpha()));
        return true;
    };

    if (preferredToken && updateTo (preferredToken->first, preferredToken->second))
        return;

    const auto oldColours = std::array {
        previous.bg_canvas, previous.bg_panel, previous.pill_inactive_bg,
        previous.pill_inactive_border, previous.pill_inactive_fg,
        previous.pill_active_bg, previous.pill_active_border, previous.pill_active_fg,
        previous.accent_neutral, previous.text_secondary
    };
    const auto newColours = std::array {
        current.bg_canvas, current.bg_panel, current.pill_inactive_bg,
        current.pill_inactive_border, current.pill_inactive_fg,
        current.pill_active_bg, current.pill_active_border, current.pill_active_fg,
        current.accent_neutral, current.text_secondary
    };

    for (std::size_t index = 0; index < oldColours.size(); ++index)
    {
        if (updateTo (oldColours[index], newColours[index]))
            return;
    }
}

void updateComponentColours (juce::Component& component,
                             const theme::ThemeColors::Palette& previous,
                             const theme::ThemeColors::Palette& current)
{
    const auto update = [&] (int colourId,
                             std::optional<std::pair<juce::Colour, juce::Colour>> preferredToken = {})
    {
        updateColour (component, colourId, previous, current, preferredToken);
    };

    if (dynamic_cast<juce::Label*> (&component) != nullptr)
    {
        update (juce::Label::textColourId);
        update (juce::Label::backgroundColourId);
        update (juce::Label::outlineColourId);
    }

    if (dynamic_cast<juce::TextButton*> (&component) != nullptr)
    {
        update (juce::TextButton::buttonColourId,
                std::pair { previous.pill_inactive_bg, current.pill_inactive_bg });
        update (juce::TextButton::buttonOnColourId,
                std::pair { previous.pill_active_bg, current.pill_active_bg });
        update (juce::TextButton::textColourOffId,
                std::pair { previous.pill_inactive_fg, current.pill_inactive_fg });
        update (juce::TextButton::textColourOnId,
                std::pair { previous.pill_active_fg, current.pill_active_fg });
    }

    if (dynamic_cast<juce::Slider*> (&component) != nullptr)
    {
        const auto accentToken = std::pair { previous.accent_neutral, current.accent_neutral };
        update (juce::Slider::thumbColourId, accentToken);
        update (juce::Slider::trackColourId, accentToken);
        update (juce::Slider::rotarySliderFillColourId, accentToken);
        update (juce::Slider::rotarySliderOutlineColourId,
                std::pair { previous.pill_inactive_border, current.pill_inactive_border });
        update (juce::Slider::textBoxTextColourId);
        update (juce::Slider::textBoxBackgroundColourId);
        update (juce::Slider::textBoxOutlineColourId);
    }

    if (dynamic_cast<juce::ComboBox*> (&component) != nullptr)
    {
        update (juce::ComboBox::backgroundColourId);
        update (juce::ComboBox::textColourId);
        update (juce::ComboBox::outlineColourId);
    }

    if (dynamic_cast<juce::TextEditor*> (&component) != nullptr)
    {
        update (juce::TextEditor::backgroundColourId);
        update (juce::TextEditor::textColourId);
        update (juce::TextEditor::outlineColourId);
        update (juce::TextEditor::focusedOutlineColourId);
        update (juce::TextEditor::highlightColourId);
        update (juce::TextEditor::highlightedTextColourId);
    }

    if (dynamic_cast<juce::TreeView*> (&component) != nullptr)
        update (juce::TreeView::backgroundColourId);

    if (dynamic_cast<juce::ListBox*> (&component) != nullptr)
    {
        update (juce::ListBox::backgroundColourId);
        update (juce::ListBox::outlineColourId);
        update (juce::ListBox::textColourId);
    }

    if (dynamic_cast<juce::ScrollBar*> (&component) != nullptr)
    {
        update (juce::ScrollBar::backgroundColourId);
        update (juce::ScrollBar::thumbColourId);
    }

    if (dynamic_cast<juce::TabbedComponent*> (&component) != nullptr)
    {
        update (juce::TabbedComponent::backgroundColourId);
        update (juce::TabbedComponent::outlineColourId);
    }

    if (dynamic_cast<juce::DocumentWindow*> (&component) != nullptr)
    {
        update (juce::DocumentWindow::backgroundColourId);
        update (juce::DocumentWindow::textColourId);
    }

    if (dynamic_cast<juce::GroupComponent*> (&component) != nullptr)
    {
        update (juce::GroupComponent::outlineColourId);
        update (juce::GroupComponent::textColourId);
    }

    if (dynamic_cast<juce::TooltipWindow*> (&component) != nullptr)
    {
        update (juce::TooltipWindow::backgroundColourId);
        update (juce::TooltipWindow::textColourId);
        update (juce::TooltipWindow::outlineColourId);
    }

    if (dynamic_cast<juce::BubbleComponent*> (&component) != nullptr)
    {
        update (juce::BubbleComponent::backgroundColourId);
        update (juce::BubbleComponent::outlineColourId);
    }

    if (auto* panelCard = dynamic_cast<PanelCard*> (&component))
        panelCard->refreshThemeColors (previous, current);

    component.repaint();
    for (int index = 0; index < component.getNumChildComponents(); ++index)
        updateComponentColours (*component.getChildComponent (index), previous, current);
}
}

void theme::refreshComponentColors (juce::Component& component,
                                   const ThemeColors::Palette& previous,
                                   const ThemeColors::Palette& current)
{
    updateComponentColours (component, previous, current);
}
