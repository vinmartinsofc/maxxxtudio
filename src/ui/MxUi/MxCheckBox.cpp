#include "MxCheckBox.h"

#include "Fonts.h"
#include "MxSkinManager.h"

namespace mx
{
MxCheckBox::MxCheckBox (juce::AudioProcessorValueTreeState& state,
                        const juce::String& parameterId, const juce::String& checkboxLabel)
    : label (checkboxLabel),
      skin (MxSkin::current())
{
    button.setName (parameterId);
    button.setButtonText ({});
    button.setLookAndFeel (&lookAndFeel);
    button.setClickingTogglesState (true);
    button.onClick = [this] { repaint(); };
    addAndMakeVisible (button);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, parameterId, button);
    rebuildGlowCache();
    MxSkinManager::getInstance().addChangeListener (this);
}

MxCheckBox::~MxCheckBox()
{
    MxSkinManager::getInstance().removeChangeListener (this);
    button.setLookAndFeel (nullptr);
}

void MxCheckBox::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildGlowCache();
    repaint();
}

void MxCheckBox::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxCheckBox::setTooltip (const juce::String& tooltip)
{
    button.setTooltip (tooltip);
}

void MxCheckBox::paint (juce::Graphics& g)
{
    const auto centreY = static_cast<float> (getHeight()) * 0.5f;
    g.setFont (Fonts::label (12.0f));
    const auto textWidth = juce::GlyphArrangement::getStringWidthInt (
        g.getCurrentFont(), label);
    const auto pairWidth = 17 + textWidth;
    const auto pairX = juce::jmax (0, (getWidth() - pairWidth) / 2);
    const auto ledBounds = juce::Rectangle<float> (
        static_cast<float> (pairX), centreY - 5.0f, 10.0f, 10.0f);
    const auto isOn = button.getToggleState();

    if (isOn && glowCache.isValid())
        g.drawImageAt (glowCache, pairX - 9, juce::roundToInt (centreY - 14.0f));

    const auto& ledImage = isOn ? skin.ledOnImage : skin.ledOffImage;
    if (ledImage.isValid())
    {
        juce::Graphics::ScopedSaveState saveState (g);
        juce::Path ledClip;
        ledClip.addEllipse (ledBounds);
        g.reduceClipRegion (ledClip);
        g.drawImage (ledImage, ledBounds);
    }
    else
    {
        g.setColour (isOn ? skin.accentStart : skin.accentStart.darker (0.65f));
        g.fillEllipse (ledBounds);
    }

    g.setColour (skin.rimDark);
    g.drawEllipse (ledBounds, 1.0f);
    g.setColour (skin.textPrimary);
    g.drawText (label, pairX + 17, 0,
                juce::jmax (0, getWidth() - pairX - 17), getHeight(),
                juce::Justification::centredLeft, true);
}

void MxCheckBox::resized()
{
    button.setBounds (getLocalBounds());
    rebuildGlowCache();
}

void MxCheckBox::rebuildGlowCache()
{
    constexpr int cacheSize = 28;
    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto pixelSize = juce::jmax (1, juce::roundToInt (cacheSize * scale));
    glowCache = juce::Image (juce::Image::ARGB, pixelSize, pixelSize, true);

    juce::Graphics g (glowCache);
    g.addTransform (juce::AffineTransform::scale (scale));
    juce::Path led;
    led.addEllipse (9.0f, 9.0f, 10.0f, 10.0f);
    juce::DropShadow (skin.accentGlow, 7, { 0, 0 }).drawForPath (g, led);
}
}
