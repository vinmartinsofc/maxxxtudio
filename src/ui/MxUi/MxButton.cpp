#include "MxButton.h"

#include "Fonts.h"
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
    setLookAndFeel (&lookAndFeel);
    rebuildFaceCache();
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
    repaint();
}

void MxButton::setActionStyle (bool shouldUseActionStyle)
{
    lookAndFeel.setActionStyle (shouldUseActionStyle);
    repaint();
}

void MxButton::resized()
{
    rebuildFaceCache();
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

void MxButton::ButtonLookAndFeel::drawButtonBackground (
    juce::Graphics& g, juce::Button& button, const juce::Colour&,
    bool isMouseOverButton, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    if (faceImage != nullptr && faceImage->isValid())
    {
        g.drawImage (*faceImage, bounds);
        if (isButtonDown)
            g.setColour (juce::Colours::black.withAlpha (0.15f));
        else if (isMouseOverButton)
            g.setColour (juce::Colours::white.withAlpha (0.08f));
        if (isButtonDown || isMouseOverButton)
            g.fillRoundedRectangle (bounds, bounds.getHeight() * 0.5f);
        if (actionStyle)
        {
            g.setGradientFill (juce::ColourGradient (
                skin.actionBorderTop, bounds.getCentreX(), bounds.getY(),
                skin.actionBorderBottom, bounds.getCentreX(), bounds.getBottom(), false));
            g.drawRoundedRectangle (bounds.reduced (0.75f),
                                    bounds.getHeight() * 0.5f - 0.75f, 1.5f);
        }
        else
        {
            g.setColour (skin.rimDark);
            g.drawRoundedRectangle (bounds.reduced (0.5f),
                                    bounds.getHeight() * 0.5f - 0.5f, 1.0f);
        }
    }
    else
    {
        auto top = skin.panelTop;
        auto bottom = skin.panelBottom;
        if (isButtonDown)
        {
            top = top.darker (0.15f);
            bottom = bottom.darker (0.15f);
        }
        else if (isMouseOverButton)
        {
            top = top.brighter (0.08f);
            bottom = bottom.brighter (0.08f);
        }

        g.setGradientFill (juce::ColourGradient (top, bounds.getX(), bounds.getY(),
                                                 bottom, bounds.getX(), bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, bounds.getHeight() * 0.5f);
        g.setColour (skin.rimDark);
        g.drawRoundedRectangle (bounds, bounds.getHeight() * 0.5f, 1.0f);
        g.setColour (skin.rimLight);
        g.drawLine (bounds.getX() + 6.0f, bounds.getY() + 1.0f,
                    bounds.getRight() - 6.0f, bounds.getY() + 1.0f, 1.0f);
        g.setColour (skin.rimDark.darker (0.2f));
        g.drawLine (bounds.getX() + 6.0f, bounds.getBottom() - 1.0f,
                    bounds.getRight() - 6.0f, bounds.getBottom() - 1.0f, 1.0f);
    }

    if (isMouseOverButton || isButtonDown)
    {
        const juce::Rectangle<float> led (8.0f, bounds.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setColour (skin.accentStart);
        g.fillEllipse (led.reduced (1.0f));
    }
}

void MxButton::ButtonLookAndFeel::drawButtonText (
    juce::Graphics& g, juce::TextButton& button, bool isMouseOverButton, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().reduced (8, 0);
    g.setColour (skin.textPrimary.withAlpha (
        isButtonDown ? 0.85f : (isMouseOverButton ? 1.0f : 0.9f)));
    g.setFont (Fonts::label (12.0f));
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

}
