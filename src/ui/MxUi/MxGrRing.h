#pragma once

#include "MxSkin.h"
#include <atomic>
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxGrRing final : public juce::Component,
                       private juce::Timer,
                       private juce::ChangeListener
{
public:
    MxGrRing();
    ~MxGrRing() override;

    void setSkin (MxSkin);
    void setGainReductionDb (float) noexcept;
    float getGainReductionDb() const noexcept
    {
        return targetGainReductionDb.load (std::memory_order_relaxed);
    }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void rebuildTrackCache();

    std::atomic<float> targetGainReductionDb { 0.0f };
    float displayedGainReductionDb = 0.0f;
    double lastUpdateMs = 0.0;
    MxSkin skin;
    juce::Image trackCache;
};
}
