#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxBipolarMeter final : public juce::Component,
                             private juce::ChangeListener
{
public:
    enum class ColourMode
    {
        balance,
        correlation
    };

    MxBipolarMeter();
    ~MxBipolarMeter() override;

    void setSkin (MxSkin);
    void setValue (float);
    void setColourMode (ColourMode);
    float getValue() const noexcept { return value; }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildStaticLayer();
    void drawStaticLayer (juce::Graphics&);
    juce::Rectangle<float> trackBounds() const;

    MxSkin skin;
    float value = 0.0f;
    ColourMode colourMode = ColourMode::balance;
    juce::Image staticLayer;
    int cachedWidth = 0;
    int cachedHeight = 0;
    float cachedScaleFactor = 0.0f;
    bool staticLayerDirty = true;
};
}
