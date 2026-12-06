#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxLookAndFeel : public juce::LookAndFeel_V4,
                      private juce::ChangeListener
{
public:
    MxLookAndFeel();
    ~MxLookAndFeel() override;

protected:
    virtual void skinChanged() = 0;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
};
}
