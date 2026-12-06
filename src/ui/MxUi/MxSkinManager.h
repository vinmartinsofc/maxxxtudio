#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mx
{
class MxSkinManager final : public juce::ChangeBroadcaster
{
public:
    static MxSkinManager& getInstance();

    void notifyThemeChanged();

private:
    MxSkinManager() = default;

    void broadcastSkinChanged();
};
}
