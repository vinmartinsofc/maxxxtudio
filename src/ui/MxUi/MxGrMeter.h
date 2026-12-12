#pragma once

#include "MxSkin.h"
#include <atomic>
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxGrMeter final : public juce::Component,
                        private juce::Timer,
                        private juce::ChangeListener
{
public:
    MxGrMeter();
    ~MxGrMeter() override;

    void setSkin (MxSkin);
    void setGainReductionDb (float leftDb, float rightDb = 0.0f) noexcept;
    void setLinked (bool);
    bool isLinked() const noexcept { return linked; }
    float getGainReductionDb (int channel = 0) const noexcept;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildStaticCache();

    std::atomic<float> targetLeftDb { 0.0f };
    std::atomic<float> targetRightDb { 0.0f };
    float displayedLeftDb = 0.0f;
    float displayedRightDb = 0.0f;
    double lastUpdateMs = 0.0;
    MxSkin skin;
    juce::Image staticCache;
    bool linked = true;
};
}
