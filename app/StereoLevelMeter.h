#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>

class StereoLevelMeter final : public juce::Component,
                               private juce::Timer,
                               private juce::ChangeListener
{
public:
    enum class Density { Compact, Detailed, Scope };
    enum class Orientation { Vertical, Horizontal };

    explicit StereoLevelMeter (Density, bool showScale = false,
                               Orientation = Orientation::Vertical);
    ~StereoLevelMeter() override;

    void setLevels (float left, float right);
    void setLevels (float left, float right, float leftRms, float rightRms);
    float getTargetLevelDb (int channel) const noexcept
    {
        return channels[static_cast<std::size_t> (channel <= 0 ? 0 : 1)].targetDb;
    }
    void setChannelCount (int);
    int getChannelCount() const noexcept { return channelCount; }
    void setOrientation (Orientation);
    Orientation getOrientation() const noexcept { return orientation; }
    void setChannelLabel (int channel, juce::String label);
    void setInputLabelVisible (bool);
    void resetPeakHold();
    void clearClipIndicators();
    std::function<void()> onReset;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    struct Channel
    {
        float targetDb = -60.0f, rmsDb = -60.0f;
        float levelDb = -60.0f;
        float holdDb = -60.0f;
        float lastPaintedLevelDb = -60.0f;
        float lastPaintedHoldDb = -60.0f;
        double holdUntilMs = 0.0;
        double clipHoldUntilMs = 0.0;
        bool clipTriggerPending = false;
        bool clipped = false;
        bool lastPaintedClipped = false;
    };

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    static float toDb (float);
    static float dbToY (float, float, float);
    void drawChannel (juce::Graphics&, const Channel&, float x, float width,
                      float top, float height);

    Density density;
    bool showScale = false;
    Orientation orientation;
    mx::MxSkin skin;
    bool showInputLabel = false;
    std::array<juce::String, 2> channelLabels { "L", "R" };
    int channelCount = 2;
    std::array<Channel, 2> channels;
    double lastTickMs = 0.0;
};
