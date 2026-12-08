#include "MxCheckBox.h"

#include "Fonts.h"
#include "MxSkinManager.h"
#include "MxTheme.h"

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
    constexpr int boxSize = 14;
    constexpr int labelGap = 6;
    const auto pairWidth = boxSize + labelGap + textWidth;
    const auto pairX = juce::jmax (0, (getWidth() - pairWidth) / 2);
    const juce::Rectangle<float> boxBounds (
        static_cast<float> (pairX), centreY - boxSize * 0.5f,
        static_cast<float> (boxSize), static_cast<float> (boxSize));
    const auto isOn = button.getToggleState();

    if (isOn && glowCache.isValid())
        g.drawImageAt (glowCache, pairX - 7, juce::roundToInt (centreY - 14.0f));

    const auto fill = isOn ? (skin.isSilver ? skin.accentActive : skin.accent)
        : button.isMouseOverOrDragging() || button.isDown()
            ? skin.bgSurfaceHover : skin.pillInactiveBg;
    g.setColour (fill);
    g.fillRoundedRectangle (boxBounds, 2.0f);

    g.setColour (isOn ? skin.pillActiveBorder : skin.pillInactiveBorder);
    g.drawRoundedRectangle (boxBounds.reduced (0.5f), 2.0f, 1.0f);

    if (isOn)
    {
        juce::Path tick;
        tick.startNewSubPath (boxBounds.getX() + 3.2f, boxBounds.getCentreY());
        tick.lineTo (boxBounds.getX() + 5.8f, boxBounds.getCentreY() + 2.7f);
        tick.lineTo (boxBounds.getRight() - 2.8f, boxBounds.getY() + 3.2f);
        g.setColour (skin.isSilver ? juce::Colours::white : skin.pillActiveBg);
        g.strokePath (tick, juce::PathStrokeType (
            1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    if (! skin.isSilver && button.hasKeyboardFocus (true))
    {
        g.setColour (skin.accent.withAlpha (0.22f));
        g.drawRoundedRectangle (boxBounds.expanded (3.0f), 4.0f, 3.0f);
        g.setColour (skin.accent);
        g.drawRoundedRectangle (boxBounds.expanded (1.0f), 3.0f, 1.0f);
    }

    const juce::Rectangle<float> labelBounds (
        static_cast<float> (pairX + boxSize + labelGap), 0.0f,
        static_cast<float> (juce::jmax (0, getWidth() - pairX - boxSize - labelGap)),
        static_cast<float> (getHeight()));
    if (skin.isSilver)
        drawEmbossedLabel (g, label.toUpperCase(), labelBounds,
                           juce::Font (Fonts::label (12.0f)),
                           skin.labelText, skin.grooveLight,
                           juce::Justification::centredLeft, 0.07f);
    else
    {
        g.setColour (skin.textSecondary);
        g.drawText (label, labelBounds.toNearestInt(),
                    juce::Justification::centredLeft, true);
    }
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
    juce::Path box;
    box.addRoundedRectangle (7.0f, 7.0f, 14.0f, 14.0f, 2.0f);
    juce::DropShadow ((skin.isSilver ? skin.accentActive : skin.accentGlow)
                          .withAlpha (0.25f), 5, { 0, 0 })
        .drawForPath (g, box);
}
}
