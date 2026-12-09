#include "MxButton.h"

#include "Fonts.h"
#include "MxLayoutTokens.h"
#include "MxMetalPlate.h"
#include "MxSkinManager.h"
#include "MxTheme.h"
#include <array>

namespace mx
{
namespace
{
void drawPillSlice (juce::Graphics& g, const juce::Image& image,
                    juce::Rectangle<float> bounds)
{
    constexpr int sourceCapWidth = 107;
    const auto destinationCapWidth = juce::jmin (
        bounds.getHeight() * 0.5f, bounds.getWidth() * 0.25f);
    const std::array<int, 4> sourceX {
        0, sourceCapWidth, image.getWidth() - sourceCapWidth, image.getWidth()
    };
    const std::array<int, 4> destinationX {
        juce::roundToInt (bounds.getX()),
        juce::roundToInt (bounds.getX() + destinationCapWidth),
        juce::roundToInt (bounds.getRight() - destinationCapWidth),
        juce::roundToInt (bounds.getRight())
    };

    for (int column = 0; column < 3; ++column)
    {
        const auto width = destinationX[static_cast<std::size_t> (column + 1)]
                         - destinationX[static_cast<std::size_t> (column)];
        if (width <= 0)
            continue;

        g.drawImage (
            image,
            destinationX[static_cast<std::size_t> (column)],
            juce::roundToInt (bounds.getY()),
            width, juce::roundToInt (bounds.getHeight()),
            sourceX[static_cast<std::size_t> (column)],
            0,
            sourceX[static_cast<std::size_t> (column + 1)]
                - sourceX[static_cast<std::size_t> (column)],
            image.getHeight());
    }
}
}

MxButton::MxButton (const juce::String& text)
    : juce::TextButton (text),
      skin (MxSkin::current())
{
    lookAndFeel.setSkin (skin);
    lookAndFeel.setFaceImage (&faceCache);
    lookAndFeel.setIndicatorGlowImage (&indicatorGlowCache);
    setLookAndFeel (&lookAndFeel);
    rebuildFaceCache();
    rebuildIndicatorGlowCache();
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
    rebuildFaceCache();
    rebuildIndicatorGlowCache();
    repaint();
}

void MxButton::setActionStyle (bool shouldUseActionStyle)
{
    lookAndFeel.setActionStyle (shouldUseActionStyle);
    repaint();
}

void MxButton::setLavaModePillStyle (bool shouldUseLavaModePillStyle)
{
    lookAndFeel.setLavaModePillStyle (shouldUseLavaModePillStyle);
    repaint();
}

void MxButton::setPluginStandardStyle (bool shouldUsePluginStandardStyle)
{
    lookAndFeel.setPluginStandardStyle (shouldUsePluginStandardStyle);
    repaint();
}

void MxButton::setIndicatorVisible (bool shouldShowIndicator)
{
    lookAndFeel.setIndicatorVisible (shouldShowIndicator);
    repaint();
}

void MxButton::setIndicatorTone (IndicatorTone tone)
{
    indicatorTone = tone;
    lookAndFeel.setIndicatorTone (tone);
    rebuildIndicatorGlowCache();
    repaint();
}

void MxButton::setRectangularStyle (bool shouldBeRectangular)
{
    lookAndFeel.setRectangularStyle (shouldBeRectangular);
    repaint();
}

void MxButton::resized()
{
    rebuildFaceCache();
    rebuildIndicatorGlowCache();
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

void MxButton::ButtonLookAndFeel::setFaceImage (const juce::Image* image)
{
    faceImage = image;
}

void MxButton::ButtonLookAndFeel::setActionStyle (bool shouldUseActionStyle)
{
    actionStyle = shouldUseActionStyle;
}

void MxButton::ButtonLookAndFeel::setLavaModePillStyle (
    bool shouldUseLavaModePillStyle)
{
    lavaModePillStyle = shouldUseLavaModePillStyle;
}

void MxButton::ButtonLookAndFeel::setPluginStandardStyle (bool shouldUsePluginStandardStyle)
{
    pluginStandardStyle = shouldUsePluginStandardStyle;
}

void MxButton::ButtonLookAndFeel::setIndicatorVisible (bool shouldShowIndicator)
{
    indicatorVisible = shouldShowIndicator;
}

void MxButton::ButtonLookAndFeel::setIndicatorTone (IndicatorTone tone)
{
    indicatorTone = tone;
}

void MxButton::ButtonLookAndFeel::setRectangularStyle (bool shouldBeRectangular)
{
    rectangularStyle = shouldBeRectangular;
}

void MxButton::ButtonLookAndFeel::setIndicatorGlowImage (const juce::Image* image)
{
    indicatorGlowImage = image;
}

void MxButton::ButtonLookAndFeel::drawButtonBackground (
    juce::Graphics& g, juce::Button& button, const juce::Colour&,
    bool isMouseOverButton, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    const auto isSelected = button.getClickingTogglesState() && button.getToggleState();
    const auto isActive = isSelected || isButtonDown;
    if (skin.isSilver)
    {
        const auto cornerRadius = juce::jmin (6.0f, bounds.getHeight() * 0.25f);
        const auto base = isActive
            ? indicatorTone == IndicatorTone::warning ? skin.accentWarning
              : indicatorTone == IndicatorTone::clip ? skin.accentClip
                                                     : skin.accentActive
            : skin.pillInactiveBg;
        g.setColour (skin.grooveDark.withAlpha (0.50f));
        g.fillRoundedRectangle (bounds.translated (0.0f, 1.0f), cornerRadius);
        g.setGradientFill (juce::ColourGradient (
            isMouseOverButton ? base.brighter (0.12f) : base.brighter (0.08f),
            bounds.getCentreX(), bounds.getY(),
            base.darker (0.10f), bounds.getCentreX(), bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, cornerRadius);
        g.setColour (skin.grooveLight.withAlpha (0.9f));
        g.drawLine (bounds.getX() + cornerRadius, bounds.getY() + 0.5f,
                    bounds.getRight() - cornerRadius, bounds.getY() + 0.5f, 1.0f);
        g.setColour (skin.grooveDark.withAlpha (0.78f));
        g.drawLine (bounds.getX() + cornerRadius, bounds.getBottom() - 0.5f,
                    bounds.getRight() - cornerRadius, bounds.getBottom() - 0.5f, 1.0f);
        g.setColour (skin.pillInactiveBorder);
        g.drawRoundedRectangle (bounds.reduced (0.5f), cornerRadius, 1.0f);

        if (indicatorVisible)
        {
            constexpr float indicatorSize = 7.0f;
            const juce::Rectangle<float> led (
                bounds.getRight() - 15.0f, bounds.getCentreY() - indicatorSize * 0.5f,
                indicatorSize, indicatorSize);
            const auto ledOn = isSelected || isButtonDown;
            g.setColour (skin.grooveDark);
            g.fillEllipse (led.expanded (1.0f));
            if (ledOn && indicatorGlowImage != nullptr && indicatorGlowImage->isValid())
                g.drawImage (*indicatorGlowImage, led.expanded (5.0f));
            g.setColour (ledOn
                ? (indicatorTone == IndicatorTone::warning ? skin.accentWarning
                   : indicatorTone == IndicatorTone::clip ? skin.accentClip
                                                         : skin.accentActive)
                : skin.grooveDark.brighter (0.20f));
            g.fillEllipse (led.reduced (1.0f));
            g.setColour (skin.grooveLight.withAlpha (0.7f));
            g.drawEllipse (led, 0.7f);
        }
        return;
    }

    if (lavaModePillStyle)
    {
        const auto cornerRadius = bounds.getHeight() * 0.5f;
        const auto fill = isActive ? skin.lavaTrackToken : skin.pillInactiveBg;
        const auto& pillImage = isActive ? skin.lavaModePillActiveImage
                                         : skin.lavaModePillInactiveImage;
        if (skin.isLava && pillImage.isValid())
        {
            drawNineSliceImage (
                g, pillImage, bounds, 112.0f, 32.0f,
                { 10.0f, 16.0f, 10.0f, 16.0f });
        }
        else
        {
            if (isActive)
            {
                g.setColour (skin.lavaOrangeToken.withAlpha (0.12f));
                g.drawRoundedRectangle (bounds.expanded (2.0f), cornerRadius + 2.0f, 4.0f);
            }
            g.setColour (isMouseOverButton && ! isActive
                             ? skin.bgSurfaceHover : fill);
            g.fillRoundedRectangle (bounds, cornerRadius);
            g.setColour (isActive ? skin.lavaOrangeToken.withAlpha (0.90f)
                                  : skin.pillInactiveBorder);
            g.drawRoundedRectangle (bounds.reduced (0.5f),
                                    juce::jmax (0.0f, cornerRadius - 0.5f),
                                    isActive ? 1.5f : 1.0f);
        }
        return;
    }

    if (skin.isLava && pluginStandardStyle
        && skin.lavaPushButtonNormalImage.isValid())
    {
        const auto& image = ! button.isEnabled()
            ? skin.lavaPushButtonDisabledImage
            : isActive ? skin.lavaPushButtonActiveImage
            : isMouseOverButton ? skin.lavaPushButtonHoverImage
                                : skin.lavaPushButtonNormalImage;
        drawNineSliceImage (g, image, bounds, 56.0f, 22.0f,
                            { 6.0f, 7.0f, 6.0f, 7.0f });

        if (indicatorVisible)
        {
            constexpr float indicatorSize = 6.0f;
            const juce::Rectangle<float> led (
                bounds.getRight() - 16.0f, bounds.getCentreY() - indicatorSize * 0.5f,
                indicatorSize, indicatorSize);
            const auto ledOn = isSelected || isButtonDown;
            const auto ledColour = indicatorTone == IndicatorTone::warning ? skin.accentWarning
                                 : indicatorTone == IndicatorTone::clip ? skin.accentClip
                                                                         : skin.accentActive;
            if (ledOn && indicatorGlowImage != nullptr && indicatorGlowImage->isValid())
                g.drawImage (*indicatorGlowImage, led.expanded (6.0f));
            g.setColour (ledOn ? ledColour : skin.pillInactiveBorder);
            g.fillEllipse (led.reduced (ledOn ? 0.0f : 1.0f));
            g.setColour (skin.rimDark);
            g.drawEllipse (led, 0.75f);
        }

        if (button.hasKeyboardFocus (true))
        {
            g.setColour (skin.accent.withAlpha (0.20f));
            g.drawRoundedRectangle (bounds.expanded (1.5f), 5.5f, 3.0f);
            g.setColour (skin.accent);
            g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
        }
        return;
    }

    const auto fill = isMouseOverButton || isButtonDown
        ? skin.bgSurfaceHover
        : isSelected ? skin.pillActiveBg : skin.pillInactiveBg;
    const auto border = isActive ? skin.pillActiveBorder : skin.pillInactiveBorder;
    const auto cornerRadius = rectangularStyle
        ? static_cast<float> (MxLayoutTokens::gap / 2)
        : bounds.getHeight() * 0.5f;

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, cornerRadius);
    g.setColour (border);
    g.drawRoundedRectangle (bounds.reduced (0.5f),
                            juce::jmax (0.0f, cornerRadius - 0.5f),
                            actionStyle ? 1.5f : 1.0f);

    if (indicatorVisible)
    {
        constexpr float indicatorSize = 6.0f;
        const juce::Rectangle<float> led (
            bounds.getRight() - 16.0f, bounds.getCentreY() - indicatorSize * 0.5f,
            indicatorSize, indicatorSize);
        const auto ledOn = isSelected || isButtonDown;
        const auto ledColour = indicatorTone == IndicatorTone::warning ? skin.accentWarning
                             : indicatorTone == IndicatorTone::clip ? skin.accentClip
                                                                     : skin.accentActive;
        if (ledOn && indicatorGlowImage != nullptr && indicatorGlowImage->isValid())
            g.drawImage (*indicatorGlowImage, led.expanded (6.0f));
        g.setColour (ledOn ? ledColour : skin.pillInactiveBorder);
        g.fillEllipse (led.reduced (ledOn ? 0.0f : 1.0f));
        g.setColour (skin.rimDark);
        g.drawEllipse (led, 0.75f);
    }
    else if (isMouseOverButton || isButtonDown)
    {
        const juce::Rectangle<float> led (8.0f, bounds.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setColour (skin.accent);
        g.fillEllipse (led.reduced (1.0f));
    }

    if (! skin.isSilver && button.hasKeyboardFocus (true))
    {
        g.setColour (skin.accent.withAlpha (0.20f));
        g.drawRoundedRectangle (bounds.expanded (1.5f), cornerRadius + 1.5f, 3.0f);
        g.setColour (skin.accent);
        g.drawRoundedRectangle (bounds, cornerRadius, 1.0f);
    }
}

void MxButton::ButtonLookAndFeel::drawButtonText (
    juce::Graphics& g, juce::TextButton& button, bool, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().reduced (skin.isSilver ? 4 : 8, 0);
    if (indicatorVisible)
        bounds.removeFromRight (16);
    const auto isActive = button.getClickingTogglesState()
        ? button.getToggleState() : isButtonDown;
    if (skin.isSilver)
    {
        drawEmbossedLabel (g, button.getButtonText().toUpperCase(),
                           bounds.toFloat(),
                           juce::Font (Fonts::label (
                               pluginStandardStyle ? MxLayoutTokens::labelFontSize : 12.0f)),
                           isActive ? juce::Colours::white : skin.inactiveButtonText(),
                           skin.grooveLight, juce::Justification::centred, 0.0f);
        return;
    }
    g.setColour (isActive ? skin.pillActiveFg : skin.pillInactiveFg);
    g.setFont (Fonts::label (pluginStandardStyle
                                 ? MxLayoutTokens::labelFontSize : 12.0f));
    g.drawFittedText (button.getButtonText(), bounds, juce::Justification::centred, 1);
}

void MxButton::rebuildFaceCache()
{
    const auto bounds = getLocalBounds().toFloat();
    if (bounds.isEmpty() || skin.buttonFaceImage.isNull())
    {
        faceCache = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto pixelWidth = juce::jmax (1, juce::roundToInt (bounds.getWidth() * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (bounds.getHeight() * scale));
    faceCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);

    juce::Graphics g (faceCache);
    g.addTransform (juce::AffineTransform::scale (scale));
    drawPillSlice (g, skin.buttonFaceImage, bounds.reduced (1.0f));
}

void MxButton::rebuildIndicatorGlowCache()
{
    constexpr float size = 18.0f;
    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto pixelSize = juce::jmax (1, juce::roundToInt (size * scale));
    indicatorGlowCache = juce::Image (juce::Image::ARGB, pixelSize, pixelSize, true);

    juce::Graphics g (indicatorGlowCache);
    g.addTransform (juce::AffineTransform::scale (scale));
    juce::Path led;
    led.addEllipse (6.0f, 6.0f, 6.0f, 6.0f);
    juce::DropShadow (getIndicatorColour().withAlpha (0.46f), 5, { 0, 0 })
        .drawForPath (g, led);
}

juce::Colour MxButton::getIndicatorColour() const noexcept
{
    switch (indicatorTone)
    {
        case IndicatorTone::warning: return skin.accentWarning;
        case IndicatorTone::clip: return skin.accentClip;
        case IndicatorTone::active: return skin.isSilver ? skin.accentActive : skin.accent;
    }
    return skin.accentActive;
}

}
