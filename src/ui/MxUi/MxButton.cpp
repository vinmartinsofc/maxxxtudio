#include "MxButton.h"

#include "Fonts.h"
#include "MxLayoutTokens.h"
#include "MxSkinManager.h"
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

void MxButton::ButtonLookAndFeel::setPluginStandardStyle (bool shouldUsePluginStandardStyle)
{
    pluginStandardStyle = shouldUsePluginStandardStyle;
}

void MxButton::ButtonLookAndFeel::setIndicatorVisible (bool shouldShowIndicator)
{
    indicatorVisible = shouldShowIndicator;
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
    const auto fill = isMouseOverButton || isButtonDown
        ? skin.bgSurfaceHover
        : isSelected ? skin.pillActiveBg : skin.pillInactiveBg;
    const auto border = isActive ? skin.pillActiveBorder : skin.pillInactiveBorder;

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, bounds.getHeight() * 0.5f);
    g.setColour (border);
    g.drawRoundedRectangle (bounds.reduced (0.5f),
                            bounds.getHeight() * 0.5f - 0.5f,
                            actionStyle ? 1.5f : 1.0f);

    if (indicatorVisible)
    {
        constexpr float indicatorSize = 6.0f;
        const juce::Rectangle<float> led (
            bounds.getRight() - 16.0f, bounds.getCentreY() - indicatorSize * 0.5f,
            indicatorSize, indicatorSize);
        if (indicatorGlowImage != nullptr && indicatorGlowImage->isValid())
            g.drawImage (*indicatorGlowImage, led.expanded (6.0f));
        g.setColour (skin.accentStart);
        g.fillEllipse (led);
        g.setColour (skin.rimDark);
        g.drawEllipse (led, 0.75f);
    }
    else if (isMouseOverButton || isButtonDown)
    {
        const juce::Rectangle<float> led (8.0f, bounds.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setColour (skin.accentStart);
        g.fillEllipse (led.reduced (1.0f));
    }
}

void MxButton::ButtonLookAndFeel::drawButtonText (
    juce::Graphics& g, juce::TextButton& button, bool, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().reduced (8, 0);
    if (indicatorVisible)
        bounds.removeFromRight (16);
    const auto isActive = button.getClickingTogglesState()
        ? button.getToggleState() : isButtonDown;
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
    juce::DropShadow (skin.accentGlow, 6, { 0, 0 }).drawForPath (g, led);
}

}
