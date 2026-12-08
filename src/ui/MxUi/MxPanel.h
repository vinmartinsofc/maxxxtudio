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
    void moved() override;
    void parentHierarchyChanged() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void drawBackground (juce::Graphics&, juce::Rectangle<float>,
                         juce::Point<int> textureAnchor) const;
    juce::Point<int> getTextureOriginInRoot() const;
    bool rebuildBackground (bool force = false);
    void layoutChildren();

    juce::String title;
    juce::String subtitle;
    MxSkin skin;
    juce::Image backgroundCache;
    juce::Point<int> cachedTextureOrigin;
    int cachedWidth = 0;
    int cachedHeight = 0;
    float cachedScaleFactor = 0.0f;
    bool backgroundCacheKeyValid = false;
    std::vector<juce::Component::SafePointer<juce::Component>> contentChildren;
};

class MxInsetSection final : public juce::Component,
                             private juce::ChangeListener
{
public:
    MxInsetSection();
    ~MxInsetSection() override;

    void setSkin (MxSkin);
    void setGrooveVisible (bool);
    void paint (juce::Graphics&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    MxSkin skin;
    bool grooveVisible = true;
};
}
