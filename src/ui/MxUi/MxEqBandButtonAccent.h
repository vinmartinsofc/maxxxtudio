#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxEqBandButtonAccent final : public juce::Component
{
public:
    explicit MxEqBandButtonAccent (juce::Colour);

    void setAccentColour (juce::Colour);
    void setSelected (bool);
    void paint (juce::Graphics&) override;

private:
    juce::Colour accentColour;
    bool selected = false;
};
}
