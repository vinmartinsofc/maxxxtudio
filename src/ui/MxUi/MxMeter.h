#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxMeter final : public juce::Component,
                      private juce::Timer,
                      private juce::ChangeListener
{
public:
    enum class Mode
    {
        mono,
        stereo
    };

    explicit MxMeter (Mode mode = Mode::mono);
    ~MxMeter() override;

    void setSkin (MxSkin);
    void setValue (float);
    void setStereoLevels (float left, float right);
    void setChannelLabelsVisible (bool);
    float getValue() const noexcept { return leftValue; }
    float getLeftValue() const noexcept { return leftValue; }
    float getRightValue() const noexcept { return rightValue; }
    bool isClipLatched() const noexcept { return clipLatched; }
    static constexpr int lavaClipReleaseMilliseconds = 250;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    juce::Rectangle<int> channelBounds (bool rightChannel) const;

    MxSkin skin;
    Mode mode;
    bool channelLabelsVisible = true;
    float leftValue = 0.0f;
    float rightValue = 0.0f;
    juce::uint32 lastClipTimeMs = 0;
    bool clipLatched = false;
};
}
