#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxCard final : public juce::Component,
                     private juce::ChangeListener
{
public:
    explicit MxCard (juce::String title, juce::String subtitle = {});
    ~MxCard() override;

    void setSkin (MxSkin);
    void setIconComponent (juce::Component*);
    juce::Rectangle<int> getContentBounds() const noexcept;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildBackground (bool force = false);
    void drawBackground (juce::Graphics&, juce::Rectangle<float>) const;
    void layoutIcon();

    juce::String title;
    juce::String subtitle;
    MxSkin skin;
    juce::Component::SafePointer<juce::Component> icon;
    juce::Image backgroundCache;
    int cachedWidth = 0;
    int cachedHeight = 0;
    float cachedScaleFactor = 0.0f;
};
}
