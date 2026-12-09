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

    static constexpr int preferredWidth (bool withDbScale = false) noexcept
    {
        return withDbScale ? dbScaleColumnWidth + dbScaleGap + MxLayoutTokens::meterWidth
                           : MxLayoutTokens::meterWidth;
    }
    int getPreferredWidth() const noexcept { return preferredWidth (dbScaleVisible); }
    void setDbScaleVisible (bool);
    void setDbScaleZeroVisible (bool);
    void setScaleLabel (const juce::String&);
    bool isDbScaleVisible() const noexcept { return dbScaleVisible; }
    void setValue (float) noexcept;
    float getValue() const noexcept { return targetValue.load (std::memory_order_relaxed); }
    void setSkin (MxSkin);
    void paint (juce::Graphics&) override;

private:
    static constexpr int dbScaleColumnWidth = 36;
    static constexpr int dbScaleGap = 4;
    static constexpr float dbScaleHeaderHeight = 14.0f;

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void drawDbScale (juce::Graphics&, juce::Rectangle<float>) const;

    std::atomic<float> targetValue { 0.0f };
    float displayedValue = 0.0f;
    double lastUpdateMs = 0.0;
    MxSkin skin;
    juce::String scaleLabel;
    bool dbScaleVisible = false;
    bool dbScaleZeroVisible = false;
};
}
