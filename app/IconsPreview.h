#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class IconPreviewWindow final : public juce::DocumentWindow
{
public:
    IconPreviewWindow();
    void closeButtonPressed() override;
};
