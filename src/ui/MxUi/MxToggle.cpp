#include "MxToggle.h"

#include "Fonts.h"
#include "MxSkinManager.h"

namespace mx
{
MxToggle::MxToggle (juce::AudioProcessorValueTreeState& state,
                    const juce::String& parameterId, const juce::String& toggleLabel)
    : label (toggleLabel),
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

MxToggle::~MxToggle()
{
    MxSkinManager::getInstance().removeChangeListener (this);
    button.setLookAndFeel (nullptr);
}

void MxToggle::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildGlowCache();
    repaint();
}

void MxToggle::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxToggle::setTooltip (const juce::String& tooltip)
{
    button.setTooltip (tooltip);
}

void MxToggle::paint (juce::Graphics& g)
{
    const auto centreY = static_cast<float> (getHeight()) * 0.5f;
    g.setFont (Fonts::label (12.0f));
    const auto textWidth = juce::GlyphArrangement::getStringWidthInt (
        g.getCurrentFont(), label);
    const auto pairWidth = 17 + textWidth;
    const auto pairX = juce::jmax (0, (getWidth() - pairWidth) / 2);
    const auto ledX = static_cast<float> (pairX);

    const auto ledBounds = juce::Rectangle<float> (ledX, centreY - 5.0f, 10.0f, 10.0f);
    if (button.getToggleState() && glowCache.isValid())
        g.drawImageAt (glowCache, pairX - 9, juce::roundToInt (centreY - 14.0f));

    if (button.getToggleState())
    {
        g.setGradientFill (juce::ColourGradient (skin.accentStart, ledBounds.getX(),
                                                 ledBounds.getY(), skin.accentEnd,
                                                 ledBounds.getRight(),
                                                 ledBounds.getBottom(), false));
    }
    else
    {
        g.setColour (skin.trackDim);
    }
    g.fillEllipse (ledBounds);
    g.setColour (skin.rimDark);
    g.drawEllipse (ledBounds, 1.0f);

    g.setColour (skin.textPrimary);
    g.drawText (label, pairX + 17, 0, juce::jmax (0, getWidth() - pairX - 17), getHeight(),
                juce::Justification::centredLeft, true);
}

void MxToggle::resized()
{
    button.setBounds (getLocalBounds());
    rebuildGlowCache();
}

void MxToggle::rebuildGlowCache()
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
