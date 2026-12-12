#pragma once

#include "MxButton.h"
#include "MxComboBox.h"
#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>

namespace mx
{
enum class MxPresetMenuAction
{
    save,
    saveAs,
    rename,
    deletePreset,
    resetToInit
};

class MxPresetBar final : public juce::Component
{
public:
    MxPresetBar();

    void setSkin (MxSkin);
    void setPresetControlsVisible (bool);
    void setMenuVisible (bool);
    bool isMenuVisible() const noexcept { return menuVisible; }
    static int selectorWidthForNames (const juce::StringArray&);
    int getPreferredWidth() const noexcept;
    void setPresetNames (const juce::StringArray&);
    int getSelectedPresetId() const;
    void setSelectedPresetId (int, juce::NotificationType = juce::sendNotificationSync);
    void setModified (bool);
    void setMenuActionEnabled (MxPresetMenuAction, bool);

    std::function<void (int)> onPresetChanged;
    std::function<void()> onPreviousPresetRequested;
    std::function<void()> onNextPresetRequested;
    std::function<void (MxPresetMenuAction)> onMenuAction;

    void resized() override;

private:
    void movePreset (int direction);
    void showMenu();
    void refreshPresetItems();
    void updatePresetTooltip();

    MxButton previousButton { "<" };
    MxComboBox presetBox { "preset" };
    MxButton nextButton { ">" };
    MxButton menuButton { "..." };
    juce::StringArray presetNames;
    std::array<bool, 5> enabledActions { true, true, true, true, true };
    MxSkin skin;
    bool presetControlsVisible = true;
    bool menuVisible = false;
    bool modified = false;
};
}
