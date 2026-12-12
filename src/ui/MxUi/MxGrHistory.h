#pragma once

#include "MxSkin.h"
#include <array>
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxGrHistory final : public juce::Component,
                          private juce::ChangeListener
{
public:
    static constexpr int historyCapacity = 120;

    MxGrHistory();
    ~MxGrHistory() override;

    void setSkin (MxSkin);
    void pushGainReductionDb (float);
    int getSampleCount() const noexcept { return sampleCount; }
    float getGainReductionDb (int chronologicalIndex) const noexcept;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildStaticCache();
    void rebuildHistoryCache();

    static constexpr float grRangeDb = 24.0f;
    std::array<float, historyCapacity> samples {};
    int nextWriteIndex = 0;
    int sampleCount = 0;
    float displayedDb = 0.0f;
    MxSkin skin;
    juce::Rectangle<float> plotBounds;
    juce::Image staticCache;
    juce::Image historyCache;
};
}
