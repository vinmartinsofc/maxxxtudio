#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxDynamicRangeMeter final : public juce::Component,
                                  private juce::ChangeListener
{
public:
    MxDynamicRangeMeter();
    ~MxDynamicRangeMeter() override;

    void setSkin (MxSkin);
    void setValues (float leftDb, float rightDb);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildStaticLayer();
    void drawStaticLayer (juce::Graphics&);
    juce::Rectangle<float> barBounds (bool rightChannel) const;

    MxSkin skin;
    float leftDb = 0.0f;
    float rightDb = 0.0f;
    juce::Image staticLayer;
    int cachedWidth = 0;
    int cachedHeight = 0;
    float cachedScaleFactor = 0.0f;
    bool staticLayerDirty = true;
};
}
