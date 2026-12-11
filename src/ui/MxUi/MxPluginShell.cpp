#include "MxPluginShell.h"

#include "Fonts.h"
#include "MxButton.h"
#include "MxComboBox.h"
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
        title.setMinimumHorizontalScale (1.0f);
        identity.addAndMakeVisible (title);

        subtitle.setText (subtitleText, juce::dontSendNotification);
        subtitle.setFont (Fonts::label (MxLayoutTokens::headerSubtitleFontSize));
        subtitle.setColour (juce::Label::textColourId, skin.textSecondary);
        subtitle.setJustificationType (juce::Justification::centredLeft);
        subtitle.setMinimumHorizontalScale (1.0f);
        identity.addAndMakeVisible (subtitle);

        previousButton.setActionStyle (true);
        previousButton.setPluginStandardStyle (true);
        previousButton.setTooltip ("Previous preset");
        nextButton.setActionStyle (true);
        nextButton.setPluginStandardStyle (true);
        nextButton.setTooltip ("Next preset");
        resetButton.setActionStyle (true);
        resetButton.setPluginStandardStyle (true);
        resetButton.setTooltip ("Reset plugin parameters");
        addAndMakeVisible (previousButton);
        addAndMakeVisible (presetBox);
        addAndMakeVisible (nextButton);
        addAndMakeVisible (resetButton);
        addAndMakeVisible (identity);
        addAndMakeVisible (actions);

        previousButton.onClick = [this] { requestPreviousPreset(); };
        nextButton.onClick = [this] { requestNextPreset(); };
        resetButton.onClick = [this]
        {
            if (onResetRequested)
                onResetRequested();
        };
        presetBox.getComboBox().onChange = [this]
        {
            if (onPresetChanged && presetBox.getSelectedId() > 0)
                onPresetChanged (presetBox.getSelectedId() - 1);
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
        previousButton.setVisible (shouldBeVisible);
        presetBox.setVisible (shouldBeVisible);
        nextButton.setVisible (shouldBeVisible);
        resized();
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

    bool arePresetControlsVisible() const noexcept
    {
        return presetControlsVisible;
    }

    void setSkin (MxSkin newSkin)
    {
        skin = std::move (newSkin);
        title.setColour (juce::Label::textColourId, skin.isSilver
            ? juce::Colours::transparentBlack : skin.textPrimary);
        subtitle.setColour (juce::Label::textColourId, skin.isSilver
            ? juce::Colours::transparentBlack : skin.textSecondary);
        previousButton.setSkin (skin);
        nextButton.setSkin (skin);
        resetButton.setSkin (skin);
        presetBox.setSkin (skin);
        resized();
        repaint();
    }

    void paint (juce::Graphics& graphics) override
    {
        if (skin.isLava && skin.lavaHeaderBarImage.isValid())
            drawNineSliceImage (
                graphics, skin.lavaHeaderBarImage, getLocalBounds().toFloat(),
                600.0f, 44.0f, { 14.0f, 14.0f, 14.0f, 14.0f });

        if (! skin.isSilver)
            return;

        drawEmbossedLabel (graphics, title.getText(),
                           title.getBounds().toFloat().translated (
                               static_cast<float> (identity.getX()),
                               static_cast<float> (identity.getY())),
                           juce::Font (Fonts::heading (
                               MxLayoutTokens::headerTitleFontSize)),
                           skin.labelText, skin.grooveLight,
                           juce::Justification::centredLeft, 0.18f);
        if (subtitle.isVisible())
            drawEmbossedLabel (graphics, subtitle.getText(),
                               subtitle.getBounds().toFloat().translated (
                                   static_cast<float> (identity.getX()),
                                   static_cast<float> (identity.getY())),
                               juce::Font (Fonts::label (
                                   MxLayoutTokens::headerSubtitleFontSize)),
                               skin.textSecondary, skin.grooveLight,
                               juce::Justification::centredLeft, 0.11f);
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
        presetBox.clear();
        presetBox.addItemList (names, 1);
        presetBox.setSelectedId (names.isEmpty() ? 0 : 1,
                                juce::dontSendNotification);
    }

    int getSelectedPresetId() const
    {
        return presetBox.getSelectedId();
    }

    void setSelectedPresetId (int itemId, juce::NotificationType notification)
    {
        presetBox.setSelectedId (itemId, notification);
    }

    void movePreset (int direction)
    {
        const auto current = presetBox.getSelectedId();
        const auto last = presetBox.getComboBox().getNumItems();
        if (direction < 0 && current > 1)
            presetBox.setSelectedId (current - 1);
        else if (direction > 0 && current > 0 && current < last)
            presetBox.setSelectedId (current + 1);
    }

    std::function<void (int)> onPresetChanged;
    std::function<void()> onPreviousPresetRequested;
    std::function<void()> onNextPresetRequested;
    std::function<void()> onResetRequested;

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
        const auto widthFor = [&] (
            bool showPresets, int visibleActionCount, bool showReset)
        {
            auto fixedWidth = 0;
            auto columns = 1;
            if (showPresets)
            {
                fixedWidth += MxLayoutTokens::controlHeight
                            + MxLayoutTokens::presetSelectorWidth
                            + MxLayoutTokens::controlHeight;
                columns += 3;
            }
            if (showReset)
            {
                fixedWidth += MxLayoutTokens::resetButtonWidth;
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
        auto visibleActionCount = actionWidths.size();
        auto identityWidth = widthFor (
            showPresets, visibleActionCount, showReset);
        const auto usableIdentityWidth = [this] (int width)
        {
            return juce::jmax (0, width - identityLeftInset);
        };
        while (usableIdentityWidth (identityWidth) < requiredTitleWidth
               && visibleActionCount > 0)
        {
            --visibleActionCount;
            identityWidth = widthFor (
                showPresets, visibleActionCount, showReset);
        }
        if (usableIdentityWidth (identityWidth) < requiredTitleWidth && showReset)
        {
            showReset = false;
            identityWidth = widthFor (
                showPresets, visibleActionCount, showReset);
        }
        if (usableIdentityWidth (identityWidth) < requiredTitleWidth && showPresets)
        {
            showPresets = false;
            identityWidth = widthFor (
                showPresets, visibleActionCount, showReset);
        }
        const auto showSubtitle = subtitle.getText().isNotEmpty()
                               && usableIdentityWidth (identityWidth)
                                      >= requiredSubtitleWidth;
        const auto showActions = visibleActionCount > 0;
        const auto actionWidth = actionWidthForCount (visibleActionCount);
        actions.setSize (actionWidth, MxLayoutTokens::controlHeight);
        actions.setVisible (showActions);
        resetButton.setVisible (showReset);
        previousButton.setVisible (showPresets);
        presetBox.setVisible (showPresets);
        nextButton.setVisible (showPresets);
        subtitle.setVisible (showSubtitle);

        juce::Grid grid;
        grid.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
        if (showPresets)
        {
            grid.templateColumns.add (
                juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::controlHeight)));
            grid.templateColumns.add (
                juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::presetSelectorWidth)));
            grid.templateColumns.add (
                juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::controlHeight)));
        }
        if (showReset)
            grid.templateColumns.add (
                juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::resetButtonWidth)));
        if (showActions)
            grid.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Px (actionWidth)));
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::controlHeight))
        };
        grid.columnGap = juce::Grid::Px (MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (identity).withArea (1, 1));
        if (showPresets)
        {
            grid.items.add (juce::GridItem (previousButton));
            grid.items.add (juce::GridItem (presetBox));
            grid.items.add (juce::GridItem (nextButton));
        }
        if (showReset)
            grid.items.add (juce::GridItem (resetButton));
        if (showActions)
            grid.items.add (juce::GridItem (actions));
        grid.performLayout (getLocalBounds());

        identity.setBounds (identity.getBounds().withTrimmedLeft (
            juce::jmin (identityLeftInset, identity.getWidth())));
        title.setBounds (identity.getLocalBounds().removeFromTop (
            MxLayoutTokens::headerTitleHeight));
        subtitle.setBounds (0, MxLayoutTokens::headerTitleHeight - 1,
                            identity.getWidth(), MxLayoutTokens::headerSubtitleHeight);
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

        const auto current = presetBox.getSelectedId();
        if (current > 1)
            presetBox.setSelectedId (current - 1);
    }

    void requestNextPreset()
    {
        if (onNextPresetRequested)
        {
            onNextPresetRequested();
            return;
        }

        const auto current = presetBox.getSelectedId();
        const auto last = presetBox.getComboBox().getNumItems();
        if (current > 0 && current < last)
            presetBox.setSelectedId (current + 1);
    }

    juce::Label title;
    juce::Label subtitle;
    juce::Component identity;
    MxButton previousButton { "<" };
    MxComboBox presetBox { "preset" };
    MxButton nextButton { ">" };
    MxButton resetButton { "RESET" };
    juce::Component actions;
    juce::Array<juce::Component::SafePointer<juce::Component>> actionComponents;
    juce::Array<int> actionWidths;
    MxSkin skin;
    int identityLeftInset = 0;
    bool presetControlsVisible = true;
    bool resetControlVisible = true;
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

void MxPluginShell::setResetControlVisible (bool shouldBeVisible)
{
    header->setResetControlVisible (shouldBeVisible);
}

bool MxPluginShell::isResetControlVisible() const noexcept
{
    return header->isResetControlVisible();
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

void MxPluginShell::paint (juce::Graphics& graphics)
{
    if (backgroundCache.isValid())
        graphics.drawImage (backgroundCache, getLocalBounds().toFloat());
    else
    {
        graphics.fillAll (skin.windowBackground);
        drawMetalPlate (graphics, getLocalBounds().toFloat(), skin,
                        skin.panelTexture, {}, false, true);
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
    juce::Grid grid;
    grid.templateColumns = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
    grid.templateRows.add (
        juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::headerHeight)));
    if (hasDisplay)
        grid.templateRows.add (juce::Grid::TrackInfo (juce::Grid::Px (displayHeight)));
    if (hasSecondaryPanel && ! hasFooter)
        grid.templateRows.add (juce::Grid::TrackInfo (
            juce::Grid::Px (MxLayoutTokens::pluginMainAreaHeight)));
    else
        grid.templateRows.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
    if (hasSecondaryPanel)
        grid.templateRows.add (juce::Grid::TrackInfo (
            juce::Grid::Px (secondaryPanelHeightOverride >= 0
                                ? secondaryPanelHeightOverride
                                : MxLayoutTokens::pluginSecondaryAreaHeight)));
    if (hasFooter)
        grid.templateRows.add (
            juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::footerHeight)));
    grid.rowGap = juce::Grid::Px (MxLayoutTokens::gap);
    int row = 1;
    grid.items.add (juce::GridItem (*header).withArea (row++, 1));
    if (hasDisplay)
        grid.items.add (juce::GridItem (display.getComponent()).withArea (row++, 1));
    const auto bodyRow = row++;
    if (body != nullptr)
        grid.items.add (juce::GridItem (body.getComponent()).withArea (bodyRow, 1));
    if (hasSecondaryPanel)
        grid.items.add (juce::GridItem (secondaryPanel.getComponent()).withArea (row++, 1));
    if (hasFooter)
        grid.items.add (juce::GridItem (footer.getComponent()).withArea (row, 1));
    grid.performLayout (contentBounds);
    if (skin.isSilver && skin.showScrews)
    {
        header->setBounds (header->getBounds().reduced (MxLayoutTokens::outerMargin, 0));
        if (hasFooter)
            footer->setBounds (footer->getBounds().reduced (MxLayoutTokens::outerMargin, 0));
    }
    bodyBounds = body != nullptr ? body->getBounds() : juce::Rectangle<int>();
    displayBounds = hasDisplay ? display->getBounds() : juce::Rectangle<int>();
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
    drawMetalPlate (graphics, bounds.toFloat(), skin, skin.panelTexture, {}, false, true);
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
