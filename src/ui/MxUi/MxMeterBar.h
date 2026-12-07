#pragma once

#include "MxLayoutTokens.h"
#include "MxSkin.h"
#include <atomic>
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxMeterBar final : public juce::Component,
                         private juce::Timer,
                         private juce::ChangeListener
{
public:
    MxMeterBar();
    ~MxMeterBar() override;

    static constexpr int preferredWidth() noexcept { return MxLayoutTokens::meterWidth; }
    void setValue (float) noexcept;
    float getValue() const noexcept { return targetValue.load (std::memory_order_relaxed); }
    void setSkin (MxSkin);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    std::atomic<float> targetValue { 0.0f };
    float displayedValue = 0.0f;
    double lastUpdateMs = 0.0;
    MxSkin skin;
};
}
