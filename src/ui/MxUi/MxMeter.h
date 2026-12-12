#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace mx
{
class MxMeter final : public juce::Component,
                      private juce::Timer,
                      private juce::ChangeListener
{
public:
    enum class Mode
    {
        mono,
        stereo
    };

    explicit MxMeter (Mode mode = Mode::mono);
    ~MxMeter() override;

    void setSkin (MxSkin);
    void setValue (float);
    void setStereoLevels (float left, float right);
    void setStereoLevelsWithPeakHold (float left, float right, bool over,
                                      double nowMilliseconds);
    void setStereoLevelsWithPeakHold (float left, float right, bool leftOver,
                                      bool rightOver, bool holdOver,
                                      double nowMilliseconds);
    void resetPeakHoldMarkers();
    float getLeftPeakHoldMarker() const noexcept { return leftPeakHoldMarker; }
    float getRightPeakHoldMarker() const noexcept { return rightPeakHoldMarker; }
    void setThemeTokenStyle (bool);
    void setChannelLabelsVisible (bool);
    void setChannelLabels (const juce::String& left, const juce::String& right);
    float getValue() const noexcept { return leftValue; }
    float getLeftValue() const noexcept { return leftValue; }
    float getRightValue() const noexcept { return rightValue; }
    bool isClipLatched() const noexcept { return clipLatched; }
    static constexpr int lavaClipReleaseMilliseconds = 250;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct MeterHistorySample
    {
        double timeMilliseconds = 0.0;
        float left = 0.0f;
        float right = 0.0f;
    };

    static constexpr double peakHoldWindowMilliseconds = 3000.0;
    static constexpr std::size_t meterHistoryCapacity = 128;

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildStaticLayer();
    void drawStaticLayer (juce::Graphics&);
    void updatePeakHoldMarkers (double nowMilliseconds);
    juce::Rectangle<int> channelBounds (bool rightChannel) const;

    MxSkin skin;
    Mode mode;
    bool channelLabelsVisible = true;
    juce::String leftChannelLabel { "L" }, rightChannelLabel { "R" };
    float leftValue = 0.0f;
    float rightValue = 0.0f;
    float leftPeakHoldMarker = 0.0f;
    float rightPeakHoldMarker = 0.0f;
    std::array<MeterHistorySample, meterHistoryCapacity> meterHistory {};
    std::size_t meterHistoryWritePosition = 0;
    std::size_t meterHistoryCount = 0;
    bool meterMasterReadingsActive = false;
    bool meterMasterLeftOver = false;
    bool meterMasterRightOver = false;
    bool meterMasterHoldOver = false;
    bool themeTokenStyle = false;
    juce::Image staticLayer;
    int cachedWidth = 0;
    int cachedHeight = 0;
    float cachedScaleFactor = 0.0f;
    bool staticLayerDirty = true;
    juce::uint32 lastClipTimeMs = 0;
    bool clipLatched = false;
};
}
