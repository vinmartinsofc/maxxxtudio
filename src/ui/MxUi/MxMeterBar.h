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
    bool isDbScaleVisible() const noexcept { return dbScaleVisible; }
    void setDbRange (float dbRange) noexcept;
    float getDbRange() const noexcept { return dbRange; }
    void setPeakHoldEnabled (bool shouldUsePeakHold) noexcept;
    bool isPeakHoldEnabled() const noexcept { return peakHoldEnabled; }
    void setPeakHoldSeconds (float seconds) noexcept;
    void setValue (float) noexcept;
    float getValue() const noexcept { return targetValue.load (std::memory_order_relaxed); }
    void setSkin (MxSkin);
    void paint (juce::Graphics&) override;

private:
    static constexpr int dbScaleColumnWidth = 42;
    static constexpr int dbScaleGap = 2;

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void drawDbScale (juce::Graphics&, juce::Rectangle<float>) const;

    std::atomic<float> targetValue { 0.0f };
    float displayedValue = 0.0f;
    float peakHoldValue = 0.0f;
    double peakHoldUntilMs = 0.0;
    float dbRange = 48.0f;
    float peakHoldSeconds = 0.70f;
    bool peakHoldEnabled = false;
    double lastUpdateMs = 0.0;
    MxSkin skin;
    bool dbScaleVisible = false;
};
}
