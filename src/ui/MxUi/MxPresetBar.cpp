#include "MxPresetBar.h"

#include "MxLayoutTokens.h"

#include <utility>

namespace mx
{
MxPresetBar::MxPresetBar()
    : skin (MxSkin::current())
{
    previousButton.setActionStyle (true);
    previousButton.setPluginStandardStyle (true);
    previousButton.setTooltip ("Previous preset");
    nextButton.setActionStyle (true);
    nextButton.setPluginStandardStyle (true);
    nextButton.setTooltip ("Next preset");
    menuButton.setActionStyle (true);
    menuButton.setPluginStandardStyle (true);
    menuButton.setTooltip ("Preset actions");

    addAndMakeVisible (previousButton);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (nextButton);
    addAndMakeVisible (menuButton);

    previousButton.onClick = [this] { movePreset (-1); };
    nextButton.onClick = [this] { movePreset (1); };
    presetBox.getComboBox().onChange = [this]
    {
        if (onPresetChanged && presetBox.getSelectedId() > 0)
            onPresetChanged (presetBox.getSelectedId() - 1);
    };
    menuButton.onClick = [this] { showMenu(); };
    setSkin (skin);
}

void MxPresetBar::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    previousButton.setSkin (skin);
    nextButton.setSkin (skin);
    menuButton.setSkin (skin);
    presetBox.setSkin (skin);
}

void MxPresetBar::setPresetControlsVisible (bool shouldBeVisible)
{
    presetControlsVisible = shouldBeVisible;
    previousButton.setVisible (shouldBeVisible);
    presetBox.setVisible (shouldBeVisible);
    nextButton.setVisible (shouldBeVisible);
    resized();
}

void MxPresetBar::setMenuVisible (bool shouldBeVisible)
{
    menuVisible = shouldBeVisible;
    menuButton.setVisible (shouldBeVisible);
    resized();
}

int MxPresetBar::getPreferredWidth() const noexcept
{
    auto width = 0;
    auto columns = 0;
    if (presetControlsVisible)
    {
        width += MxLayoutTokens::controlHeight * 2
               + MxLayoutTokens::presetSelectorWidth;
        columns += 3;
    }
    if (menuVisible)
    {
        width += MxLayoutTokens::controlHeight;
        ++columns;
    }
    return width + juce::jmax (0, columns - 1) * MxLayoutTokens::gap;
}

void MxPresetBar::setPresetNames (const juce::StringArray& names)
{
    const auto selectedId = presetBox.getSelectedId();
    presetNames = names;
    refreshPresetItems();
    presetBox.setSelectedId (juce::jlimit (0, names.size(),
        selectedId > 0 ? selectedId : (names.isEmpty() ? 0 : 1)),
        juce::dontSendNotification);
}

int MxPresetBar::getSelectedPresetId() const
{
    return presetBox.getSelectedId();
}

void MxPresetBar::setSelectedPresetId (int itemId,
                                      juce::NotificationType notification)
{
    presetBox.setSelectedId (itemId, notification);
}

void MxPresetBar::setModified (bool shouldBeModified)
{
    if (modified == shouldBeModified)
        return;
    modified = shouldBeModified;
    const auto selectedId = presetBox.getSelectedId();
    refreshPresetItems();
    presetBox.setSelectedId (selectedId, juce::dontSendNotification);
}

void MxPresetBar::setMenuActionEnabled (MxPresetMenuAction action, bool enabled)
{
    enabledActions[static_cast<std::size_t> (action)] = enabled;
}

void MxPresetBar::resized()
{
    auto bounds = getLocalBounds();
    if (presetControlsVisible)
    {
        previousButton.setBounds (bounds.removeFromLeft (
            MxLayoutTokens::controlHeight));
        bounds.removeFromLeft (MxLayoutTokens::gap);
        presetBox.setBounds (bounds.removeFromLeft (
            MxLayoutTokens::presetSelectorWidth));
        bounds.removeFromLeft (MxLayoutTokens::gap);
        nextButton.setBounds (bounds.removeFromLeft (
            MxLayoutTokens::controlHeight));
        bounds.removeFromLeft (MxLayoutTokens::gap);
    }
    if (menuVisible)
        menuButton.setBounds (bounds.removeFromLeft (
            MxLayoutTokens::controlHeight));
}

void MxPresetBar::movePreset (int direction)
{
    if (direction < 0 && onPreviousPresetRequested)
    {
        onPreviousPresetRequested();
        return;
    }
    if (direction > 0 && onNextPresetRequested)
    {
        onNextPresetRequested();
        return;
    }

    const auto current = presetBox.getSelectedId();
    const auto last = presetBox.getComboBox().getNumItems();
    if (direction < 0 && current > 1)
        presetBox.setSelectedId (current - 1);
    else if (direction > 0 && current > 0 && current < last)
        presetBox.setSelectedId (current + 1);
}

void MxPresetBar::showMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Save", enabledActions[0]);
    menu.addItem (2, "Save As...", enabledActions[1]);
    menu.addItem (3, "Rename", enabledActions[2]);
    menu.addItem (4, "Delete", enabledActions[3]);
    menu.addSeparator();
    menu.addItem (5, "Reset to Init", enabledActions[4]);

    juce::Component::SafePointer<MxPresetBar> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options(), [safeThis] (int result)
    {
        if (safeThis == nullptr || result < 1 || result > 5)
            return;
        if (safeThis->onMenuAction)
            safeThis->onMenuAction (static_cast<MxPresetMenuAction> (result - 1));
    });
}

void MxPresetBar::refreshPresetItems()
{
    const auto selectedId = presetBox.getSelectedId();
    // Avoid queuing onChange while rebuilding; it would reload and refresh this list again.
    presetBox.getComboBox().clear (juce::dontSendNotification);
    for (int index = 0; index < presetNames.size(); ++index)
    {
        auto name = presetNames[index];
        if (modified && index + 1 == selectedId)
            name << "*";
        presetBox.addItem (name, index + 1);
    }
}
}
