#include "MxLookAndFeel.h"

#include "MxSkinManager.h"

namespace mx
{
MxLookAndFeel::MxLookAndFeel()
{
    MxSkinManager::getInstance().addChangeListener (this);
}

MxLookAndFeel::~MxLookAndFeel()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxLookAndFeel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    skinChanged();
}
}
