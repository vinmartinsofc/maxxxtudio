#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace mx
{
class MxMeter final : public juce::Component,
                      private juce::ChangeListener
{
public:
    enum class Mode
    {
        mono,
        stereo
    };

    explicit MxMeter (int segmentCount = 12, Mode mode = Mode::mono);
    ~MxMeter() override;

    void setSkin (MxSkin);
    void setValue (float);
    void setStereoLevels (float left, float right);
    void setChannelLabelsVisible (bool);
    float getValue() const noexcept { return leftValue; }
    float getLeftValue() const noexcept { return leftValue; }
    float getRightValue() const noexcept { return rightValue; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct SegmentGlow
    {
        juce::Image image;
        juce::Rectangle<float> bounds;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    juce::Rectangle<int> segmentBounds (bool rightChannel, int index) const;
    int activeSegmentCount (float value) const noexcept;
    juce::Colour segmentColour (int index) const noexcept;
    void rebuildGlowCache();
    void drawActiveGlow (juce::Graphics&, bool rightChannel, int activeCount) const;

    MxSkin skin;
    int segmentCount;
    Mode mode;
    bool channelLabelsVisible = true;
    float leftValue = 0.0f;
    float rightValue = 0.0f;
    std::vector<SegmentGlow> leftGlowCaches;
    std::vector<SegmentGlow> rightGlowCaches;
};
}
