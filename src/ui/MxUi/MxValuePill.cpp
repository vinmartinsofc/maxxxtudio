#include "MxValuePill.h"

#include "Fonts.h"
#include "MxLayoutTokens.h"
#include "MxSkinManager.h"
#include <cmath>
#include <utility>

namespace mx
{
MxValuePill::MxValuePill (Unit valueUnit, double initialValue)
    : unit (valueUnit),
      value (initialValue),
      skin (MxSkin::current())
{
    setSize (preferredWidth (72.0f * MxSkin::lavaKnobCapDiameterRatio),
             preferredHeight (72.0f * MxSkin::lavaKnobCapDiameterRatio));
    MxSkinManager::getInstance().addChangeListener (this);
}

MxValuePill::~MxValuePill()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxValuePill::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    repaint();
}

void MxValuePill::setValue (double newValue)
{
    if (value == newValue)
        return;

    value = newValue;
    repaint();
}

void MxValuePill::setTextOverride (std::function<juce::String(double)> formatter)
{
    textOverride = std::move (formatter);
    repaint();
}

juce::String MxValuePill::getFormattedText() const
{
    return textOverride ? textOverride (value) : formatValue (value, unit);
}

juce::String MxValuePill::formatValue (double number, Unit valueUnit)
{
    switch (valueUnit)
    {
        case Unit::percent:
            return juce::String (juce::roundToInt (number)) + " %";
        case Unit::number:
            return juce::String (number, 2);
        case Unit::decibels:
            return juce::String (number, 1) + " dB";
        case Unit::milliseconds:
            return juce::String (number, 1) + " ms";
        case Unit::hertz:
            if (std::abs (number) >= 1000.0)
                return juce::String (number / 1000.0, 1) + " kHz";
            if (std::abs (number) < 1.0)
            {
                const auto oneDecimal = std::abs (number * 10.0 - std::round (number * 10.0))
                                      < 0.005;
                return juce::String (number, oneDecimal ? 1 : 2) + " Hz";
            }
            if (std::abs (number) < 10.0 && std::abs (number - std::round (number)) > 0.005)
                return juce::String (number, 1) + " Hz";
            return juce::String (juce::roundToInt (number)) + " Hz";
    }

    return {};
}

int MxValuePill::preferredWidth (float capDiameter) noexcept
{
    return juce::jmax (60, juce::roundToInt (capDiameter * 0.55f));
}

int MxValuePill::preferredWidth (float capDiameter, const juce::String& text)
{
    const auto textWidth = juce::GlyphArrangement::getStringWidthInt (
        juce::Font (Fonts::mono (MxLayoutTokens::valueFontSize)), text);
    return juce::jmax (preferredWidth (capDiameter),
                       textWidth + MxLayoutTokens::valuePillTextPadding);
}

int MxValuePill::preferredHeight (float capDiameter) noexcept
{
    return juce::jmax (18, juce::roundToInt (capDiameter * 0.18f));
}

void MxValuePill::paint (juce::Graphics& graphics)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    if (bounds.isEmpty())
        return;

    const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    graphics.setColour (skin.valueFieldBackground.darker (skin.isLava ? 0.16f : 0.0f));
    graphics.fillRoundedRectangle (bounds, radius);
    if (skin.isLava)
    {
        juce::Graphics::ScopedSaveState saveState (graphics);
        juce::Path capsule;
        capsule.addRoundedRectangle (bounds, radius);
        graphics.reduceClipRegion (capsule);
        juce::ColourGradient insetShadow (
            juce::Colours::transparentBlack, bounds.getX(), bounds.getY(),
            skin.valueFieldBorderDark.withAlpha (0.24f),
            bounds.getX(), bounds.getBottom(), false);
        graphics.setGradientFill (insetShadow);
        graphics.fillRect (bounds);
    }
    graphics.setColour (skin.valueFieldBorderDark);
    graphics.drawRoundedRectangle (bounds, radius, 1.0f);

    const auto inset = bounds.reduced (1.0f);
    if (! skin.isLava)
    {
        graphics.setColour (skin.valueFieldBorderLight.withAlpha (0.42f));
        graphics.drawLine (inset.getX() + radius * 0.45f, inset.getY() + 0.5f,
                           inset.getRight() - radius * 0.45f, inset.getY() + 0.5f,
                           1.0f);
    }

    graphics.setColour (skin.textPrimary);
    graphics.setFont (Fonts::mono (MxLayoutTokens::valueFontSize));
    graphics.drawText (getFormattedText(), inset.toNearestInt(),
                       juce::Justification::centred, true);
}

void MxValuePill::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (preferredWidth (72.0f), preferredHeight (72.0f),
                              getDesktopScaleFactor()));
}
}
