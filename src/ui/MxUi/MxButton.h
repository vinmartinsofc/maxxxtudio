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
    void setActionStyle (bool);
    void setPluginStandardStyle (bool);
    void setIndicatorVisible (bool);
    void resized() override;

private:
    class ButtonLookAndFeel final : public MxLookAndFeel
    {
    public:
        void setSkin (MxSkin);
        void setFaceImage (const juce::Image*);
        void setActionStyle (bool);
        void setPluginStandardStyle (bool);
        void setIndicatorVisible (bool);
        void setIndicatorGlowImage (const juce::Image*);
        void drawButtonBackground (juce::Graphics&, juce::Button&,
                                   const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;

    private:
        void skinChanged() override;
        MxSkin skin;
        const juce::Image* faceImage = nullptr;
        const juce::Image* indicatorGlowImage = nullptr;
        bool actionStyle = false;
        bool pluginStandardStyle = false;
        bool indicatorVisible = false;
    };

    void rebuildFaceCache();
    void rebuildIndicatorGlowCache();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    MxSkin skin;
    juce::Image faceCache;
    juce::Image indicatorGlowCache;
    ButtonLookAndFeel lookAndFeel;
};
}
