#pragma once

#include "MxPluginShell.h"
#include "MxPresetManager.h"
#include <functional>

namespace mx
{
class MxPresetController final
{
public:
    MxPresetController (MxPluginShell&, MxPresetManager&);
    void refresh();

    std::function<void()> onPresetLoaded;

private:
    void handleMenuAction (MxPresetMenuAction);
    void finishAction (bool succeeded, const juce::String& error,
                       bool presetWasLoaded);
    void requestPresetName (const juce::String& title,
                            const juce::String& initialName,
                            std::function<void (const juce::String&)>);
    void confirmDelete();
    void showError (const juce::String&);

    MxPluginShell& shell;
    MxPresetManager& manager;
};
}
