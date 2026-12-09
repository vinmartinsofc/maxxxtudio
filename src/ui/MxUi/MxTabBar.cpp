#include "MxTabBar.h"

#include "Fonts.h"
#include "MxLayoutTokens.h"
#include "MxMetalPlate.h"
#include "MxSkinManager.h"
#include <utility>

namespace mx
{
MxTabBar::MxTabBar()
    : skin (MxSkin::current())
{
    setInterceptsMouseClicks (true, false);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxTabBar::~MxTabBar()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxTabBar::setTabs (const juce::StringArray& newTabs)
{
    tabs = newTabs;
    selectedIndex = tabs.isEmpty() ? -1 : juce::jlimit (0, tabs.size() - 1, selectedIndex);
    if (hoveredIndex >= tabs.size())
        hoveredIndex = -1;
    repaint();
}

void MxTabBar::setSelectedIndex (int index, juce::NotificationType notification)
{
    const auto nextIndex = tabs.isEmpty() ? -1 : juce::jlimit (0, tabs.size() - 1, index);
    if (selectedIndex == nextIndex)
        return;

    selectedIndex = nextIndex;
    repaint();
    if (notification == juce::sendNotificationSync && onTabChanged)
        onTabChanged (selectedIndex);
}

void MxTabBar::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    repaint();
}

void MxTabBar::paint (juce::Graphics& graphics)
{
    if (tabs.isEmpty())
        return;

    auto area = getLocalBounds().toFloat();
    const auto buttonHeight = static_cast<float> (
        juce::jmin (getHeight(), MxLayoutTokens::tabButtonHeight));
    const auto buttonY = area.getY() + (area.getHeight() - buttonHeight) * 0.5f;
    const auto usePackAssets = skin.isLava
        && skin.lavaTabBarBackgroundImage.isValid()
        && skin.lavaTabInactiveImage.isValid()
        && skin.lavaTabActiveImage.isValid();
    if (usePackAssets)
        drawNineSliceImage (
            graphics, skin.lavaTabBarBackgroundImage,
            area.withY (buttonY).withHeight (buttonHeight),
            240.0f, 28.0f, { 6.0f, 8.0f, 6.0f, 8.0f });

    const auto tabGap = static_cast<float> (MxLayoutTokens::gap);
    const auto tabWidth = (area.getWidth() - tabGap * static_cast<float> (tabs.size() - 1))
                        / static_cast<float> (tabs.size());
    for (int index = 0; index < tabs.size(); ++index)
    {
        const auto bounds = juce::Rectangle<float> (
            area.getX() + static_cast<float> (index) * (tabWidth + tabGap),
            buttonY, tabWidth, buttonHeight);
        const auto isSelected = index == selectedIndex;
        const auto isHovered = index == hoveredIndex && ! isSelected;
        if (usePackAssets)
        {
            const auto& image = isSelected ? skin.lavaTabActiveImage
                : isHovered && skin.lavaTabHoverImage.isValid()
                    ? skin.lavaTabHoverImage : skin.lavaTabInactiveImage;
            drawNineSliceImage (
                graphics, image, bounds, 100.0f, 28.0f,
                { 6.0f, 8.0f, 6.0f, 8.0f });
        }
        else
        {
            graphics.setColour (isSelected && skin.isSilver
                                    ? skin.pillActiveBg : skin.pillInactiveBg);
            graphics.fillRoundedRectangle (bounds, 4.0f);
            graphics.setColour (isSelected && ! skin.isSilver
                                    ? skin.accent : isSelected
                                        ? skin.pillActiveBorder : skin.pillInactiveBorder);
            graphics.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);
        }
        if (isSelected && ! skin.isSilver)
        {
            if (skin.isLava)
            {
                if (usePackAssets)
                {
                    graphics.setColour (skin.lavaGlowToken.withAlpha (0.12f));
                    graphics.drawRoundedRectangle (
                        bounds.expanded (1.0f), 7.0f, 2.0f);
                    graphics.setColour (skin.lavaOrangeToken.withAlpha (0.35f));
                    graphics.drawRoundedRectangle (
                        bounds.reduced (0.5f), 6.0f, 1.0f);
                }
                else
                {
                    graphics.setColour (skin.lavaGlowToken.withAlpha (0.22f));
                    graphics.fillRoundedRectangle (
                        bounds.withY (bounds.getBottom() - 3.0f).withHeight (3.0f), 1.5f);
                    graphics.setColour (skin.lavaEmberToken);
                    graphics.fillRoundedRectangle (
                        bounds.withY (bounds.getBottom() - 2.0f).withHeight (2.0f), 1.0f);
                }
            }
            else
            {
                juce::ColourGradient indicator (
                    skin.accentGradientStart, bounds.getX(), bounds.getBottom() - 2.0f,
                    skin.accentGradientEnd, bounds.getRight(), bounds.getBottom() - 2.0f,
                    false);
                graphics.setGradientFill (indicator);
                graphics.fillRoundedRectangle (
                    bounds.withY (bounds.getBottom() - 2.0f).withHeight (2.0f), 1.0f);
            }
        }
        graphics.setColour (isSelected ? skin.pillActiveFg : skin.inactiveTabText());
        graphics.setFont (Fonts::label (MxLayoutTokens::labelFontSize));
        graphics.drawFittedText (tabs[index], bounds.toNearestInt().reduced (MxLayoutTokens::gap, 0),
                                 juce::Justification::centred, 1);
    }
}

void MxTabBar::mouseMove (const juce::MouseEvent& event)
{
    const auto buttonHeight = juce::jmin (getHeight(), MxLayoutTokens::tabButtonHeight);
    const auto buttonY = (getHeight() - buttonHeight) / 2;
    const auto tabGap = MxLayoutTokens::gap;
    const auto tabWidth = tabs.isEmpty() ? 0
        : (getWidth() - tabGap * (tabs.size() - 1)) / tabs.size();
    auto nextHoveredIndex = -1;
    if (buttonHeight > 0 && tabWidth > 0
        && event.y >= buttonY && event.y < buttonY + buttonHeight)
    {
        for (int index = 0; index < tabs.size(); ++index)
        {
            const auto start = index * (tabWidth + tabGap);
            if (event.x >= start && event.x < start + tabWidth)
            {
                nextHoveredIndex = index;
                break;
            }
        }
    }

    if (hoveredIndex != nextHoveredIndex)
    {
        hoveredIndex = nextHoveredIndex;
        repaint();
    }
}

void MxTabBar::mouseExit (const juce::MouseEvent&)
{
    if (hoveredIndex != -1)
    {
        hoveredIndex = -1;
        repaint();
    }
}

void MxTabBar::mouseDown (const juce::MouseEvent& event)
{
    if (tabs.isEmpty())
        return;

    const auto buttonHeight = juce::jmin (getHeight(), MxLayoutTokens::tabButtonHeight);
    const auto buttonY = (getHeight() - buttonHeight) / 2;
    if (event.y < buttonY || event.y >= buttonY + buttonHeight)
        return;

    const auto tabGap = MxLayoutTokens::gap;
    const auto tabWidth = (getWidth() - tabGap * (tabs.size() - 1)) / tabs.size();
    if (tabWidth <= 0)
        return;

    const auto relativeX = event.x;
    for (int index = 0; index < tabs.size(); ++index)
    {
        const auto start = index * (tabWidth + tabGap);
        if (relativeX >= start && relativeX < start + tabWidth)
        {
            setSelectedIndex (index);
            return;
        }
    }
}

void MxTabBar::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 64, getDesktopScaleFactor()));
}
}
