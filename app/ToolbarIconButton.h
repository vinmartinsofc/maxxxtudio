#pragma once

#include "Icons.h"
#include <juce_gui_basics/juce_gui_basics.h>

class ToolbarIconButton final : public juce::Button
{
public:
    ToolbarIconButton (icons::IconId, const juce::String& name);

    void setIcon (icons::IconId);
    icons::IconId getIcon() const noexcept { return icon; }
    void paintButton (juce::Graphics&, bool mouseOver, bool buttonDown) override;

private:
    icons::IconId icon;
};
