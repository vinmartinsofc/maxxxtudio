#include "MxPanel.h"

#include "Fonts.h"
#include "MxSkinManager.h"
#include <algorithm>

namespace mx
{
MxPanel::MxPanel (juce::String panelTitle, juce::String panelSubtitle)
    : title (std::move (panelTitle)),
      subtitle (std::move (panelSubtitle)),
      skin (MxSkin::current())
{
    MxSkinManager::getInstance().addChangeListener (this);
}

MxPanel::~MxPanel()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxPanel::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildBackground();
    repaint();
}

void MxPanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxPanel::addAndMakeVisible (juce::Component& child)
{
    juce::Component::addAndMakeVisible (child);

    const auto alreadyAdded = std::any_of (contentChildren.begin(), contentChildren.end(),
        [&child] (const auto& existing) { return existing.getComponent() == &child; });
    if (! alreadyAdded)
        contentChildren.emplace_back (&child);

    layoutChildren();
}

juce::Rectangle<int> MxPanel::getContentBounds() const noexcept
{
    auto content = getLocalBounds().reduced (12);
    if (title.isNotEmpty())
        content.removeFromTop (subtitle.isNotEmpty() ? 40 : 24);
    return content;
}

void MxPanel::paint (juce::Graphics& g)
{
    if (backgroundCache.isValid())
        g.drawImage (backgroundCache, getLocalBounds().toFloat());
    else
        drawBackground (g, getLocalBounds().toFloat());

    if (title.isEmpty())
        return;

    auto header = getLocalBounds().reduced (12, 8);
    g.setColour (skin.textPrimary);
    g.setFont (Fonts::heading (13.0f));
    g.drawText (title, header.removeFromTop (18), juce::Justification::centredLeft, true);

    if (subtitle.isNotEmpty())
    {
        g.setColour (skin.textSecondary);
        g.setFont (Fonts::label (10.0f));
        g.drawText (subtitle, header.removeFromTop (15), juce::Justification::centredLeft, true);
    }
}

void MxPanel::resized()
{
    rebuildBackground();
    layoutChildren();
}

void MxPanel::drawBackground (juce::Graphics& g, juce::Rectangle<float> bounds) const
{
    if (bounds.isEmpty())
        return;

    constexpr float cornerRadius = 8.0f;
    juce::Path surface;
    surface.addRoundedRectangle (bounds.reduced (0.5f), cornerRadius);

    if (skin.panelTexture.isValid())
    {
        juce::Graphics::ScopedSaveState saveState (g);
        g.reduceClipRegion (surface);
        g.setTiledImageFill (skin.panelTexture, 0, 0, skin.textureOpacity);
        g.fillRect (bounds);

        g.setColour (skin.panelTint);
        g.fillPath (surface);
        g.setGradientFill (juce::ColourGradient (
            skin.panelGradientTop, bounds.getCentreX(), bounds.getY(),
            skin.panelGradientBottom, bounds.getCentreX(), bounds.getBottom(),
            false));
        g.fillPath (surface);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (skin.panelTop, bounds.getX(), bounds.getY(),
                                                 skin.panelBottom, bounds.getX(),
                                                 bounds.getBottom(), false));
        g.fillPath (surface);
    }

    juce::Path innerShadowShape;
    innerShadowShape.addRoundedRectangle (bounds.reduced (3.0f), cornerRadius - 3.0f);
    juce::Path innerShadowStroke;
    juce::PathStrokeType (6.0f).createStrokedPath (innerShadowStroke, innerShadowShape);
    {
        juce::Graphics::ScopedSaveState saveState (g);
        g.reduceClipRegion (surface);
        juce::DropShadow (skin.shadowColour.withAlpha (0.28f), 5, { 0, 0 })
            .drawForPath (g, innerShadowStroke);
    }

    g.setColour (skin.panelBorder);
    g.strokePath (surface, juce::PathStrokeType (1.0f));
    g.setColour (skin.panelBorder.brighter (0.3f));
    g.drawLine (bounds.getX() + cornerRadius, bounds.getY() + 0.5f,
                bounds.getRight() - cornerRadius, bounds.getY() + 0.5f, 1.0f);
    g.setColour (skin.panelBorder.darker (0.3f));
    g.drawLine (bounds.getX() + cornerRadius, bounds.getBottom() - 0.5f,
                bounds.getRight() - cornerRadius, bounds.getBottom() - 0.5f, 1.0f);
}

void MxPanel::rebuildBackground()
{
    const auto bounds = getLocalBounds();
    if (bounds.isEmpty())
    {
        backgroundCache = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto pixelWidth = juce::jmax (1, juce::roundToInt (bounds.getWidth() * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (bounds.getHeight() * scale));
    backgroundCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
    juce::Graphics g (backgroundCache);
    g.addTransform (juce::AffineTransform::scale (scale));
    drawBackground (g, bounds.toFloat());
}

void MxPanel::layoutChildren()
{
    juce::FlexBox flex;
    flex.flexDirection = juce::FlexBox::Direction::row;
    flex.flexWrap = juce::FlexBox::Wrap::wrap;
    flex.justifyContent = juce::FlexBox::JustifyContent::flexStart;
    flex.alignContent = juce::FlexBox::AlignContent::stretch;
    flex.alignItems = juce::FlexBox::AlignItems::stretch;

    for (auto child = contentChildren.begin(); child != contentChildren.end();)
    {
        auto* component = child->getComponent();
        if (component == nullptr || component->getParentComponent() != this)
        {
            child = contentChildren.erase (child);
            continue;
        }

        flex.items.add (juce::FlexItem (*component)
                           .withFlex (1.0f, 1.0f, 80.0f)
                           .withMargin (4.0f));
        ++child;
    }

    flex.performLayout (getContentBounds().toFloat());
}
}
