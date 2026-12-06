#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace mx
{
class MxGlassDisplay final : public juce::Component,
                             private juce::ChangeListener
{
public:
    using ContentPainter = std::function<void (juce::Graphics&, juce::Rectangle<float>)>;

    MxGlassDisplay();
    ~MxGlassDisplay() override;

    void setSkin (MxSkin);
    void setContentPainter (ContentPainter);
    juce::Rectangle<float> getContentBounds() const noexcept;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void drawBackground (juce::Graphics&, juce::Rectangle<float>) const;
    void rebuildBackground();

    MxSkin skin;
    ContentPainter contentPainter;
    juce::Image backgroundCache;
};
}
