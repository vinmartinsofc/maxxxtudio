#include "MxComboBox.h"

#include "Fonts.h"
#include "MxLayoutTokens.h"
#include "MxMetalPlate.h"
#include "MxSkinManager.h"

namespace mx
{
MxComboBox::MxComboBox (const juce::String& componentName)
    : skin (MxSkin::current())
{
    setName (componentName);
    comboBox.setName (componentName);
    comboBox.setLookAndFeel (&lookAndFeel);
    comboBox.addMouseListener (this, false);
    addAndMakeVisible (comboBox);
    setSkin (skin);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxComboBox::~MxComboBox()
{
    MxSkinManager::getInstance().removeChangeListener (this);
    comboBox.removeMouseListener (this);
    comboBox.setLookAndFeel (nullptr);
}

void MxComboBox::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    lookAndFeel.setSkin (skin);
    comboBox.setColour (juce::ComboBox::backgroundColourId, skin.pillInactiveBg);
    comboBox.setColour (juce::ComboBox::textColourId, skin.textPrimary);
    comboBox.setColour (juce::ComboBox::outlineColourId, skin.pillInactiveBorder);
    comboBox.setColour (juce::ComboBox::arrowColourId, skin.textSecondary);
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

void MxComboBox::mouseDoubleClick (const juce::MouseEvent&)
{
    if (onDoubleClick)
        onDoubleClick();
}

juce::Font MxComboBox::ComboBoxLookAndFeel::getPopupMenuFont()
{
    return juce::Font (Fonts::body (12.0f));
}

juce::Font MxComboBox::ComboBoxLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (Fonts::label (MxLayoutTokens::labelFontSize));
}

void MxComboBox::ComboBoxLookAndFeel::drawComboBox (
    juce::Graphics& g, int width, int height, bool isButtonDown,
    int buttonX, int buttonY, int buttonWidth, int buttonHeight, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float> (
        0.5f, 0.5f, static_cast<float> (width) - 1.0f,
        static_cast<float> (height) - 1.0f);
    const auto isHovering = box.isMouseOverOrDragging();
    if (skin.isLava
        && (isHovering ? skin.lavaDropdownHoverImage
                       : skin.lavaDropdownNormalImage).isValid())
    {
        const auto& image = isHovering ? skin.lavaDropdownHoverImage
                                       : skin.lavaDropdownNormalImage;
        drawNineSliceImage (g, image, bounds, 164.0f, 30.0f,
                            { 6.0f, 8.0f, 6.0f, 8.0f });
    }
    else if (skin.isSilver)
    {
        const auto fill = isButtonDown || isHovering
            ? skin.valueFieldBackground : skin.pillInactiveBg;
        g.setColour (skin.grooveDark.withAlpha (0.32f));
        g.fillRoundedRectangle (bounds.translated (0.0f, 1.0f), 4.0f);
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 4.0f);
        g.setColour (skin.grooveLight);
        g.drawLine (bounds.getX() + 4.0f, bounds.getY() + 0.5f,
                    bounds.getRight() - 4.0f, bounds.getY() + 0.5f, 1.0f);
        g.setColour (skin.grooveDark.withAlpha (0.7f));
        g.drawLine (bounds.getX() + 4.0f, bounds.getBottom() - 0.5f,
                    bounds.getRight() - 4.0f, bounds.getBottom() - 0.5f, 1.0f);
        g.setColour (skin.pillInactiveBorder);
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }
    else
    {
        g.setColour (isButtonDown || isHovering ? skin.bgSurfaceHover : skin.pillInactiveBg);
        g.fillRoundedRectangle (bounds, 4.0f);
        g.setColour (skin.pillInactiveBorder);
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }
    if (! skin.isSilver && box.hasKeyboardFocus (true))
    {
        g.setColour (skin.accent.withAlpha (0.20f));
        g.drawRoundedRectangle (bounds.expanded (1.5f), 5.5f, 3.0f);
        g.setColour (skin.accent);
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }

    const auto centreX = static_cast<float> (buttonX) + buttonWidth * 0.5f;
    const auto centreY = static_cast<float> (buttonY) + buttonHeight * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath (centreX - 4.0f, centreY - 2.0f);
    chevron.lineTo (centreX, centreY + 2.0f);
    chevron.lineTo (centreX + 4.0f, centreY - 2.0f);
    g.setColour (skin.isSilver ? skin.labelText : skin.textSecondary);
    g.strokePath (chevron, juce::PathStrokeType (
        1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void MxComboBox::ComboBoxLookAndFeel::setSkin (const MxSkin& newSkin)
{
    skin = newSkin;
    setColour (juce::PopupMenu::backgroundColourId, skin.panelBottom);
    setColour (juce::PopupMenu::textColourId, skin.textPrimary);
    setColour (juce::PopupMenu::highlightedBackgroundColourId,
               skin.isSilver ? skin.bgSurfaceHover
               : skin.isLava ? skin.accent.withAlpha (0.18f)
                             : skin.accent.withAlpha (0.34f));
    setColour (juce::PopupMenu::highlightedTextColourId,
               skin.pillActiveFg);
}

void MxComboBox::ComboBoxLookAndFeel::skinChanged()
{
    setSkin (MxSkin::current());
}
}
