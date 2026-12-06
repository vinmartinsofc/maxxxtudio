#include "MxButton.h"

#include "Fonts.h"
#include "MxSkinManager.h"

namespace mx
{
MxButton::MxButton (const juce::String& text)
    : juce::TextButton (text),
      skin (MxSkin::current())
{
    lookAndFeel.setSkin (skin);
    setLookAndFeel (&lookAndFeel);
    rebuildGlowCache();
    MxSkinManager::getInstance().addChangeListener (this);
}

MxButton::~MxButton()
{
    MxSkinManager::getInstance().removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void MxButton::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    lookAndFeel.setSkin (skin);
    rebuildGlowCache();
    repaint();
}

void MxButton::paint (juce::Graphics& g)
{
    juce::TextButton::paint (g);
    if (glowCache.isValid() && (isMouseOver() || isDown() || getToggleState()))
        g.drawImageAt (glowCache, 0, juce::jmax (0, (getHeight() - 28) / 2));
}

void MxButton::resized()
{
    rebuildGlowCache();
}

void MxButton::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxButton::ButtonLookAndFeel::skinChanged()
{
    setSkin (MxSkin::current());
}

void MxButton::ButtonLookAndFeel::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
}

void MxButton::ButtonLookAndFeel::drawButtonBackground (
    juce::Graphics& g, juce::Button& button, const juce::Colour&,
    bool isMouseOverButton, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    auto top = skin.panelTop;
    auto bottom = skin.panelBottom;
    if (isButtonDown)
    {
        top = top.darker (0.12f);
        bottom = bottom.darker (0.12f);
    }
    else if (isMouseOverButton)
    {
        top = top.brighter (0.08f);
        bottom = bottom.brighter (0.08f);
    }

    g.setGradientFill (juce::ColourGradient (top, bounds.getX(), bounds.getY(),
                                             bottom, bounds.getX(), bounds.getBottom(), false));
    g.fillRoundedRectangle (bounds, 5.0f);
    g.setColour (skin.rimDark);
    g.drawRoundedRectangle (bounds, 5.0f, 1.0f);
    g.setColour (skin.rimLight);
    g.drawLine (bounds.getX() + 6.0f, bounds.getY() + 1.0f,
                bounds.getRight() - 6.0f, bounds.getY() + 1.0f, 1.0f);
    g.setColour (skin.rimDark.darker (0.2f));
    g.drawLine (bounds.getX() + 6.0f, bounds.getBottom() - 1.0f,
                bounds.getRight() - 6.0f, bounds.getBottom() - 1.0f, 1.0f);

    const juce::Rectangle<float> led (8.0f, bounds.getCentreY() - 3.0f, 6.0f, 6.0f);
    g.setGradientFill (juce::ColourGradient (skin.accentEnd, led.getCentre(),
                                             skin.accentStart.withAlpha (0.7f),
                                             led.getCentre() + juce::Point<float> (0.0f, 3.0f),
                                             true));
    g.fillEllipse (led);
}

void MxButton::ButtonLookAndFeel::drawButtonText (
    juce::Graphics& g, juce::TextButton& button, bool isMouseOverButton, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().reduced (8, 0);
    bounds.removeFromLeft (16);
    g.setColour (skin.textPrimary.withAlpha (
        isButtonDown ? 0.85f : (isMouseOverButton ? 1.0f : 0.9f)));
    g.setFont (Fonts::label (12.0f));
    g.drawFittedText (button.getButtonText(), bounds, juce::Justification::centred, 1);
}

void MxButton::rebuildGlowCache()
{
    constexpr int cacheSize = 28;
    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto pixelSize = juce::jmax (1, juce::roundToInt (cacheSize * scale));
    glowCache = juce::Image (juce::Image::ARGB, pixelSize, pixelSize, true);

    juce::Graphics g (glowCache);
    g.addTransform (juce::AffineTransform::scale (scale));
    juce::Path led;
    led.addEllipse (8.0f, 11.0f, 6.0f, 6.0f);
    juce::DropShadow (skin.accentGlow, 7, { 0, 0 }).drawForPath (g, led);
}
}
