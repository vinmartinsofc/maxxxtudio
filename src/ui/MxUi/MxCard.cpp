#include "MxCard.h"

#include "Fonts.h"
#include "MxMetalPlate.h"
#include "MxSkinManager.h"

namespace mx
{
MxCard::MxCard (juce::String cardTitle, juce::String cardSubtitle)
    : title (std::move (cardTitle)),
      subtitle (std::move (cardSubtitle)),
      skin (MxSkin::current())
{
    MxSkinManager::getInstance().addChangeListener (this);
}

MxCard::~MxCard()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxCard::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildBackground (true);
    repaint();
}

void MxCard::setIconComponent (juce::Component* newIcon)
{
    if (icon == newIcon)
        return;

    if (icon != nullptr)
        removeChildComponent (icon);

    icon = newIcon;
    if (icon != nullptr)
        addAndMakeVisible (icon);
    layoutIcon();
}

juce::Rectangle<int> MxCard::getContentBounds() const noexcept
{
    return getLocalBounds().reduced (16).withTrimmedTop (42);
}

void MxCard::paint (juce::Graphics& graphics)
{
    rebuildBackground();
    if (backgroundCache.isValid())
        graphics.drawImage (backgroundCache, getLocalBounds().toFloat());
    else
        drawBackground (graphics, getLocalBounds().toFloat());

    auto header = getLocalBounds().toFloat().reduced (10.0f, 8.0f)
                      .removeFromTop (28.0f);
    if (skin.isLava && skin.lavaHeaderBarImage.isValid())
    {
        drawNineSliceImage (graphics, skin.lavaHeaderBarImage, header,
                            600.0f, 44.0f, { 14.0f, 14.0f, 14.0f, 14.0f });
    }
    else if (! skin.isLava)
    {
        juce::Path headerBar;
        headerBar.startNewSubPath (header.getX(), header.getY());
        headerBar.lineTo (header.getRight() - 12.0f, header.getY());
        headerBar.lineTo (header.getRight(), header.getY() + 10.0f);
        headerBar.lineTo (header.getRight(), header.getBottom());
        headerBar.lineTo (header.getX(), header.getBottom());
        headerBar.closeSubPath();
        graphics.setGradientFill (juce::ColourGradient (
            skin.headerGradientTop.withAlpha (0.72f),
            header.getX(), header.getY(),
            skin.headerGradientBottom.withAlpha (0.20f),
            header.getX(), header.getBottom(), false));
        graphics.fillPath (headerBar);
        graphics.setColour (skin.panelBorder.withAlpha (0.78f));
        graphics.strokePath (headerBar, juce::PathStrokeType (1.0f));
    }

    auto titleBounds = header.reduced (10.0f, 0.0f);
    if (icon != nullptr)
        titleBounds.setRight (titleBounds.getRight() - 28.0f);
    graphics.setColour (skin.textPrimary);
    graphics.setFont (Fonts::strong (skin.isLava ? 10.0f : 11.0f));
    graphics.drawText (title.toUpperCase(), titleBounds.toNearestInt(),
                       juce::Justification::centredLeft, true);
    if (subtitle.isNotEmpty())
    {
        graphics.setColour (skin.textSecondary);
        graphics.setFont (Fonts::label (9.0f));
        graphics.drawText (subtitle, titleBounds.toNearestInt(),
                           juce::Justification::centredRight, true);
    }

    const auto dividerY = header.getBottom() + 5.0f;
    if (skin.isLava)
    {
        graphics.setColour (skin.grooveLight.withAlpha (0.28f));
        graphics.drawLine (12.0f, dividerY,
                           static_cast<float> (getWidth()) - 12.0f, dividerY, 1.0f);
    }
    else
    {
        graphics.setColour (skin.grooveDark.withAlpha (0.9f));
        graphics.drawLine (12.0f, dividerY, static_cast<float> (getWidth()) - 12.0f,
                           dividerY, 1.0f);
        graphics.setColour (skin.grooveLight.withAlpha (0.20f));
        graphics.drawLine (12.0f, dividerY + 1.0f,
                           static_cast<float> (getWidth()) - 12.0f,
                           dividerY + 1.0f, 1.0f);
    }
}

void MxCard::resized()
{
    rebuildBackground();
    layoutIcon();
}

void MxCard::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxCard::rebuildBackground (bool force)
{
    const auto bounds = getLocalBounds();
    if (bounds.isEmpty())
    {
        backgroundCache = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    if (! force && backgroundCache.isValid()
        && cachedWidth == bounds.getWidth()
        && cachedHeight == bounds.getHeight()
        && cachedScaleFactor == scale)
        return;

    const auto pixelWidth = juce::jmax (1, juce::roundToInt (bounds.getWidth() * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (bounds.getHeight() * scale));
    backgroundCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
    juce::Graphics graphics (backgroundCache);
    graphics.addTransform (juce::AffineTransform::scale (scale));
    drawBackground (graphics, bounds.toFloat());
    cachedWidth = bounds.getWidth();
    cachedHeight = bounds.getHeight();
    cachedScaleFactor = scale;
}

void MxCard::drawBackground (juce::Graphics& graphics,
                             juce::Rectangle<float> bounds) const
{
    if (skin.isLava && skin.lavaPanelCardImage.isValid())
    {
        drawNineSliceImage (
            graphics, skin.lavaPanelCardImage, bounds.reduced (1.0f),
            240.0f, 160.0f, { 14.0f, 14.0f, 14.0f, 14.0f });
        return;
    }

    auto body = bounds.reduced (1.0f);
    juce::Path cardShape;
    cardShape.addRoundedRectangle (body, 9.0f);
    graphics.setGradientFill (juce::ColourGradient (
        skin.panelGradientTop, body.getX(), body.getY(),
        skin.panelGradientBottom, body.getX(), body.getBottom(), false));
    graphics.fillPath (cardShape);

    {
        juce::Graphics::ScopedSaveState saveState (graphics);
        graphics.reduceClipRegion (cardShape);
        graphics.setTiledImageFill (skin.sectionTexture, 0, 0,
                                    skin.isLava ? 0.24f : skin.textureOpacity);
        graphics.fillRect (body);
    }

    if (skin.isLava)
    {
        const auto highlightY = body.getY() + 0.5f;
        juce::ColourGradient highlight (
            juce::Colours::transparentBlack, body.getX(), highlightY,
            juce::Colours::transparentBlack, body.getRight(), highlightY, false);
        highlight.addColour (
            0.5, skin.plateTopHighlight.withAlpha (0.32f));
        graphics.setGradientFill (highlight);
        graphics.fillRect (body.getX(), highlightY, body.getWidth(), 1.0f);
    }
    else
    {
        graphics.setColour (skin.plateTopHighlight.withAlpha (0.82f));
        graphics.drawLine (body.getX() + 10.0f, body.getY() + 0.5f,
                           body.getRight() - 10.0f, body.getY() + 0.5f, 1.0f);
    }
    graphics.setColour (skin.panelBorder);
    graphics.drawRoundedRectangle (body, 9.0f, 1.0f);
}

void MxCard::layoutIcon()
{
    if (icon == nullptr)
        return;

    auto header = getLocalBounds().reduced (10, 8).removeFromTop (28);
    icon->setBounds (header.removeFromRight (20).withSizeKeepingCentre (16, 16));
}
}
