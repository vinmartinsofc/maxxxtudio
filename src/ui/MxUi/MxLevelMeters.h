#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxLevelMeters final : public juce::Component,
                            private juce::ChangeListener
{
public:
    MxLevelMeters();
    ~MxLevelMeters() override;

    void setSkin (MxSkin);
    void setLevels (float inputPeak, float wetPeak);
    float getInputLevelDb() const noexcept { return inputLevelDb; }
    float getWetLevelDb() const noexcept { return wetLevelDb; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildStaticCache();
    static float peakToDb (float) noexcept;

    static constexpr float meterRangeDb = 60.0f;
    MxSkin skin;
    juce::Image staticCache;
    float inputLevelDb = -meterRangeDb;
    float wetLevelDb = -meterRangeDb;
};
}
