#include "Theme.h"
#include "PanelCard.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace
{
void updateColour (juce::Component& component, int colourId,
                   const theme::ThemeColors::Palette& previous,
                   const theme::ThemeColors::Palette& current)
{
    if (! component.isColourSpecified (colourId))
        return;

    const auto oldColours = std::array {
        previous.bg_canvas, previous.bg_panel, previous.bg_surface,
        previous.bg_surface_active, previous.border_subtle, previous.border_active,
        previous.accent_neutral, previous.text_primary, previous.text_secondary
    };
    const auto newColours = std::array {
        current.bg_canvas, current.bg_panel, current.bg_surface,
        current.bg_surface_active, current.border_subtle, current.border_active,
        current.accent_neutral, current.text_primary, current.text_secondary
    };
    const auto existing = component.findColour (colourId, false);
    const auto opaqueExisting = existing.withAlpha (1.0f);

    for (std::size_t index = 0; index < oldColours.size(); ++index)
    {
        if (opaqueExisting == oldColours[index].withAlpha (1.0f))
        {
            component.setColour (colourId, newColours[index].withAlpha (existing.getFloatAlpha()));
            return;
        }
    }
}

void updateComponentColours (juce::Component& component,
                             const theme::ThemeColors::Palette& previous,
                             const theme::ThemeColors::Palette& current)
{
    const auto update = [&] (int colourId)
    {
        updateColour (component, colourId, previous, current);
    };

    if (dynamic_cast<juce::Label*> (&component) != nullptr)
    {
        update (juce::Label::textColourId);
        update (juce::Label::backgroundColourId);
        update (juce::Label::outlineColourId);
    }

    if (dynamic_cast<juce::TextButton*> (&component) != nullptr)
    {
        update (juce::TextButton::buttonColourId);
        update (juce::TextButton::buttonOnColourId);
        update (juce::TextButton::textColourOffId);
        update (juce::TextButton::textColourOnId);
    }

    if (dynamic_cast<juce::Slider*> (&component) != nullptr)
    {
        update (juce::Slider::thumbColourId);
        update (juce::Slider::trackColourId);
        update (juce::Slider::rotarySliderFillColourId);
        update (juce::Slider::rotarySliderOutlineColourId);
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
