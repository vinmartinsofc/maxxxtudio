#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace mx
{
class MxTabBar final : public juce::Component,
                       private juce::ChangeListener
{
public:
    MxTabBar();
    ~MxTabBar() override;

    void setTabs (const juce::StringArray&);
    void setSelectedIndex (int index, juce::NotificationType
                                      = juce::sendNotificationSync);
    int getSelectedIndex() const noexcept { return selectedIndex; }
    void setSkin (MxSkin);

    std::function<void (int)> onTabChanged;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    juce::StringArray tabs;
    MxSkin skin;
    int selectedIndex = 0;
    int hoveredIndex = -1;
};
}
