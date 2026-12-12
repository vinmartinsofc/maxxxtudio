#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace mx
{
class MxCompCurve final : public juce::Component,
                          private juce::ChangeListener
{
public:
    MxCompCurve();
    ~MxCompCurve() override;

    void setSkin (MxSkin);
    void setCurveParameters (float thresholdDb, float ratio, float kneeDb);
    void setInputLevelDb (float);
    float getOutputDbForInputDb (float inputDb) const noexcept;
    float getInputLevelDb() const noexcept { return inputLevelDb; }
    juce::Rectangle<float> getPlotBounds() const noexcept { return plotBounds; }

    std::function<void()> onThresholdDragStart;
    std::function<void (float)> onThresholdChanged;
    std::function<void()> onThresholdDragEnd;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildGridCache();
    void rebuildCurvePath();
    juce::Point<float> mapPoint (float inputDb, float outputDb) const noexcept;
    float thresholdFromX (float x) const noexcept;

    static constexpr float minimumDb = -48.0f;
    static constexpr float maximumDb = 0.0f;
    MxSkin skin;
    juce::Image gridCache;
    juce::Rectangle<float> plotBounds;
    juce::Path curvePath;
    float thresholdDb = -24.0f;
    float ratio = 4.0f;
    float kneeDb = 6.0f;
    float inputLevelDb = minimumDb;
    bool draggingThreshold = false;
};
}
