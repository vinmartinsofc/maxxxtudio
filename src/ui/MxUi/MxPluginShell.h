#pragma once

#include "MxLayoutTokens.h"
#include "MxPresetBar.h"
#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

namespace mx
{
class MxPluginShell final : public juce::Component,
                            private juce::ChangeListener
{
public:
    MxPluginShell (juce::String title, juce::String subtitle = {},
                   MxSizeClass sizeClass = MxSizeClass::M);
    ~MxPluginShell() override;

    void setTitle (const juce::String&);
    void setSubtitle (const juce::String&);
    void setHeaderIdentityLeftInset (int pixels);
    void setSizeClass (MxSizeClass);
    MxSizeClass getSizeClass() const noexcept { return sizeClass; }
    void setDisplayHeightOverride (int height);
    void clearDisplayHeightOverride();
    void setSecondaryPanelHeightOverride (int height);
    void clearSecondaryPanelHeightOverride();
    void setSideFrameTexture (juce::Image, int width);
    void setPresetControlsVisible (bool);
    bool arePresetControlsVisible() const noexcept;
    void setPresetMenuVisible (bool);
    void setPresetModified (bool);
    void setPresetMenuActionEnabled (MxPresetMenuAction, bool);
    void setResetControlVisible (bool);
    bool isResetControlVisible() const noexcept;
    void setABControlVisible (bool);
    bool isABControlVisible() const noexcept;
    void setABState (bool isStateB,
                     juce::NotificationType = juce::sendNotificationSync);
    bool isABStateB() const noexcept;
    void setHeaderLeftControl (juce::Component*, int width = 44);
    void setRightSidebar (juce::Component*, int width = 76);
    bool isRightSidebarVisible() const noexcept
    {
        return rightSidebar.getComponent() != nullptr && rightSidebarWidth > 0;
    }
    static juce::Point<int> sizeForClass (MxSizeClass) noexcept;

    void setDisplay (juce::Component*);
    void setBody (juce::Component&);
    void setSecondaryPanel (juce::Component*);
    void setSecondaryPanelVisible (bool);
    bool isSecondaryPanelVisible() const noexcept
    {
        return secondaryPanelVisible && secondaryPanel.getComponent() != nullptr;
    }
    void setFooter (juce::Component*);
    void setFooterVisible (bool);
    bool isFooterVisible() const noexcept
    {
        return footerVisible && footer.getComponent() != nullptr;
    }
    void addExtraAction (juce::Component&);
    void addExtraAction (juce::Component&, int width);
    void setPresetNames (const juce::StringArray&);
    int getSelectedPresetId() const;
    void setSelectedPresetId (int itemId,
                              juce::NotificationType = juce::sendNotificationSync);
    void setSkin (MxSkin);
    juce::Rectangle<int> getBodyBounds() const noexcept;
    juce::Rectangle<int> getDisplayBounds() const noexcept;
    juce::Rectangle<int> getRightSidebarBounds() const noexcept;

    std::function<void (int)> onPresetChanged;
    std::function<void()> onPreviousPresetRequested;
    std::function<void()> onNextPresetRequested;
    std::function<void (MxPresetMenuAction)> onPresetMenuAction;
    std::function<void()> onResetRequested;
    std::function<void (bool)> onABToggled;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Header;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void layoutContent();
    void rebuildBackground();

    std::unique_ptr<Header> header;
    juce::Component::SafePointer<juce::Component> display;
    juce::Component::SafePointer<juce::Component> body;
    juce::Component::SafePointer<juce::Component> secondaryPanel;
    juce::Component::SafePointer<juce::Component> footer;
    juce::Component::SafePointer<juce::Component> rightSidebar;
    MxSkin skin;
    juce::Image backgroundCache;
    MxSizeClass sizeClass;
    int displayHeightOverride = -1;
    int secondaryPanelHeightOverride = -1;
    int rightSidebarWidth = 0;
    juce::Image sideFrameTexture;
    int sideFrameWidth = 0;
    bool secondaryPanelVisible = true;
    bool footerVisible = true;
    juce::Rectangle<int> bodyBounds;
    juce::Rectangle<int> displayBounds;
    juce::Rectangle<int> rightSidebarBounds;
};
}
