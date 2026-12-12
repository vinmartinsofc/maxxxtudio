#include "MxPresetController.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
MxPresetController::MxPresetController (MxPluginShell& targetShell,
                                        MxPresetManager& targetManager)
    : shell (targetShell), manager (targetManager)
{
    shell.setPresetNames (manager.getPresetNames());
    const auto selectedIndex = manager.getCurrentPresetIndex();
    shell.setSelectedPresetId (selectedIndex >= 0 ? selectedIndex + 1 : 0,
                               juce::dontSendNotification);
    shell.setPresetMenuVisible (true);
    shell.onPresetChanged = [this] (int index)
    {
        juce::String error;
        if (manager.loadPreset (index, error))
        {
            if (onPresetLoaded)
                onPresetLoaded();
            refresh();
        }
        else
        {
            showError (error);
            refresh();
        }
    };
    shell.onPresetMenuAction = [this] (MxPresetMenuAction action)
    {
        handleMenuAction (action);
    };
    refresh();
}

void MxPresetController::refresh()
{
    shell.setPresetNames (manager.getPresetNames());
    const auto selectedIndex = manager.getCurrentPresetIndex();
    shell.setSelectedPresetId (selectedIndex >= 0 ? selectedIndex + 1 : 0,
                               juce::dontSendNotification);
    shell.setPresetModified (manager.isModified());
    const auto isUserPreset = manager.isCurrentUserPreset();
    shell.setPresetMenuActionEnabled (MxPresetMenuAction::save, isUserPreset);
    shell.setPresetMenuActionEnabled (MxPresetMenuAction::saveAs, true);
    shell.setPresetMenuActionEnabled (MxPresetMenuAction::rename, isUserPreset);
    shell.setPresetMenuActionEnabled (MxPresetMenuAction::deletePreset, isUserPreset);
    shell.setPresetMenuActionEnabled (MxPresetMenuAction::resetToInit,
                                      manager.getPresetNames().size() > 0);
}

void MxPresetController::handleMenuAction (MxPresetMenuAction action)
{
    juce::String error;
    switch (action)
    {
        case MxPresetMenuAction::save:
            finishAction (manager.saveCurrentPreset (error), error, false);
            break;
        case MxPresetMenuAction::saveAs:
            requestPresetName ("Save Preset As",
                               manager.getCurrentPresetName() + " User",
                [this] (const juce::String& name)
                {
                    juce::String saveError;
                    finishAction (manager.saveAs (name, saveError), saveError, false);
                });
            break;
        case MxPresetMenuAction::rename:
            requestPresetName ("Rename Preset", manager.getCurrentPresetName(),
                [this] (const juce::String& name)
                {
                    juce::String renameError;
                    finishAction (
                        manager.renameCurrentPreset (name, renameError),
                        renameError, false);
                });
            break;
        case MxPresetMenuAction::deletePreset:
            confirmDelete();
            break;
        case MxPresetMenuAction::resetToInit:
            finishAction (manager.loadPreset (0, error), error, true);
            break;
    }
}

void MxPresetController::finishAction (bool succeeded, const juce::String& error,
                                       bool presetWasLoaded)
{
    if (! succeeded)
        showError (error);
    else if (presetWasLoaded && onPresetLoaded)
        onPresetLoaded();
    refresh();
}

void MxPresetController::requestPresetName (
    const juce::String& title, const juce::String& initialName,
    std::function<void (const juce::String&)> completion)
{
    auto* alert = new juce::AlertWindow (
        title, "Enter a preset name.", juce::AlertWindow::QuestionIcon);
    alert->addTextEditor ("presetName", initialName, "Name");
    alert->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    alert->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    alert->setSize (360, 150);
    juce::Component::SafePointer<juce::AlertWindow> safeAlert (alert);
    juce::Component::SafePointer<juce::Component> safeShell (&shell);
    alert->enterModalState (true,
        juce::ModalCallbackFunction::create (
            [safeAlert, safeShell, completion = std::move (completion)] (int result) mutable
            {
                if (result != 1 || safeAlert == nullptr || safeShell == nullptr)
                    return;
                completion (safeAlert->getTextEditorContents ("presetName"));
            }),
        true);
}

void MxPresetController::confirmDelete()
{
    const auto options = juce::MessageBoxOptions()
        .withIconType (juce::MessageBoxIconType::WarningIcon)
        .withTitle ("Delete Preset")
        .withMessage ("Delete \"" + manager.getCurrentPresetName() + "\"?")
        .withButton ("Delete")
        .withButton ("Cancel")
        .withAssociatedComponent (&shell);
    juce::Component::SafePointer<juce::Component> safeShell (&shell);
    auto* managerPointer = &manager;
    auto* shellPointer = &shell;
    juce::AlertWindow::showAsync (options,
        [safeShell, managerPointer, shellPointer, this] (int result)
        {
            if (result != 1 || safeShell == nullptr)
                return;
            juce::String error;
            finishAction (managerPointer->deleteCurrentPreset (error), error, true);
            (void) shellPointer;
        });
}

void MxPresetController::showError (const juce::String& message)
{
    juce::AlertWindow::showMessageBoxAsync (
        juce::AlertWindow::WarningIcon, "Preset", message, "OK", &shell);
}
}
