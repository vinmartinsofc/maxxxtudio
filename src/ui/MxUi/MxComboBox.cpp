#include "MxComboBox.h"

#include "Fonts.h"
#include "MxSkinManager.h"

namespace mx
{
MxComboBox::MxComboBox (const juce::String& componentName)
    : skin (MxSkin::current())
{
    setName (componentName);
    comboBox.setName (componentName);
    comboBox.setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (comboBox);
    setSkin (skin);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxComboBox::~MxComboBox()
{
    MxSkinManager::getInstance().removeChangeListener (this);
    comboBox.setLookAndFeel (nullptr);
}

void MxComboBox::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    lookAndFeel.setSkin (skin);
    comboBox.setColour (juce::ComboBox::backgroundColourId, skin.panelBottom);
    comboBox.setColour (juce::ComboBox::textColourId, skin.textPrimary);
    comboBox.setColour (juce::ComboBox::outlineColourId, skin.panelBorder);
    comboBox.setColour (juce::ComboBox::arrowColourId, skin.indicatorColour);
    comboBox.repaint();
    repaint();
}

void MxComboBox::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxComboBox::addItem (const juce::String& text, int itemId)
{
    comboBox.addItem (text, itemId);
}

void MxComboBox::addItemList (const juce::StringArray& items, int firstItemId)
{
    comboBox.addItemList (items, firstItemId);
}

void MxComboBox::addSeparator()
{
    comboBox.addSeparator();
}

void MxComboBox::clear()
{
    comboBox.clear();
}

void MxComboBox::setSelectedId (int itemId, juce::NotificationType notification)
{
    comboBox.setSelectedId (itemId, notification);
}

int MxComboBox::getSelectedId() const
{
    return comboBox.getSelectedId();
}

void MxComboBox::attachTo (juce::AudioProcessorValueTreeState& state,
                           const juce::String& parameterId)
{
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        state, parameterId, comboBox);
}

void MxComboBox::resized()
{
    const auto boxHeight = juce::jmin (32, getHeight());
    comboBox.setBounds (0, (getHeight() - boxHeight) / 2, getWidth(), boxHeight);
}

juce::Font MxComboBox::ComboBoxLookAndFeel::getPopupMenuFont()
{
    return juce::Font (Fonts::label (12.0f));
}

juce::Font MxComboBox::ComboBoxLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (Fonts::label (12.0f));
}

void MxComboBox::ComboBoxLookAndFeel::setSkin (const MxSkin& skin)
{
    setColour (juce::PopupMenu::backgroundColourId, skin.panelBottom);
    setColour (juce::PopupMenu::textColourId, skin.textPrimary);
    setColour (juce::PopupMenu::highlightedBackgroundColourId,
               skin.accentStart.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId,
               skin.textPrimary);
}

void MxComboBox::ComboBoxLookAndFeel::skinChanged()
{
    setSkin (MxSkin::current());
}
}
