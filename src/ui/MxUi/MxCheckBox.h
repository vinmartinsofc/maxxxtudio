#pragma once

#include "MxSkin.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace mx
{
class MxCheckBox final : public juce::Component,
                         private juce::ChangeListener
{
public:
    MxCheckBox (juce::AudioProcessorValueTreeState&, const juce::String& parameterId,
                const juce::String& label);
    ~MxCheckBox() override;

    void setSkin (MxSkin);
    void setTooltip (const juce::String&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    class InvisibleToggleLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override {}
    };

    void rebuildGlowCache();

    juce::String label;
    MxSkin skin;
    InvisibleToggleLookAndFeel lookAndFeel;
    juce::ToggleButton button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    juce::Image glowCache;
};
}
