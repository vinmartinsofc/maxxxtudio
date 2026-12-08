#include "MxPanel.h"

#include "Fonts.h"
#include "MxMetalPlate.h"
#include "MxSkinManager.h"
#include "MxTheme.h"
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
    rebuildBackground (true);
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
    rebuildBackground();

    if (backgroundCache.isValid())
        g.drawImage (backgroundCache, getLocalBounds().toFloat());
    else
    {
        const auto origin = getTextureOriginInRoot();
        drawBackground (g, getLocalBounds().toFloat(), { -origin.x, -origin.y });
    }

    if (title.isEmpty())
        return;

    auto header = getLocalBounds().reduced (12, 8);
    const auto titleBounds = header.removeFromTop (18).toFloat();
    if (skin.isSilver)
        drawEmbossedLabel (g, title.toUpperCase(), titleBounds,
                           juce::Font (Fonts::heading (13.0f)),
                           skin.labelText, skin.grooveLight,
                           juce::Justification::centredLeft, 0.11f);
    else
    {
        g.setColour (skin.textPrimary);
        g.setFont (Fonts::heading (13.0f));
        g.drawText (title, titleBounds.toNearestInt(),
                    juce::Justification::centredLeft, true);
    }

    if (subtitle.isNotEmpty())
    {
        const auto subtitleBounds = header.removeFromTop (15).toFloat();
        if (skin.isSilver)
            drawEmbossedLabel (g, subtitle.toUpperCase(), subtitleBounds,
                               juce::Font (Fonts::label (10.0f)),
                               skin.textSecondary, skin.grooveLight,
                               juce::Justification::centredLeft, 0.07f);
        else
        {
            g.setColour (skin.textSecondary);
            g.setFont (Fonts::label (10.0f));
            g.drawText (subtitle, subtitleBounds.toNearestInt(),
                        juce::Justification::centredLeft, true);
        }
    }
}

void MxPanel::resized()
{
    rebuildBackground();
    layoutChildren();
}

void MxPanel::moved()
{
    if (rebuildBackground())
        repaint();
}

void MxPanel::parentHierarchyChanged()
{
    if (rebuildBackground())
        repaint();
}

void MxPanel::drawBackground (juce::Graphics& g, juce::Rectangle<float> bounds,
                              juce::Point<int> textureAnchor) const
{
    drawMetalPlate (g, bounds, skin, skin.sectionTexture, textureAnchor,
                    skin.isSilver, false);
}

juce::Point<int> MxPanel::getTextureOriginInRoot() const
{
    const auto* root = getTopLevelComponent();
    return root->getLocalPoint (this, juce::Point<int>());
}

bool MxPanel::rebuildBackground (bool force)
{
    const auto bounds = getLocalBounds();
    if (bounds.isEmpty())
    {
        const auto cacheWasValid = backgroundCache.isValid() || backgroundCacheKeyValid;
        backgroundCache = {};
        backgroundCacheKeyValid = false;
        return cacheWasValid;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto textureOrigin = getTextureOriginInRoot();
    if (! force && backgroundCache.isValid() && backgroundCacheKeyValid
        && cachedWidth == bounds.getWidth()
        && cachedHeight == bounds.getHeight()
        && cachedScaleFactor == scale
        && cachedTextureOrigin.x == textureOrigin.x
        && cachedTextureOrigin.y == textureOrigin.y)
        return false;

    const auto pixelWidth = juce::jmax (1, juce::roundToInt (bounds.getWidth() * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (bounds.getHeight() * scale));
    backgroundCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
    juce::Graphics g (backgroundCache);
    g.addTransform (juce::AffineTransform::scale (scale));
    drawBackground (g, bounds.toFloat(), { -textureOrigin.x, -textureOrigin.y });
    cachedTextureOrigin = textureOrigin;
    cachedWidth = bounds.getWidth();
    cachedHeight = bounds.getHeight();
    cachedScaleFactor = scale;
    backgroundCacheKeyValid = true;
    return true;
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

MxInsetSection::MxInsetSection()
    : skin (MxSkin::current())
{
    setInterceptsMouseClicks (false, false);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxInsetSection::~MxInsetSection()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxInsetSection::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    repaint();
}

void MxInsetSection::setGrooveVisible (bool shouldBeVisible)
{
    if (grooveVisible == shouldBeVisible)
        return;

    grooveVisible = shouldBeVisible;
    repaint();
}

void MxInsetSection::paint (juce::Graphics& graphics)
{
    if (! grooveVisible || getWidth() < 4 || getHeight() < 4)
        return;

    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    graphics.setColour (skin.grooveDark);
    graphics.drawRect (bounds, 1.0f);
    graphics.setColour (skin.grooveLight);
    graphics.drawRect (bounds.reduced (1.0f), 1.0f);
}

void MxInsetSection::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}
}
