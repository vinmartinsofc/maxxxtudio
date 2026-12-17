#include "MxPluginShell.h"

#include "Fonts.h"
#include "MxMetalPlate.h"
#include "MxSkinManager.h"
#include "MxTheme.h"
#include <utility>

namespace mx
{
class MxPluginShell::Header final : public juce::Component
{
public:
    Header (const juce::String& titleText, const juce::String& subtitleText)
        : skin (MxSkin::current())
    {
        title.setText (titleText, juce::dontSendNotification);
        title.setFont (Fonts::heading (MxLayoutTokens::headerTitleFontSize));
        title.setColour (juce::Label::textColourId, skin.textPrimary);
        title.setJustificationType (juce::Justification::centredLeft);
        title.setBorderSize ({ 0, 0, 0, 0 });
        title.setMinimumHorizontalScale (1.0f);
        identity.addAndMakeVisible (title);

        subtitle.setText (subtitleText, juce::dontSendNotification);
        subtitle.setFont (Fonts::label (MxLayoutTokens::headerSubtitleFontSize));
        subtitle.setColour (juce::Label::textColourId, skin.textSecondary);
        subtitle.setJustificationType (juce::Justification::centredLeft);
        subtitle.setBorderSize ({ 0, 0, 0, 0 });
        subtitle.setMinimumHorizontalScale (1.0f);
        identity.addAndMakeVisible (subtitle);

        resetButton.setActionStyle (true);
        resetButton.setPluginStandardStyle (true);
        resetButton.setTooltip ("Reset plugin parameters");
        abButton.setActionStyle (true);
        abButton.setPluginStandardStyle (true);
        abButton.setClickingTogglesState (true);
        abButton.setTooltip ("Compare A/B parameter states");
        addAndMakeVisible (presetBar);
        addAndMakeVisible (resetButton);
        addAndMakeVisible (abButton);
        addAndMakeVisible (identity);
        addAndMakeVisible (actions);

        resetButton.onClick = [this]
        {
            if (onResetRequested)
                onResetRequested();
        };
        abButton.onClick = [this]
        {
            const bool isB = abButton.getToggleState();
            abButton.setButtonText (isB ? "B" : "A/B");
            if (onABToggled)
                onABToggled (isB);
        };
        presetBar.onPresetChanged = [this] (int index)
        {
            if (onPresetChanged)
                onPresetChanged (index);
        };
        presetBar.onPreviousPresetRequested = [this] { requestPreviousPreset(); };
        presetBar.onNextPresetRequested = [this] { requestNextPreset(); };
        presetBar.onMenuAction = [this] (MxPresetMenuAction action)
        {
            if (onPresetMenuAction)
                onPresetMenuAction (action);
        };
        setSkin (skin);
    }

    void setTitle (const juce::String& text)
    {
        title.setText (text, juce::dontSendNotification);
        resized();
    }

    void setSubtitle (const juce::String& text)
    {
        subtitle.setText (text, juce::dontSendNotification);
        resized();
    }

    void setIdentityLeftInset (int pixels)
    {
        identityLeftInset = juce::jmax (0, pixels);
        resized();
    }

    void setPresetControlsVisible (bool shouldBeVisible)
    {
        presetControlsVisible = shouldBeVisible;
        presetBar.setPresetControlsVisible (shouldBeVisible);
        resized();
    }

    void setPresetMenuVisible (bool shouldBeVisible)
    {
        presetBar.setMenuVisible (shouldBeVisible);
        resized();
    }

    void setPresetModified (bool shouldBeModified)
    {
        presetBar.setModified (shouldBeModified);
    }

    void setPresetMenuActionEnabled (MxPresetMenuAction action, bool enabled)
    {
        presetBar.setMenuActionEnabled (action, enabled);
    }

    void setResetControlVisible (bool shouldBeVisible)
    {
        resetControlVisible = shouldBeVisible;
        resized();
    }

    bool isResetControlVisible() const noexcept
    {
        return resetControlVisible;
    }

    void setABControlVisible (bool shouldBeVisible)
    {
        abControlVisible = shouldBeVisible;
        resized();
    }

    bool isABControlVisible() const noexcept
    {
        return abControlVisible;
    }

    void setABState (bool isStateB, juce::NotificationType notification)
    {
        abButton.setToggleState (isStateB, juce::dontSendNotification);
        abButton.setButtonText (isStateB ? "B" : "A/B");
        if (notification != juce::dontSendNotification && onABToggled)
            onABToggled (isStateB);
    }

    bool isABStateB() const noexcept
    {
        return abButton.getToggleState();
    }

    void setLeftControl (juce::Component* control, int width)
    {
        if (leftControl != nullptr)
            removeChildComponent (leftControl.getComponent());
        leftControl = control;
        leftControlWidth = leftControl != nullptr ? juce::jmax (0, width) : 0;
        if (leftControl != nullptr)
            addAndMakeVisible (leftControl.getComponent());
        resized();
    }

    bool arePresetControlsVisible() const noexcept
    {
        return presetControlsVisible;
    }

    void setSkin (MxSkin newSkin)
    {
        skin = std::move (newSkin);
        title.setColour (juce::Label::textColourId, skin.textPrimary);
        subtitle.setColour (juce::Label::textColourId, skin.textSecondary);
        resetButton.setSkin (skin);
        abButton.setSkin (skin);
        presetBar.setSkin (skin);
        resized();
        repaint();
    }

    void paint (juce::Graphics& graphics) override
    {
        if (skin.isLava && skin.lavaHeaderBarImage.isValid())
            drawNineSliceImage (
                graphics, skin.lavaHeaderBarImage, getLocalBounds().toFloat(),
                600.0f, 44.0f, { 14.0f, 14.0f, 14.0f, 14.0f });
    }

    void addAction (juce::Component& action, int width)
    {
        actions.addAndMakeVisible (action);
        actionComponents.add (&action);
        actionWidths.add (juce::jmax (MxLayoutTokens::controlHeight, width));
        resized();
    }

    void setPresetNames (const juce::StringArray& names)
    {
        presetNames = names;
        presetBar.setPresetNames (names);
        resized();
    }

    int getSelectedPresetId() const
    {
        return presetBar.getSelectedPresetId();
    }

    void setSelectedPresetId (int itemId, juce::NotificationType notification)
    {
        presetBar.setSelectedPresetId (itemId, notification);
    }

    void movePreset (int direction)
    {
        const auto current = presetBar.getSelectedPresetId();
        const auto last = static_cast<int> (presetNames.size());
        if (direction < 0 && current > 1)
            presetBar.setSelectedPresetId (current - 1);
        else if (direction > 0 && current > 0 && current < last)
            presetBar.setSelectedPresetId (current + 1);
    }

    std::function<void (int)> onPresetChanged;
    std::function<void()> onPreviousPresetRequested;
    std::function<void()> onNextPresetRequested;
    std::function<void()> onResetRequested;
    std::function<void (bool)> onABToggled;
    std::function<void (MxPresetMenuAction)> onPresetMenuAction;

    void resized() override
    {
        const auto titleFont = juce::Font (Fonts::heading (
            MxLayoutTokens::headerTitleFontSize)).withExtraKerningFactor (0.18f);
        const auto subtitleFont = juce::Font (Fonts::label (
            MxLayoutTokens::headerSubtitleFontSize)).withExtraKerningFactor (0.11f);
        const auto requiredTitleWidth = juce::GlyphArrangement::getStringWidthInt (
            titleFont, title.getText()) + 4;
        const auto requiredSubtitleWidth = juce::GlyphArrangement::getStringWidthInt (
            subtitleFont, subtitle.getText()) + 4;
        const auto actionWidthForCount = [&] (int count)
        {
            auto width = 0;
            for (int index = 0; index < count; ++index)
                width += actionWidths[index];
            if (count > 1)
                width += (count - 1) * MxLayoutTokens::gap;
            return width;
        };
        const int leftOffset = (leftControl != nullptr && leftControlWidth > 0)
            ? leftControlWidth + MxLayoutTokens::gap : 0;
        constexpr int abButtonWidth = 38;
        const auto widthFor = [&] (
            bool showPresets, int visibleActionCount, bool showReset, bool showAB)
        {
            auto fixedWidth = leftOffset;
            auto columns = 1;
            if (showPresets)
            {
                fixedWidth += presetBar.getPreferredWidth();
                ++columns;
            }
            if (showReset)
            {
                fixedWidth += MxLayoutTokens::resetButtonWidth;
                ++columns;
            }
            if (showAB)
            {
                fixedWidth += abButtonWidth;
                ++columns;
            }
            if (visibleActionCount > 0)
            {
                fixedWidth += actionWidthForCount (visibleActionCount);
                ++columns;
            }
            fixedWidth += juce::jmax (0, columns - 1) * MxLayoutTokens::gap;
            return getWidth() - fixedWidth;
        };

        auto showPresets = presetControlsVisible;
        auto showReset = resetControlVisible;
        auto showAB = abControlVisible;
        auto visibleActionCount = actionWidths.size();
        auto identityWidth = widthFor (
            showPresets, visibleActionCount, showReset, showAB);
        const auto usableIdentityWidth = [this] (int width)
        {
            return juce::jmax (0, width - identityLeftInset);
        };
        while (usableIdentityWidth (identityWidth) < requiredTitleWidth
               && visibleActionCount > 0)
        {
            --visibleActionCount;
            identityWidth = widthFor (
                showPresets, visibleActionCount, showReset, showAB);
        }
        if (usableIdentityWidth (identityWidth) < requiredTitleWidth && showAB)
        {
            showAB = false;
            identityWidth = widthFor (
                showPresets, visibleActionCount, showReset, showAB);
        }
        if (usableIdentityWidth (identityWidth) < requiredTitleWidth && showReset)
        {
            showReset = false;
            identityWidth = widthFor (
                showPresets, visibleActionCount, showReset, showAB);
        }
        if (usableIdentityWidth (identityWidth) < requiredTitleWidth && showPresets)
        {
            showPresets = false;
            identityWidth = widthFor (
                showPresets, visibleActionCount, showReset, showAB);
        }
        const auto showSubtitle = subtitle.getText().isNotEmpty()
                               && usableIdentityWidth (identityWidth)
                                      >= requiredSubtitleWidth;
        const auto showActions = visibleActionCount > 0;
        const auto actionWidth = actionWidthForCount (visibleActionCount);
        actions.setSize (actionWidth, MxLayoutTokens::controlHeight);
        actions.setVisible (showActions);
        resetButton.setVisible (showReset);
        abButton.setVisible (showAB);
        presetBar.setVisible (showPresets || presetBar.isMenuVisible());
        subtitle.setVisible (showSubtitle);

        auto headerBounds = getLocalBounds();
        if (leftControl != nullptr && leftControlWidth > 0)
        {
            leftControl->setVisible (true);
            leftControl->setBounds (0, 0, leftControlWidth, MxLayoutTokens::controlHeight);
            headerBounds.removeFromLeft (leftOffset);
        }

        juce::Grid grid;
        grid.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
        if (showPresets)
        {
            grid.templateColumns.add (
                juce::Grid::TrackInfo (juce::Grid::Px (presetBar.getPreferredWidth())));
        }
        if (showReset)
            grid.templateColumns.add (
                juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::resetButtonWidth)));
        if (showAB)
            grid.templateColumns.add (
                juce::Grid::TrackInfo (juce::Grid::Px (abButtonWidth)));
        if (showActions)
            grid.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Px (actionWidth)));
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::controlHeight))
        };
        grid.columnGap = juce::Grid::Px (MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (identity).withArea (1, 1));
        if (showPresets)
            grid.items.add (juce::GridItem (presetBar));
        if (showReset)
            grid.items.add (juce::GridItem (resetButton));
        if (showAB)
            grid.items.add (juce::GridItem (abButton));
        if (showActions)
            grid.items.add (juce::GridItem (actions));
        grid.performLayout (headerBounds);

        identity.setBounds (identity.getBounds().withTrimmedLeft (
            juce::jmin (identityLeftInset, identity.getWidth())));
        if (showSubtitle)
        {
            const int titleH = juce::jmin (14, identity.getHeight());
            title.setBounds (0, 0, identity.getWidth(), titleH);
            subtitle.setBounds (0, titleH, identity.getWidth(),
                                juce::jmax (10, identity.getHeight() - titleH));
        }
        else
        {
            title.setBounds (identity.getLocalBounds());
            subtitle.setBounds ({});
        }
        for (int index = 0; index < actionComponents.size(); ++index)
            if (auto* component = actionComponents[index].getComponent())
            {
                const auto isVisible = index < visibleActionCount;
                component->setVisible (isVisible);
                if (isVisible)
                    component->setBounds (
                        getActionX (index), 0, actionWidths[index],
                        MxLayoutTokens::controlHeight);
            }
    }

    void setCallbacksFromShell (std::function<void (int)> presetChanged,
                                std::function<void()> previous,
                                std::function<void()> next,
                                std::function<void()> reset)
    {
        onPresetChanged = std::move (presetChanged);
        onPreviousPresetRequested = std::move (previous);
        onNextPresetRequested = std::move (next);
        onResetRequested = std::move (reset);
    }

    int getActionX (int actionIndex) const noexcept
    {
        auto x = 0;
        for (int index = 0; index < actionIndex; ++index)
            x += actionWidths[index] + MxLayoutTokens::gap;
        return x;
    }

private:
    void requestPreviousPreset()
    {
        if (onPreviousPresetRequested)
        {
            onPreviousPresetRequested();
            return;
        }

        const auto current = presetBar.getSelectedPresetId();
        if (current > 1)
            presetBar.setSelectedPresetId (current - 1);
    }

    void requestNextPreset()
    {
        if (onNextPresetRequested)
        {
            onNextPresetRequested();
            return;
        }

        const auto current = presetBar.getSelectedPresetId();
        const auto last = static_cast<int> (presetNames.size());
        if (current > 0 && current < last)
            presetBar.setSelectedPresetId (current + 1);
    }

    juce::Label title;
    juce::Label subtitle;
    juce::Component identity;
    juce::Component::SafePointer<juce::Component> leftControl;
    MxPresetBar presetBar;
    MxButton resetButton { "RESET" };
    MxButton abButton { "A/B" };
    juce::Component actions;
    juce::Array<juce::Component::SafePointer<juce::Component>> actionComponents;
    juce::Array<int> actionWidths;
    MxSkin skin;
    int leftControlWidth = 0;
    int identityLeftInset = 0;
    juce::StringArray presetNames;
    bool presetControlsVisible = true;
    bool resetControlVisible = false;
    bool abControlVisible = false;
};

MxPluginShell::MxPluginShell (juce::String title, juce::String subtitle,
                              MxSizeClass newSizeClass)
    : header (std::make_unique<Header> (title, subtitle)),
      skin (MxSkin::current()),
      sizeClass (newSizeClass)
{
    addAndMakeVisible (*header);
    header->setCallbacksFromShell (
        [this] (int index)
        {
            if (onPresetChanged)
                onPresetChanged (index);
        },
        [this]
        {
            if (onPreviousPresetRequested)
                onPreviousPresetRequested();
            else
                header->movePreset (-1);
        },
        [this]
        {
            if (onNextPresetRequested)
                onNextPresetRequested();
            else
                header->movePreset (1);
        },
        [this]
        {
            if (onResetRequested)
                onResetRequested();
        });
    header->onPresetMenuAction = [this] (MxPresetMenuAction action)
    {
        if (onPresetMenuAction)
            onPresetMenuAction (action);
    };
    header->onABToggled = [this] (bool isStateB)
    {
        if (onABToggled)
            onABToggled (isStateB);
    };
    const auto dimensions = sizeForClass (sizeClass);
    setSize (dimensions.x, dimensions.y);
    MxSkinManager::getInstance().addChangeListener (this);
}

MxPluginShell::~MxPluginShell()
{
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxPluginShell::setTitle (const juce::String& title)
{
    header->setTitle (title);
}

void MxPluginShell::setSubtitle (const juce::String& subtitle)
{
    header->setSubtitle (subtitle);
}

void MxPluginShell::setHeaderIdentityLeftInset (int pixels)
{
    header->setIdentityLeftInset (pixels);
}

void MxPluginShell::setSizeClass (MxSizeClass newSizeClass)
{
    sizeClass = newSizeClass;
    const auto dimensions = sizeForClass (sizeClass);
    setSize (dimensions.x, dimensions.y);
}

void MxPluginShell::setDisplayHeightOverride (int height)
{
    displayHeightOverride = juce::jmax (0, height);
    layoutContent();
}

void MxPluginShell::clearDisplayHeightOverride()
{
    displayHeightOverride = -1;
    layoutContent();
}

void MxPluginShell::setSecondaryPanelHeightOverride (int height)
{
    secondaryPanelHeightOverride = juce::jmax (0, height);
    layoutContent();
}

void MxPluginShell::clearSecondaryPanelHeightOverride()
{
    secondaryPanelHeightOverride = -1;
    layoutContent();
}

void MxPluginShell::setSideFrameTexture (juce::Image image, int width)
{
    sideFrameTexture = std::move (image);
    sideFrameWidth = sideFrameTexture.isValid() ? juce::jmax (0, width) : 0;
    rebuildBackground();
    repaint();
}

void MxPluginShell::setPresetControlsVisible (bool shouldBeVisible)
{
    header->setPresetControlsVisible (shouldBeVisible);
}

bool MxPluginShell::arePresetControlsVisible() const noexcept
{
    return header->arePresetControlsVisible();
}

void MxPluginShell::setPresetMenuVisible (bool shouldBeVisible)
{
    header->setPresetMenuVisible (shouldBeVisible);
}

void MxPluginShell::setPresetModified (bool shouldBeModified)
{
    header->setPresetModified (shouldBeModified);
}

void MxPluginShell::setPresetMenuActionEnabled (MxPresetMenuAction action,
                                                bool enabled)
{
    header->setPresetMenuActionEnabled (action, enabled);
}

void MxPluginShell::setResetControlVisible (bool shouldBeVisible)
{
    header->setResetControlVisible (shouldBeVisible);
}

bool MxPluginShell::isResetControlVisible() const noexcept
{
    return header->isResetControlVisible();
}

void MxPluginShell::setABControlVisible (bool shouldBeVisible)
{
    header->setABControlVisible (shouldBeVisible);
}

bool MxPluginShell::isABControlVisible() const noexcept
{
    return header->isABControlVisible();
}

void MxPluginShell::setABState (bool isStateB, juce::NotificationType notification)
{
    header->setABState (isStateB, notification);
}

bool MxPluginShell::isABStateB() const noexcept
{
    return header->isABStateB();
}

void MxPluginShell::setHeaderLeftControl (juce::Component* control, int width)
{
    header->setLeftControl (control, width);
}

void MxPluginShell::setRightSidebar (juce::Component* newSidebar, int width)
{
    if (rightSidebar != nullptr)
        removeChildComponent (rightSidebar.getComponent());
    rightSidebar = newSidebar;
    rightSidebarWidth = rightSidebar != nullptr ? juce::jmax (0, width) : 0;
    if (rightSidebar != nullptr)
        addAndMakeVisible (rightSidebar.getComponent());
    layoutContent();
}

juce::Point<int> MxPluginShell::sizeForClass (MxSizeClass sizeClass) noexcept
{
    return { MxLayoutTokens::sizeClassWidth (sizeClass),
             MxLayoutTokens::sizeClassHeight (sizeClass) };
}

void MxPluginShell::setDisplay (juce::Component* newDisplay)
{
    if (display != nullptr)
        removeChildComponent (display.getComponent());
    display = newDisplay;
    if (display != nullptr)
        addAndMakeVisible (display.getComponent());
    layoutContent();
}

void MxPluginShell::setBody (juce::Component& newBody)
{
    if (body != nullptr)
        removeChildComponent (body.getComponent());
    body = &newBody;
    addAndMakeVisible (newBody);
    layoutContent();
}

void MxPluginShell::setSecondaryPanel (juce::Component* newPanel)
{
    if (secondaryPanel != nullptr)
        removeChildComponent (secondaryPanel.getComponent());
    secondaryPanel = newPanel;
    if (secondaryPanel != nullptr)
    {
        addAndMakeVisible (secondaryPanel.getComponent());
        secondaryPanel->setVisible (secondaryPanelVisible);
    }
    layoutContent();
}

void MxPluginShell::setSecondaryPanelVisible (bool shouldBeVisible)
{
    secondaryPanelVisible = shouldBeVisible;
    if (secondaryPanel != nullptr)
        secondaryPanel->setVisible (secondaryPanelVisible);
    layoutContent();
}

void MxPluginShell::setFooter (juce::Component* newFooter)
{
    if (footer != nullptr)
        removeChildComponent (footer.getComponent());
    footer = newFooter;
    if (footer != nullptr)
    {
        addAndMakeVisible (footer.getComponent());
        footer->setVisible (footerVisible);
    }
    layoutContent();
}

void MxPluginShell::setFooterVisible (bool shouldBeVisible)
{
    footerVisible = shouldBeVisible;
    if (footer != nullptr)
        footer->setVisible (footerVisible);
    layoutContent();
}

void MxPluginShell::addExtraAction (juce::Component& action)
{
    addExtraAction (action, MxLayoutTokens::controlHeight);
}

void MxPluginShell::addExtraAction (juce::Component& action, int width)
{
    header->addAction (action, width);
    resized();
}

void MxPluginShell::setPresetNames (const juce::StringArray& names)
{
    header->setPresetNames (names);
}

int MxPluginShell::getSelectedPresetId() const
{
    return header->getSelectedPresetId();
}

void MxPluginShell::setSelectedPresetId (int itemId,
                                        juce::NotificationType notification)
{
    header->setSelectedPresetId (itemId, notification);
}

void MxPluginShell::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    header->setSkin (skin);
    layoutContent();
    rebuildBackground();
    repaint();
}

juce::Rectangle<int> MxPluginShell::getBodyBounds() const noexcept
{
    return bodyBounds;
}

juce::Rectangle<int> MxPluginShell::getDisplayBounds() const noexcept
{
    return displayBounds;
}

juce::Rectangle<int> MxPluginShell::getRightSidebarBounds() const noexcept
{
    return rightSidebarBounds;
}

void MxPluginShell::paint (juce::Graphics& graphics)
{
    if (backgroundCache.isValid())
        graphics.drawImage (backgroundCache, getLocalBounds().toFloat());
    else
    {
        graphics.fillAll (skin.windowBackground);
        drawMetalPlate (graphics, getLocalBounds().toFloat(), skin,
                        skin.panelTexture, {}, false);
    }
}

void MxPluginShell::resized()
{
    rebuildBackground();
    layoutContent();
}

void MxPluginShell::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxPluginShell::layoutContent()
{
    auto contentBounds = getLocalBounds().reduced (MxLayoutTokens::outerMargin);
    const auto displayHeight = displayHeightOverride >= 0
        ? displayHeightOverride : MxLayoutTokens::displayHeight (sizeClass);
    const auto hasDisplay = display != nullptr && displayHeight > 0;
    const auto hasSecondaryPanel = secondaryPanel != nullptr && secondaryPanelVisible;
    const auto hasFooter = footer != nullptr && footerVisible;
    const auto hasRightSidebar = isRightSidebarVisible();

    auto headerBounds = contentBounds.removeFromTop (MxLayoutTokens::headerHeight);
    header->setBounds (headerBounds);
    if (contentBounds.getHeight() > MxLayoutTokens::gap)
        contentBounds.removeFromTop (MxLayoutTokens::gap);

    if (hasFooter)
    {
        auto footerBounds = contentBounds.removeFromBottom (MxLayoutTokens::footerHeight);
        footer->setBounds (footerBounds);
        if (contentBounds.getHeight() > MxLayoutTokens::gap)
            contentBounds.removeFromBottom (MxLayoutTokens::gap);
    }

    if (hasSecondaryPanel)
    {
        const auto secondaryHeight = secondaryPanelHeightOverride >= 0
            ? secondaryPanelHeightOverride
            : MxLayoutTokens::pluginSecondaryAreaHeight;
        auto secBounds = contentBounds.removeFromBottom (secondaryHeight);
        secondaryPanel->setBounds (secBounds);
        if (contentBounds.getHeight() > MxLayoutTokens::gap)
            contentBounds.removeFromBottom (MxLayoutTokens::gap);
    }

    if (hasRightSidebar)
    {
        const int sideW = juce::jmin (rightSidebarWidth,
                                      juce::jmax (0, contentBounds.getWidth() - MxLayoutTokens::gap));
        rightSidebarBounds = contentBounds.removeFromRight (sideW);
        rightSidebar->setBounds (rightSidebarBounds);
        if (contentBounds.getWidth() > MxLayoutTokens::gap)
            contentBounds.removeFromRight (MxLayoutTokens::gap);
    }
    else
    {
        rightSidebarBounds = {};
    }

    if (hasDisplay)
    {
        displayBounds = contentBounds.removeFromTop (displayHeight);
        display->setBounds (displayBounds);
        if (contentBounds.getHeight() > MxLayoutTokens::gap)
            contentBounds.removeFromTop (MxLayoutTokens::gap);
    }
    else
    {
        displayBounds = {};
    }

    if (hasSecondaryPanel && ! hasFooter)
    {
        const int mainH = juce::jmin (MxLayoutTokens::pluginMainAreaHeight,
                                      contentBounds.getHeight());
        bodyBounds = contentBounds.removeFromTop (mainH);
    }
    else
    {
        bodyBounds = contentBounds;
    }

    if (body != nullptr)
        body->setBounds (bodyBounds);
    if (display != nullptr)
        display->setVisible (hasDisplay);
}

void MxPluginShell::rebuildBackground()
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
    juce::Graphics graphics (backgroundCache);
    graphics.addTransform (juce::AffineTransform::scale (scale));
    graphics.fillAll (skin.windowBackground);
    drawMetalPlate (graphics, bounds.toFloat(), skin, skin.panelTexture, {}, false);
    if (sideFrameTexture.isValid() && sideFrameWidth > 0)
    {
        graphics.saveState();
        graphics.setTiledImageFill (sideFrameTexture, 0, 0, 1.0f);
        graphics.reduceClipRegion (juce::Rectangle<int> (
            0, 0, juce::jmin (sideFrameWidth, getWidth()), getHeight()));
        graphics.fillRect (bounds);
        graphics.restoreState();

        graphics.saveState();
        graphics.setTiledImageFill (sideFrameTexture, 0, 0, 1.0f);
        graphics.reduceClipRegion (juce::Rectangle<int> (
            juce::jmax (0, getWidth() - sideFrameWidth), 0,
            juce::jmin (sideFrameWidth, getWidth()), getHeight()));
        graphics.fillRect (bounds);
        graphics.restoreState();
    }
    graphics.setColour (skin.panelBorder.withAlpha (0.6f));
    graphics.drawHorizontalLine (MxLayoutTokens::outerMargin
                                     + MxLayoutTokens::headerHeight
                                     + MxLayoutTokens::gap / 2,
                                 static_cast<float> (MxLayoutTokens::outerMargin),
                                 static_cast<float> (getWidth()
                                                     - MxLayoutTokens::outerMargin));
}
}
