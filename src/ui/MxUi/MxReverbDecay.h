#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxReverbDecay final : public juce::Component,
                            private juce::ChangeListener
{
public:
    MxReverbDecay();
    ~MxReverbDecay() override;

    void setSkin (MxSkin);
    void setParameters (float predelayMs, float rt60Seconds,
                        float sizePercent, float dampingPercent);
    float getTimeRangeSeconds() const noexcept;
    float getMidDbAt (float timeSeconds) const noexcept;
    float getHighDbAt (float timeSeconds) const noexcept;
    float getLowDbAt (float timeSeconds) const noexcept;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildCache();
    float getHighRt60Seconds() const noexcept;
    float getLowRt60Seconds() const noexcept;

    MxSkin skin;
    juce::Image cache;
    juce::Rectangle<float> plotBounds;
    float predelayMs = 25.0f;
    float rt60Seconds = 2.5f;
    float sizePercent = 55.0f;
    float dampingPercent = 35.0f;
};
}
