#include "TaskStatusBar.h"
#include "Fonts.h"
#include "Theme.h"

TaskStatusBar::TaskStatusBar (TaskRegistry& taskRegistry)
    : registry (taskRegistry), indicator (taskRegistry, "global")
{
    addChildComponent (indicator);
    addAndMakeVisible (label);
    addAndMakeVisible (audioStatusLabel);
    addAndMakeVisible (cancelButton);

    label.setColour (juce::Label::textColourId, theme::textDim());
    label.setFont (theme::fontOptions (12.0f));
    audioStatusLabel.setColour (juce::Label::textColourId, theme::textDim());
    audioStatusLabel.setFont (Fonts::mono (11.0f));
    audioStatusLabel.setJustificationType (juce::Justification::centredRight);

    cancelButton.setTooltip ("Cancel the current task.");
    cancelButton.setMouseClickGrabsKeyboardFocus (false);
    cancelButton.setColour (juce::TextButton::buttonColourId, theme::control());
    cancelButton.setColour (juce::TextButton::buttonOnColourId, theme::pressed());
    cancelButton.setColour (juce::TextButton::textColourOffId, theme::text());
    cancelButton.onClick = [this]
    {
        if (currentTask.has_value())
            registry.cancel (currentTask->id);
    };

    registry.addListener (*this);
    refreshTask();
}

TaskStatusBar::~TaskStatusBar()
{
    registry.removeListener (*this);
}

void TaskStatusBar::setAudioStatusText (const juce::String& text)
{
    if (audioStatusLabel.getText() == text)
        return;
    audioStatusLabel.setText (text, juce::dontSendNotification);
    resized();
}

void TaskStatusBar::paint (juce::Graphics& g)
{
    theme::drawChromeSurface (g, getLocalBounds().toFloat(), 0.0f, theme::panel().darker (0.14f));
    g.setColour (theme::ThemeColors::border_subtle);
    g.drawHorizontalLine (0, 0.0f, static_cast<float> (getWidth()));

    if (! currentTask.has_value())
    {
        const float dotSize = 7.0f;
        const float dotX = 12.0f;
        const float dotY = static_cast<float> (getHeight()) * 0.5f - dotSize * 0.5f;
        g.setColour (theme::ThemeColors::transport_play.withAlpha (0.28f));
        g.fillEllipse (dotX - 2.0f, dotY - 2.0f, dotSize + 4.0f, dotSize + 4.0f);
        g.setColour (theme::ThemeColors::transport_play);
        g.fillEllipse (dotX, dotY, dotSize, dotSize);
    }

    if (currentTask.has_value() && currentTask->progress >= 0.0)
    {
        auto progressBounds = getLocalBounds().removeFromBottom (2).toFloat();
        g.setColour (theme::control());
        g.fillRect (progressBounds);
        g.setColour (theme::accent());
        progressBounds.setWidth (progressBounds.getWidth()
                                 * static_cast<float> (currentTask->progress));
        g.fillRect (progressBounds);
    }
}

void TaskStatusBar::resized()
{
    auto area = getLocalBounds().reduced (8, 2);
    if (cancelButton.isVisible())
    {
        cancelButton.setBounds (area.removeFromRight (84));
        area.removeFromRight (8);
    }
    else
    {
        cancelButton.setBounds ({});
    }
    if (audioStatusLabel.getText().isNotEmpty() && area.getWidth() > 240)
    {
        audioStatusLabel.setVisible (true);
        audioStatusLabel.setBounds (area.removeFromRight (168));
        area.removeFromRight (8);
    }
    else
    {
        audioStatusLabel.setVisible (false);
        audioStatusLabel.setBounds ({});
    }
    if (currentTask.has_value())
    {
        indicator.setBounds (area.removeFromLeft (20));
        area.removeFromLeft (6);
    }
    else
    {
        area.removeFromLeft (18);
    }
    label.setBounds (area);
}

void TaskStatusBar::taskRegistryChanged()
{
    refreshTask();
}

void TaskStatusBar::refreshTask()
{
    currentTask = registry.latestForTarget ("global");
    label.setText (currentTask.has_value() ? currentTask->label : theme::ui ("Ready"),
                   juce::dontSendNotification);
    label.setColour (juce::Label::textColourId,
                     currentTask.has_value() ? theme::text() : theme::textDim());
    cancelButton.setVisible (currentTask.has_value() && currentTask->cancelable);
    repaint();
}
