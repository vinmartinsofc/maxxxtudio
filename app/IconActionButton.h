#pragma once

#include "Icons.h"
#include <juce_gui_basics/juce_gui_basics.h>

class IconActionButton final : public juce::Button, private juce::Timer
{
public:
    IconActionButton (icons::IconId, const juce::String& name,
                      juce::String label = {}, float iconSize = 14.0f);

    void setIcon (icons::IconId);
    void setCollapsed (bool collapsed, bool animate = true);
    void paintButton (juce::Graphics&, bool mouseOver, bool buttonDown) override;

private:
    void timerCallback() override;

    icons::IconId icon;
    juce::String label;
    float iconSize;
    float rotation = 0.0f, targetRotation = 0.0f, startRotation = 0.0f;
    double animationStartMs = 0.0;
};
