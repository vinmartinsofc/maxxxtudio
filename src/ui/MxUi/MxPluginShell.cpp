#include "MxPluginShell.h"

#include "Fonts.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxSkinManager.h"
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
        title.setMinimumHorizontalScale (0.8f);
        identity.addAndMakeVisible (title);

        subtitle.setText (subtitleText, juce::dontSendNotification);
        subtitle.setFont (Fonts::label (MxLayoutTokens::headerSubtitleFontSize));
        subtitle.setColour (juce::Label::textColourId, skin.textSecondary);
        subtitle.setJustificationType (juce::Justification::centredLeft);
        subtitle.setMinimumHorizontalScale (0.8f);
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
    }

    void setSubtitle (const juce::String& text)
    {
        subtitle.setText (text, juce::dontSendNotification);
    }

    void setPresetControlsVisible (bool shouldBeVisible)
    {
        presetControlsVisible = shouldBeVisible;
        previousButton.setVisible (shouldBeVisible);
        presetBox.setVisible (shouldBeVisible);
        nextButton.setVisible (shouldBeVisible);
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
        previousButton.setSkin (skin);
        nextButton.setSkin (skin);
        resetButton.setSkin (skin);
        presetBox.setSkin (skin);
        repaint();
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
        auto actionWidth = 0;
        for (const auto width : actionWidths)
            actionWidth += width;
        if (! actionWidths.isEmpty())
            actionWidth += (actionWidths.size() - 1) * MxLayoutTokens::gap;
        actions.setSize (actionWidth, MxLayoutTokens::controlHeight);
        actions.setVisible (actionWidth > 0);

        juce::Grid grid;
        grid.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
        if (presetControlsVisible)
        {
            grid.templateColumns.add (
                juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::controlHeight)));
            grid.templateColumns.add (
                juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::presetSelectorWidth)));
            grid.templateColumns.add (
                juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::controlHeight)));
        }
        grid.templateColumns.add (
            juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::resetButtonWidth)));
        if (actionWidth > 0)
            grid.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Px (actionWidth)));
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::controlHeight))
        };
        grid.columnGap = juce::Grid::Px (MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (identity).withArea (1, 1));
        if (presetControlsVisible)
        {
            grid.items.add (juce::GridItem (previousButton));
            grid.items.add (juce::GridItem (presetBox));
            grid.items.add (juce::GridItem (nextButton));
        }
        grid.items.add (juce::GridItem (resetButton));
        if (actionWidth > 0)
            grid.items.add (juce::GridItem (actions));
        grid.performLayout (getLocalBounds());

        title.setBounds (identity.getLocalBounds().removeFromTop (
            MxLayoutTokens::headerTitleHeight));
        subtitle.setBounds (0, MxLayoutTokens::headerTitleHeight - 1,
                            identity.getWidth(), MxLayoutTokens::headerSubtitleHeight);
        for (int index = 0; index < actionComponents.size(); ++index)
            if (auto* component = actionComponents[index].getComponent())
            {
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
    bool presetControlsVisible = true;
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

void MxPluginShell::setPresetControlsVisible (bool shouldBeVisible)
{
    header->setPresetControlsVisible (shouldBeVisible);
}

bool MxPluginShell::arePresetControlsVisible() const noexcept
{
    return header->arePresetControlsVisible();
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
    graphics.fillAll (skin.windowBackground);
    graphics.setColour (skin.panelBorder.withAlpha (0.6f));
    graphics.drawHorizontalLine (MxLayoutTokens::outerMargin
                                     + MxLayoutTokens::headerHeight
                                     + MxLayoutTokens::gap / 2,
                                 static_cast<float> (MxLayoutTokens::outerMargin),
                                 static_cast<float> (getWidth()
                                                     - MxLayoutTokens::outerMargin));
}

void MxPluginShell::resized()
{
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
    const auto hasFooter = footer != nullptr && footerVisible;
    juce::Grid grid;
    grid.templateColumns = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
    grid.templateRows.add (
        juce::Grid::TrackInfo (juce::Grid::Px (MxLayoutTokens::headerHeight)));
    if (hasDisplay)
        grid.templateRows.add (juce::Grid::TrackInfo (juce::Grid::Px (displayHeight)));
    grid.templateRows.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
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
    if (hasFooter)
        grid.items.add (juce::GridItem (footer.getComponent()).withArea (row, 1));
    grid.performLayout (contentBounds);
    bodyBounds = body != nullptr ? body->getBounds() : juce::Rectangle<int>();
    displayBounds = hasDisplay ? display->getBounds() : juce::Rectangle<int>();
    if (display != nullptr)
        display->setVisible (hasDisplay);
}
}
