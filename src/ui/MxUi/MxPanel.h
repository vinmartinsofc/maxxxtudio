#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace mx
{
class MxPanel final : public juce::Component,
                      private juce::ChangeListener
{
public:
    MxPanel (juce::String title, juce::String subtitle = {});
    ~MxPanel() override;

    void setSkin (MxSkin);
    void addAndMakeVisible (juce::Component&);
    juce::Rectangle<int> getContentBounds() const noexcept;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void drawBackground (juce::Graphics&, juce::Rectangle<float>) const;
    void rebuildBackground();
    void layoutChildren();

    juce::String title;
    juce::String subtitle;
    MxSkin skin;
    juce::Image backgroundCache;
    std::vector<juce::Component::SafePointer<juce::Component>> contentChildren;
};
}
