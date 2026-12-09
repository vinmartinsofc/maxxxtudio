#include "MxValueField.h"

#include "Fonts.h"
#include "MxLayoutTokens.h"
#include "MxSkinManager.h"
#include "MxTheme.h"

namespace mx
{
MxValueField::MxValueField (const juce::String& text)
    : juce::Label ({}, text),
      skin (MxSkin::current())
{
    setEditable (false, false, false);
    setJustificationType (juce::Justification::centred);
    setFont (Fonts::mono (11.0f));
    setBorderSize (juce::BorderSize<int> (1));
    updateColours();
    MxSkinManager::getInstance().addChangeListener (this);
}

MxValueField::~MxValueField()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxValueField::paint (juce::Graphics& g)
{
    auto fieldBounds = getLocalBounds().toFloat();
    fieldBounds = fieldBounds.withSizeKeepingCentre (
        fieldBounds.getWidth(), juce::jmin (22.0f, fieldBounds.getHeight()));

    if (! transparentBackground)
    {
        g.setColour (skin.valueFieldBackground);
        g.fillRoundedRectangle (fieldBounds, 3.0f);

        g.setColour (skin.valueFieldBorderDark);
        g.drawLine (fieldBounds.getX() + 3.0f, fieldBounds.getY() + 0.5f,
                    fieldBounds.getRight() - 3.0f, fieldBounds.getY() + 0.5f, 1.0f);
        g.drawLine (fieldBounds.getX() + 0.5f, fieldBounds.getY() + 3.0f,
                    fieldBounds.getX() + 0.5f, fieldBounds.getBottom() - 3.0f, 1.0f);

        g.setColour (skin.valueFieldBorderLight);
        g.drawLine (fieldBounds.getX() + 3.0f, fieldBounds.getBottom() - 0.5f,
                    fieldBounds.getRight() - 3.0f, fieldBounds.getBottom() - 0.5f, 1.0f);
        g.drawLine (fieldBounds.getRight() - 0.5f, fieldBounds.getY() + 3.0f,
                    fieldBounds.getRight() - 0.5f, fieldBounds.getBottom() - 3.0f, 1.0f);
        if (skin.isSilver)
        {
            g.setColour (skin.grooveDark.withAlpha (0.22f));
            g.drawLine (fieldBounds.getX() + 3.0f, fieldBounds.getY() + 1.5f,
                        fieldBounds.getRight() - 3.0f, fieldBounds.getY() + 1.5f, 1.0f);
            g.drawLine (fieldBounds.getX() + 1.5f, fieldBounds.getY() + 3.0f,
                        fieldBounds.getX() + 1.5f, fieldBounds.getBottom() - 3.0f, 1.0f);
        }
    }

    if (! (hideTextWhileEditing && isBeingEdited()))
    {
        g.setColour (findColour (juce::Label::textColourId));
        g.setFont (getFont());
        g.drawText (getText(), fieldBounds, getJustificationType(), true);
    }
}

void MxValueField::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    updateColours();
}

void MxValueField::setTransparentBackground (bool transparent)
{
    transparentBackground = transparent;
    if (transparent)
        accentBackground = false;
    updateColours();
}

void MxValueField::setAccentBackground (bool accent)
{
    accentBackground = accent;
    if (accent)
        transparentBackground = false;
    updateColours();
}

void MxValueField::setTextRole (TextRole role)
{
    textRole = role;
    if (role == TextRole::Value)
        setFont (Fonts::mono (MxLayoutTokens::valueFontSize));
    updateColours();
}

void MxValueField::setHideTextWhileEditing (bool shouldHide)
{
    hideTextWhileEditing = shouldHide;
    repaint();
}

void MxValueField::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxValueField::updateColours()
{
    const auto background = transparentBackground
        ? juce::Colours::transparentBlack
        : accentBackground ? skin.accentStart : skin.pillInactiveBg;
    setColour (juce::Label::backgroundColourId, background);
    setColour (juce::Label::outlineColourId,
        transparentBackground || accentBackground
            ? juce::Colours::transparentBlack : skin.panelBorder);
    const auto textColour = textRole == TextRole::Primary
        ? skin.textPrimary
        : textRole == TextRole::Secondary
            ? skin.textSecondary
            : skin.textPrimary;
    setColour (juce::Label::textColourId, textColour);
    repaint();
}
}
