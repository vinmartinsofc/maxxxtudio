#pragma once

#include "Theme.h"

namespace nativePluginUi
{
inline constexpr int kKnobPrimary = 54;
inline constexpr int kKnobStandard = 46;
inline constexpr int kKnobDrum = 40;

inline const juce::Colour chassis { 0xff121215 };
inline const juce::Colour chassisBorder { 0xff26262c };
inline const juce::Colour well { 0xff18181c };
inline const juce::Colour wellBorder { 0xff222229 };
inline const juce::Colour title { 0xfff2f2f5 };
inline const juce::Colour subtitle { 0xff6e6e7a };
inline const juce::Colour parameterLabel { 0xffe4e4e8 };
inline const juce::Colour parameterValue { 0xffa8a8b4 };

inline void drawChassis (juce::Graphics& graphics, juce::Rectangle<int> bounds)
{
    const auto area = bounds.toFloat();
    graphics.setColour (chassis);
    graphics.fillRect (area);
    graphics.setColour (chassisBorder);
    graphics.drawRect (area.reduced (0.5f), 1.0f);
}

inline void drawWell (juce::Graphics& graphics, juce::Rectangle<int> bounds)
{
    const auto area = bounds.toFloat();
    graphics.setColour (well);
    graphics.fillRoundedRectangle (area, 6.0f);
    graphics.setColour (wellBorder);
    graphics.drawRoundedRectangle (area.reduced (0.5f), 6.0f, 1.0f);
}

inline void drawHeader (juce::Graphics& graphics, juce::Rectangle<int> bounds,
                        const juce::String& heading, const juce::String& detail)
{
    auto area = bounds;
    graphics.setColour (title);
    graphics.setFont (theme::fontOptions (14.0f, juce::Font::bold));
    graphics.drawText (heading.toUpperCase(), area.removeFromTop (19),
                       juce::Justification::centredLeft, true);
    graphics.setColour (subtitle);
    graphics.setFont (theme::fontOptions (9.0f, juce::Font::bold));
    graphics.drawText (detail.toUpperCase(), area.removeFromTop (14),
                       juce::Justification::centredLeft, true);
}

inline void styleButton (juce::TextButton& button)
{
    button.setColour (juce::TextButton::buttonColourId, well);
    button.setColour (juce::TextButton::buttonOnColourId, theme::accent());
    button.setColour (juce::TextButton::textColourOffId, title);
    button.setColour (juce::TextButton::textColourOnId, title);
}

inline void styleToggle (juce::ToggleButton& button)
{
    button.setColour (juce::ToggleButton::textColourId, parameterLabel);
    button.setColour (juce::ToggleButton::tickColourId, theme::accent());
}

inline void styleComboBox (juce::ComboBox& box)
{
    box.setColour (juce::ComboBox::backgroundColourId, well);
    box.setColour (juce::ComboBox::textColourId, title);
    box.setColour (juce::ComboBox::outlineColourId, wellBorder);
    box.setColour (juce::ComboBox::arrowColourId, parameterValue);
}

inline void styleParameterLabel (juce::Label& label)
{
    label.setColour (juce::Label::textColourId, parameterLabel);
    label.setFont (theme::fontOptions (11.5f));
    label.setJustificationType (juce::Justification::centred);
    label.setInterceptsMouseClicks (false, false);
}

inline void styleParameterValue (juce::Label& label)
{
    label.setColour (juce::Label::textColourId, parameterValue);
    label.setFont (theme::fontOptions (12.0f));
    label.setJustificationType (juce::Justification::centred);
    label.setInterceptsMouseClicks (false, false);
}

inline void styleRotarySlider (juce::Slider& slider)
{
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, theme::accent());
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, chassisBorder);
    slider.setColour (juce::Slider::thumbColourId, title);
}
}
