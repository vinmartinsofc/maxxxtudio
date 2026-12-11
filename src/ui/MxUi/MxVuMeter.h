#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxVuMeter final : public juce::Component,
                        private juce::Timer,
                        private juce::ChangeListener
{
public:
    static constexpr float vuAttackSeconds = 0.300f;
    static constexpr float vuReleaseSeconds = 0.300f;
    static constexpr float vuOvershootDecaySeconds = 0.180f;

    MxVuMeter();
    ~MxVuMeter() override;

    void setSkin (MxSkin);
    void setValue (float linearPeak) noexcept;
    void setTitle (const juce::String&);
    float getValue() const noexcept { return targetValue.load (std::memory_order_relaxed); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void rebuildCache();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    MxSkin skin;
    juce::Image frameCache;
    juce::String title;
    std::atomic<float> targetValue { 0.0f };
    float displayedDb = -60.0f;
    float overshootDb = -60.0f;
    double lastUpdateMs = 0.0;
};
}
