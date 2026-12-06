#include "MxSkinManager.h"

#include "MxAssets.h"

namespace mx
{
MxSkinManager& MxSkinManager::getInstance()
{
    static MxSkinManager manager;
    return manager;
}

void MxSkinManager::notifyThemeChanged()
{
    MxAssets::clearCache();
    broadcastSkinChanged();
}

void MxSkinManager::broadcastSkinChanged()
{
    auto* messageManager = juce::MessageManager::getInstanceWithoutCreating();
    if (messageManager != nullptr && messageManager->isThisTheMessageThread())
        sendSynchronousChangeMessage();
    else
        sendChangeMessage();
}
}
