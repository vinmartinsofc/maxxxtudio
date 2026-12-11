#include "MxToggle.h"

#include "Fonts.h"
#include "MxLayoutTokens.h"
#include "MxSkinManager.h"
#include "MxTheme.h"

namespace mx
{
MxToggle::MxToggle (juce::AudioProcessorValueTreeState& state,
                    const juce::String& parameterId, const juce::String& toggleLabel)
    : label (toggleLabel),
      skin (MxSkin::current())
{
    initialise (parameterId);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, parameterId, button);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxToggle::MxToggle (const juce::String& toggleLabel)
    : label (toggleLabel),
      skin (MxSkin::current())
{
    initialise (toggleLabel);
    MxSkinManager::getInstance().addChangeListener (this);
}

void MxToggle::initialise (const juce::String& toggleName)
{
    setName (toggleName);
    button.setName (toggleName);
    button.setButtonText ({});
    button.setLookAndFeel (&lookAndFeel);
    button.setClickingTogglesState (true);
    button.addListener (this);
    button.addMouseListener (this, false);
    addAndMakeVisible (button);
}

MxToggle::~MxToggle()
{
    MxSkinManager::getInstance().removeChangeListener (this);
    button.removeListener (this);
    button.removeMouseListener (this);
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

void MxToggle::buttonClicked (juce::Button*)
{
    if (onStateChange)
        onStateChange (button.getToggleState());
    repaint();
}

void MxToggle::buttonStateChanged (juce::Button*)
{
    repaint();
}

void MxToggle::mouseDoubleClick (const juce::MouseEvent&)
{
    if (onDoubleClick)
        onDoubleClick();
}

void MxToggle::setTooltip (const juce::String& tooltip)
{
    button.setTooltip (tooltip);
}

void MxToggle::setToggleState (bool shouldBeOn, juce::NotificationType notification)
{
    button.setToggleState (shouldBeOn, notification);
}

bool MxToggle::getToggleState() const noexcept
{
    return button.getToggleState();
}

void MxToggle::setToggleEnabled (bool shouldBeEnabled)
{
    setEnabled (shouldBeEnabled);
    button.setEnabled (shouldBeEnabled);
}

void MxToggle::setPairLeftAligned (bool shouldAlignLeft)
{
    if (pairLeftAligned == shouldAlignLeft)
        return;

    pairLeftAligned = shouldAlignLeft;
    rebuildGlowCache();
    repaint();
}

void MxToggle::paint (juce::Graphics& g)
{
    const auto centreY = static_cast<float> (getHeight()) * 0.5f;
    const auto labelFont = Fonts::label (MxLayoutTokens::labelFontSize);
    g.setFont (labelFont);
    constexpr int labelGap = 8;
    const auto isOn = button.getToggleState();
    const auto trackBounds = getTrackBounds();
    const auto pairX = juce::roundToInt (trackBounds.getX());
    const auto isHovering = button.isMouseOverOrDragging() || button.isDown();
    const auto& packImage = isOn ? skin.lavaToggleOnImage : skin.lavaToggleOffImage;
    const auto usesPackImage = skin.isLava && packImage.isValid();

    if (isOn && glowCache.isValid() && ! usesPackImage)
        g.drawImage (glowCache, glowBounds);

    if (usesPackImage)
    {
        g.drawImage (packImage, trackBounds);
    }
    else
    {
        if (skin.isSilver)
        {
            const auto trackFill = isOn ? skin.accentActive : skin.grooveDark;
            g.setGradientFill (juce::ColourGradient (
                isHovering ? trackFill.brighter (0.12f) : trackFill.brighter (0.05f),
                trackBounds.getCentreX(), trackBounds.getY(),
                trackFill.darker (0.18f), trackBounds.getCentreX(),
                trackBounds.getBottom(), false));
            g.fillRoundedRectangle (trackBounds, trackBounds.getHeight() * 0.5f);
        }
        else
        {
            if (isOn)
            {
                g.setGradientFill (juce::ColourGradient (
                    skin.accentGradientStart, trackBounds.getX(), trackBounds.getY(),
                    skin.accentGradientEnd, trackBounds.getRight(),
                    trackBounds.getBottom(), false));
                g.fillRoundedRectangle (trackBounds, trackBounds.getHeight() * 0.5f);
            }
            else
            {
                g.setColour (isHovering ? skin.bgSurfaceHover : skin.pillInactiveBg);
                g.fillRoundedRectangle (trackBounds, trackBounds.getHeight() * 0.5f);
            }
        }
        if (isOn && skin.isLava)
        {
            const auto coreBounds = trackBounds.reduced (3.0f);
            g.setGradientFill (juce::ColourGradient (
                skin.lavaOrangeToken, coreBounds.getX(), coreBounds.getY(),
                skin.lavaAmberToken, coreBounds.getRight(), coreBounds.getBottom(), false));
            g.fillRoundedRectangle (coreBounds, coreBounds.getHeight() * 0.5f);
        }
        g.setColour (skin.isSilver
                         ? (isOn ? skin.accentActive.darker (0.20f) : skin.grooveDark)
                         : skin.isLava && isOn ? skin.lavaEmberToken
                         : isOn ? skin.accent : skin.pillInactiveBorder);
        g.drawRoundedRectangle (trackBounds.reduced (0.5f),
                                trackBounds.getHeight() * 0.5f - 0.5f, 1.0f);

        const auto thumbSize = trackBounds.getHeight() - 4.0f;
        const auto thumbX = isOn
            ? trackBounds.getRight() - thumbSize - 2.0f
            : trackBounds.getX() + 2.0f;
        const juce::Rectangle<float> thumbBounds (
            thumbX, centreY - thumbSize * 0.5f, thumbSize, thumbSize);
        g.setGradientFill (juce::ColourGradient (
            skin.isSilver
                ? (isOn ? skin.valueFieldBorderLight : skin.valueFieldBackground)
                : isOn ? skin.pillActiveFg : skin.pillInactiveFg,
            thumbBounds.getCentreX(), thumbBounds.getY(),
            skin.isSilver ? skin.grooveDark : skin.pillInactiveBorder,
            thumbBounds.getCentreX(), thumbBounds.getBottom(), false));
        g.fillEllipse (thumbBounds);
        g.setColour (isOn ? skin.pillActiveBorder : skin.pillInactiveBorder);
        g.drawEllipse (thumbBounds, 1.0f);
        g.setColour (skin.textSecondary.withAlpha (0.55f));
        g.drawLine (thumbBounds.getX() + 2.0f, thumbBounds.getY() + 1.0f,
                    thumbBounds.getRight() - 2.0f, thumbBounds.getY() + 1.0f, 1.0f);
    }

    if (! skin.isSilver && button.hasKeyboardFocus (true))
    {
        g.setColour (skin.accent.withAlpha (0.22f));
        g.drawRoundedRectangle (trackBounds.expanded (2.0f),
                                trackBounds.getHeight() * 0.5f + 2.0f, 3.0f);
        g.setColour (skin.accent);
        g.drawRoundedRectangle (trackBounds.expanded (1.0f),
                                trackBounds.getHeight() * 0.5f + 1.0f, 1.0f);
    }

    const juce::Rectangle<float> labelBounds (
        static_cast<float> (pairX + juce::roundToInt (trackBounds.getWidth()) + labelGap),
        0.0f,
        static_cast<float> (juce::jmax (0, getWidth() - pairX
                              - juce::roundToInt (trackBounds.getWidth()) - labelGap)),
        static_cast<float> (getHeight()));
    if (skin.isSilver)
        drawEmbossedLabel (g, label.toUpperCase(), labelBounds, labelFont,
                           skin.labelText, skin.grooveLight,
                           juce::Justification::centredLeft, 0.07f);
    else
    {
        g.setColour (isOn ? skin.pillActiveFg : skin.pillInactiveFg);
        g.drawText (label, labelBounds.toNearestInt(),
                    juce::Justification::centredLeft, true);
    }
}

void MxToggle::resized()
{
    button.setBounds (getLocalBounds());
    rebuildGlowCache();
}

juce::Rectangle<float> MxToggle::getTrackBounds() const
{
    const auto textWidth = juce::GlyphArrangement::getStringWidthInt (
        Fonts::label (MxLayoutTokens::labelFontSize), label);
    const auto switchWidth = skin.isLava ? 38 : 30;
    constexpr int labelGap = 8;
    const auto pairWidth = switchWidth + labelGap + textWidth;
    constexpr int pairLeftInset = 3;
    const auto pairX = pairLeftAligned ? pairLeftInset
                                       : juce::jmax (0, (getWidth() - pairWidth) / 2);
    const auto switchHeight = skin.isLava ? 22.0f : 16.0f;
    const auto centreY = static_cast<float> (getHeight()) * 0.5f;
    return { static_cast<float> (pairX), centreY - switchHeight * 0.5f,
             static_cast<float> (switchWidth), switchHeight };
}

void MxToggle::rebuildGlowCache()
{
    if (skin.isLava && skin.lavaToggleOnImage.isValid())
    {
        glowCache = {};
        glowBounds = {};
        return;
    }

    const auto trackBounds = getTrackBounds();
    if (trackBounds.isEmpty())
    {
        glowCache = {};
        glowBounds = {};
        return;
    }

    constexpr float padding = 8.0f;
    glowBounds = trackBounds.expanded (padding);
    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto pixelWidth = juce::jmax (1, juce::roundToInt (glowBounds.getWidth() * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (glowBounds.getHeight() * scale));
    glowCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);

    juce::Graphics g (glowCache);
    g.addTransform (juce::AffineTransform::scale (scale));
    juce::Path track;
    track.addRoundedRectangle (
        trackBounds.translated (-glowBounds.getX(), -glowBounds.getY()),
        trackBounds.getHeight() * 0.5f);
    juce::DropShadow ((skin.isSilver ? skin.accentActive : skin.accentGlow)
                          .withAlpha (0.35f), 6, { 0, 0 })
        .drawForPath (g, track);
}
}
