#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxValueField final : public juce::Label,
                           private juce::ChangeListener
{
public:
    enum class TextRole
    {
        Value,
        Primary,
        Secondary,
        Warning
    };

    explicit MxValueField (const juce::String& text = {});
    ~MxValueField() override;

    void paint (juce::Graphics&) override;
    void setSkin (MxSkin);
    void setTransparentBackground (bool);
    void setAccentBackground (bool);
    void setTextRole (TextRole);
    void setHideTextWhileEditing (bool);

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void updateColours();

    MxSkin skin;
    TextRole textRole = TextRole::Value;
    bool transparentBackground = false;
    bool accentBackground = false;
    bool hideTextWhileEditing = false;
};
}
