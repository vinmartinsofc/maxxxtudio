#pragma once

#include "MxSkin.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

namespace mx
{
class MxToggle final : public juce::Component,
                       private juce::ChangeListener,
                       private juce::Button::Listener
{
public:
    MxToggle (juce::AudioProcessorValueTreeState&, const juce::String& parameterId,
              const juce::String& label);
    explicit MxToggle (const juce::String& label);
    ~MxToggle() override;

    void setSkin (MxSkin);
    void setTooltip (const juce::String&);
    void setPairLeftAligned (bool);
    void setToggleState (bool, juce::NotificationType = juce::sendNotificationSync);
    bool getToggleState() const noexcept;
    void setToggleEnabled (bool);
    std::function<void(bool)> onStateChange;
    bool isPairLeftAligned() const noexcept { return pairLeftAligned; }
    std::function<void()> onDoubleClick;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void buttonClicked (juce::Button*) override;
    void buttonStateChanged (juce::Button*) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    juce::Rectangle<float> getTrackBounds() const;
    void rebuildGlowCache();
    class InvisibleToggleLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override {}
    };

    juce::String label;
    MxSkin skin;
    InvisibleToggleLookAndFeel lookAndFeel;
    juce::ToggleButton button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    juce::Image glowCache;
    juce::Rectangle<float> glowBounds;
    bool pairLeftAligned = false;
    void initialise (const juce::String& toggleName);
};
}
