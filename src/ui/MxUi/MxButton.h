#pragma once

#include "MxLookAndFeel.h"
#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxButton final : public juce::TextButton,
                       private juce::ChangeListener
{
public:
    explicit MxButton (const juce::String& text);
    ~MxButton() override;

    void setSkin (MxSkin);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class ButtonLookAndFeel final : public MxLookAndFeel
    {
    public:
        void setSkin (MxSkin);
        void drawButtonBackground (juce::Graphics&, juce::Button&,
                                   const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;

    private:
        void skinChanged() override;
        MxSkin skin;
    };

    void rebuildGlowCache();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    MxSkin skin;
    ButtonLookAndFeel lookAndFeel;
    juce::Image glowCache;
};
}
