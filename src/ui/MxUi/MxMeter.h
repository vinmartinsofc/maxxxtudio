#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxMeter final : public juce::Component,
                      private juce::ChangeListener
{
public:
    explicit MxMeter (int segmentCount = 12);
    ~MxMeter() override;

    void setSkin (MxSkin);
    void setValue (float);
    float getValue() const noexcept { return value; }

    void paint (juce::Graphics&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    juce::Rectangle<int> segmentBounds (int index) const;
    int activeSegmentCount() const noexcept;

    MxSkin skin;
    int segmentCount;
    float value = 0.0f;
};
}
