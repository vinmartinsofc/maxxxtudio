#include "DrumRackEditor.h"
#include "AppModalDialog.h"
#include "NativePluginUi.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
bool isAudioSampleFile (const juce::File& file)
{
    const auto extension = file.getFileExtension().toLowerCase();
    return extension == ".wav" || extension == ".wave" || extension == ".aif"
        || extension == ".aiff" || extension == ".flac" || extension == ".ogg";
}

juce::File audioFileFromDrag (const juce::var& description)
{
    const auto value = description.toString();
    return value.startsWith ("audio:") ? juce::File (value.substring (6)) : juce::File();
}

juce::String pluginIdentifierFromDrag (const juce::var& description)
{
    const auto value = description.toString();
    return value.startsWith ("plugin:") ? value.substring (7) : juce::String();
}

int padIndexFromDrag (const juce::var& description)
{
    const auto value = description.toString();
    if (! value.startsWith ("pad:"))
        return -1;

    const auto indexText = value.substring (4);
    const int index = indexText.getIntValue();
    return indexText == juce::String (index)
        && juce::isPositiveAndBelow (index, DrumRackProcessor::numPads) ? index : -1;
}

bool isSharpPad (int pad)
{
    return pad == 1 || pad == 3 || pad == 6 || pad == 8 || pad == 10 || pad == 13;
}
}

void DrumRackEffectButton::paintButton (juce::Graphics& graphics, bool mouseOver,
                                        bool buttonDown)
{
    getLookAndFeel().drawButtonBackground (
        graphics, *this, findColour (buttonColourId), mouseOver, buttonDown);
    const bool active = getToggleState() || buttonDown;
    graphics.setColour (findColour (active ? textColourOnId : textColourOffId)
                            .withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f));
    graphics.setFont (theme::fontOptions (11.0f));
    graphics.drawFittedText (getButtonText(), getLocalBounds().reduced (3, 0),
                             juce::Justification::centred, 1, 1.0f);
}

class DrumRackEditor::PadButton final : public juce::TextButton,
                                        public juce::DragAndDropTarget,
                                        public juce::FileDragAndDropTarget
{
public:
    PadButton (DrumRackEditor& ownerToUse, int padToUse) : owner (ownerToUse), pad (padToUse) {}

    void setContent (juce::String keyText, juce::String sampleText, bool sampleLoaded,
                     bool isSharp, bool isSelected, float newTriggerAlpha, bool isDropTarget,
                     bool isDropAllowed)
    {
        key = std::move (keyText);
        sample = std::move (sampleText);
        hasSample = sampleLoaded;
        sharp = isSharp;
        selected = isSelected;
        triggerAlpha = newTriggerAlpha;
        triggered = triggerAlpha > 0.0f;
        dropTarget = isDropTarget;
        dropAllowed = isDropAllowed;
        setName ("Drum pad " + this->key);
        repaint();
    }

    void paintButton (juce::Graphics& graphics, bool mouseOver, bool) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
        auto fill = sharp ? juce::Colour (0xff151519) : nativePluginUi::well;
        if (mouseOver || selected || triggered)
            fill = juce::Colour (0xff222229);
        if (dropTarget)
            fill = juce::Colour (0xff242329);

        graphics.setColour (fill);
        graphics.fillRoundedRectangle (bounds, 5.0f);
        graphics.setColour (selected ? theme::accent() : nativePluginUi::wellBorder);
        graphics.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f,
                                       selected ? 1.4f : 1.0f);
        if (dropTarget)
        {
            graphics.setColour (dropAllowed ? theme::recording().withAlpha (0.72f)
                                            : juce::Colour (0xffe6a23c).withAlpha (0.62f));
            graphics.drawRoundedRectangle (bounds.reduced (1.5f), 5.0f, 1.35f);
        }
        if (triggered)
        {
            graphics.setColour (theme::recording().withAlpha (triggerAlpha));
            graphics.drawRoundedRectangle (bounds.reduced (1.2f), 5.0f, 1.4f);
        }

        graphics.setColour (nativePluginUi::title);
        graphics.setFont (theme::fontOptions (10.0f, juce::Font::bold));
        graphics.drawText (key, juce::Rectangle<float> (bounds.getX() + 6.0f,
                           bounds.getY() + 4.0f, bounds.getWidth() - 20.0f, 15.0f),
                           juce::Justification::centredLeft, true);

        graphics.setColour (hasSample ? theme::emerald() : nativePluginUi::wellBorder);
        graphics.fillEllipse (bounds.getRight() - 12.0f, bounds.getY() + 7.0f, 5.0f, 5.0f);

        graphics.setColour (hasSample ? nativePluginUi::parameterValue
                                      : nativePluginUi::subtitle);
        graphics.setFont (theme::fontOptions (8.0f));
        graphics.drawText (sample, juce::Rectangle<int> (
            juce::roundToInt (bounds.getX() + 5.0f),
            juce::roundToInt (bounds.getBottom() - 20.0f),
            juce::roundToInt (bounds.getWidth() - 10.0f), 13),
            juce::Justification::centredLeft, true);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        dragStarted = false;
        juce::TextButton::mouseDown (event);
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (! dragStarted && hasSample && event.mods.isLeftButtonDown()
            && event.getDistanceFromDragStart() >= 6)
            if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
            {
                const auto image = juce::ScaledImage (createComponentSnapshot (getLocalBounds()));
                container->startDragging ("pad:" + juce::String (pad), this, image, true,
                                          nullptr, &event.source);
                dragStarted = true;
                setState (juce::Button::buttonNormal);
                return;
            }

        if (! dragStarted)
            juce::TextButton::mouseDrag (event);
    }

    void mouseUp (const juce::MouseEvent& event) override
    {
        if (dragStarted)
            setState (juce::Button::buttonNormal);
        else
            juce::TextButton::mouseUp (event);
        dragStarted = false;
    }

    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        const auto sourcePad = padIndexFromDrag (details.description);
        return sourcePad >= 0 ? sourcePad != pad : owner.isInterestedInDragSource (details);
    }

    void itemDragEnter (const SourceDetails& details) override { updateDragPreview (details); }
    void itemDragMove (const SourceDetails& details) override { updateDragPreview (details); }
    void itemDragExit (const SourceDetails&) override { owner.clearDropTargetPad (pad); }
    void itemDropped (const SourceDetails& details) override
    {
        owner.dropDescriptionOnPad (pad, details.description);
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        return ! files.isEmpty() && isAudioSampleFile (juce::File (files[0]));
    }
    void fileDragEnter (const juce::StringArray& files, int x, int y) override
    {
        updateFilePreview (files, x, y);
    }
    void fileDragMove (const juce::StringArray& files, int x, int y) override
    {
        updateFilePreview (files, x, y);
    }
    void fileDragExit (const juce::StringArray&) override
    {
        owner.clearDropTargetPad (pad);
    }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        owner.dropFilesOnPad (pad, files);
    }

private:
    void updateDragPreview (const SourceDetails& details)
    {
        const auto description = details.description.toString();
        const auto position = localPointToGlobal (details.localPosition);
        owner.updateDropCursorAtScreenPosition (position);
        if (description.startsWith ("audio:"))
            owner.previewSampleDropAtScreenPosition (
                juce::File (description.substring (6)), position);
        else if (description.startsWith ("plugin:"))
            owner.previewPluginDropAtScreenPosition (position);
        else
            owner.updateDropTargetPad (pad);
    }

    void updateFilePreview (const juce::StringArray& files, int x, int y)
    {
        const auto position = localPointToGlobal (juce::Point<int> (x, y));
        owner.updateDropCursorAtScreenPosition (position);
        if (files.size() == 1)
            owner.previewSampleDropAtScreenPosition (juce::File (files[0]),
                                                      position);
        else
            owner.updateDropTargetPad (pad);
    }

    DrumRackEditor& owner;
    const int pad;
    juce::String key, sample;
    bool hasSample = false, sharp = false, selected = false;
    bool triggered = false, dropTarget = false, dragStarted = false;
    float triggerAlpha = 0.0f;
    bool dropAllowed = true;
};

DrumRackEditor::~DrumRackEditor() = default;

DrumRackEditor::DrumRackEditor (DrumRackProcessor& owner)
    : juce::AudioProcessorEditor (owner), processor (owner)
{
    setResizable (false, false);
    nativePluginUi::styleParameterLabel (selectedPadLabel);
    selectedPadLabel.setFont (theme::fontOptions (10.0f, juce::Font::bold));
    nativePluginUi::styleParameterLabel (padTitle);
    padTitle.setFont (theme::fontOptions (9.0f, juce::Font::bold));
    padTitle.setJustificationType (juce::Justification::centredLeft);
    nativePluginUi::styleParameterLabel (effectsLabel);
    effectsLabel.setColour (juce::Label::textColourId, nativePluginUi::subtitle);
    effectsLabel.setFont (theme::fontOptions (8.0f, juce::Font::bold));
    for (auto* label : { &gainLabel, &pitchLabel, &startLabel, &endLabel })
        nativePluginUi::styleParameterLabel (*label);
    for (auto* label : { &gainValue, &pitchValue, &startValue, &endValue })
        nativePluginUi::styleParameterValue (*label);

    addAndMakeVisible (clearButton);
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    addAndMakeVisible (selectedPadLabel);
    addAndMakeVisible (padTitle);
    addAndMakeVisible (loadButton);
    addAndMakeVisible (clearSelectedButton);
    addAndMakeVisible (effectsLabel);
    addAndMakeVisible (effectBox);
    addAndMakeVisible (editEffectButton);
    addAndMakeVisible (removeEffectButton);
    addAndMakeVisible (bypassEffectButton);
    addAndMakeVisible (moveEffectUpButton);
    addAndMakeVisible (moveEffectDownButton);
    addAndMakeVisible (gainLabel);
    addAndMakeVisible (pitchLabel);
    addAndMakeVisible (startLabel);
    addAndMakeVisible (endLabel);
    addAndMakeVisible (gainSlider);
    addAndMakeVisible (pitchSlider);
    addAndMakeVisible (startSlider);
    addAndMakeVisible (endSlider);
    addAndMakeVisible (reverseButton);
    addAndMakeVisible (loopButton);
    addAndMakeVisible (modeBox);
    addAndMakeVisible (gainValue);
    addAndMakeVisible (pitchValue);
    addAndMakeVisible (startValue);
    addAndMakeVisible (endValue);

    modeBox.addItem ("One-Shot", 1);
    modeBox.addItem ("Classic", 2);
    modeBox.setTooltip ("One-Shot ignores note-off; Classic can sustain loops while the note is held.");
    nativePluginUi::styleComboBox (modeBox);
    nativePluginUi::styleComboBox (effectBox);
    const std::array<juce::TextButton*, 10> buttons {{
        &clearButton, &undoButton, &redoButton, &loadButton, &clearSelectedButton,
        &editEffectButton, &removeEffectButton, &bypassEffectButton,
        &moveEffectUpButton, &moveEffectDownButton
    }};
    for (auto* button : buttons)
        nativePluginUi::styleButton (*button);
    nativePluginUi::styleToggle (reverseButton);
    nativePluginUi::styleToggle (loopButton);
    gainSlider.setRange (0.0, 4.0, 0.01);
    pitchSlider.setRange (-48.0, 48.0, 1.0);
    startSlider.setRange (0.0, 1000.0, 1.0);
    endSlider.setRange (0.0, 1000.0, 1.0);
    gainSlider.setDoubleClickReturnValue (true, 1.0);
    pitchSlider.setDoubleClickReturnValue (true, 0.0);
    startSlider.setDoubleClickReturnValue (true, 0.0);
    endSlider.setDoubleClickReturnValue (true, 1000.0);
    for (auto* slider : { &gainSlider, &pitchSlider, &startSlider, &endSlider })
    {
        slider->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        nativePluginUi::styleRotarySlider (*slider);
    }
    bypassEffectButton.setClickingTogglesState (true);
    moveEffectUpButton.setTooltip ("Move the selected effect up one position in the chain.");
    moveEffectDownButton.setTooltip ("Move the selected effect down one position in the chain.");

    clearButton.onClick = [this]
    {
        juce::Component::SafePointer<DrumRackEditor> safeThis (this);
        AppModalDialog::show (
            *this, "Clear all pads?",
            "This removes the samples from all pads. Use Undo to restore them.",
            AppModalDialog::Icon::Warning,
            { { "Clear All", 1, AppModalDialog::ButtonStyle::Primary },
              { "Cancel", 0, AppModalDialog::ButtonStyle::Tertiary } },
            [safeThis] (int result)
            {
                if (safeThis == nullptr || result == 0)
                    return;
                safeThis->processor.clearPads();
                safeThis->refreshPadLabels();
                safeThis->refreshPadControls();
                safeThis->refreshHistoryButtons();
            });
    };
    undoButton.onClick = [this]
    {
        if (processor.undo())
        {
            refreshPadLabels();
            refreshPadControls();
            refreshHistoryButtons();
        }
    };
    redoButton.onClick = [this]
    {
        if (processor.redo())
        {
            refreshPadLabels();
            refreshPadControls();
            refreshHistoryButtons();
        }
    };
    loadButton.onClick = [this] { chooseSample(); };
    clearSelectedButton.onClick = [this] { clearSelectedPad(); };
    effectBox.onChange = [this]
    {
        if (updatingEffectSelection)
            return;
        selectedEffect = effectBox.getSelectedId() - 1;
        refreshPadEffectButtons();
    };
    editEffectButton.onClick = [this]
    {
        if (selectedEffect >= 0 && onPadEffectEditorRequested)
            onPadEffectEditorRequested (selectedPad, selectedEffect);
    };
    removeEffectButton.onClick = [this]
    {
        if (selectedEffect >= 0 && processor.removePadEffect (selectedPad, selectedEffect))
        {
            selectedEffect = -1;
            refreshPadEffects();
            if (onPadEffectsChanged)
                onPadEffectsChanged (selectedPad);
        }
    };
    bypassEffectButton.onClick = [this]
    {
        if (selectedEffect >= 0)
        {
            processor.setPadEffectBypassed (selectedPad, selectedEffect,
                                             bypassEffectButton.getToggleState());
            refreshPadEffects();
        }
    };
    moveEffectUpButton.onClick = [this]
    {
        if (selectedEffect > 0 && processor.movePadEffect (selectedPad, selectedEffect, -1))
        {
            --selectedEffect;
            refreshPadEffects();
            if (onPadEffectsChanged)
                onPadEffectsChanged (selectedPad);
        }
    };
    moveEffectDownButton.onClick = [this]
    {
        const auto effects = processor.padEffects (selectedPad);
        if (selectedEffect >= 0 && selectedEffect + 1 < static_cast<int> (effects.size())
            && processor.movePadEffect (selectedPad, selectedEffect, 1))
        {
            ++selectedEffect;
            refreshPadEffects();
            if (onPadEffectsChanged)
                onPadEffectsChanged (selectedPad);
        }
    };

    for (int index = 0; index < DrumRackProcessor::visiblePadCount; ++index)
    {
        const int pad = DrumRackProcessor::visiblePadIndices[static_cast<std::size_t> (index)];
        auto button = std::make_unique<PadButton> (*this, pad);
        button->onClick = [this, pad]
        {
            selectPad (pad);
            processor.triggerPad (pad);
        };
        button->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (*button);
        pads[static_cast<std::size_t> (index)] = std::move (button);
    }

    gainSlider.onValueChange = [this] { applyPadSettings(); };
    pitchSlider.onValueChange = [this] { applyPadSettings(); };
    startSlider.onValueChange = [this] { applyPadSettings(); };
    endSlider.onValueChange = [this] { applyPadSettings(); };
    reverseButton.onClick = [this] { applyPadSettings(); };
    loopButton.onClick = [this] { applyPadSettings(); };
    modeBox.onChange = [this] { applyPadSettings(); };

    refreshPadLabels();
    refreshPadControls();
    refreshHistoryButtons();
    setSize (540, 334);
    addKeyListenerRecursively (*this);
    startTimerHz (30);
}

void DrumRackEditor::paint (juce::Graphics& graphics)
{
    nativePluginUi::drawChassis (graphics, getLocalBounds());
    nativePluginUi::drawHeader (graphics, headerBounds.withWidth (190),
                                "DRUM MASTER", "DRUM RACK  /  14 MIDI KEYS");
    nativePluginUi::drawWell (graphics, headerBadgeBounds);
    nativePluginUi::drawWell (graphics, padGridBounds);
    nativePluginUi::drawWell (graphics, padInfoBounds);
    nativePluginUi::drawWell (graphics, padEffectsBounds);
    nativePluginUi::drawWell (graphics, padKnobsBounds);
    nativePluginUi::drawWell (graphics, padTogglesBounds);
}

void DrumRackEditor::paintOverChildren (juce::Graphics& graphics)
{
    if (! dropCursorActive)
        return;

    const double elapsed = juce::Time::getMillisecondCounterHiRes() - dropCursorPulseStartMs;
    const float pulse = static_cast<float> (
        0.5 + 0.5 * std::sin (elapsed * 0.006));
    const float radius = 5.0f + 4.0f * pulse;
    const auto centre = dropCursorPosition;
    const auto red = theme::recording();
    graphics.setColour (red.withAlpha (0.18f + 0.16f * pulse));
    graphics.fillEllipse (centre.x - radius, centre.y - radius,
                          radius * 2.0f, radius * 2.0f);
    graphics.setColour (red.withAlpha (0.75f));
    graphics.drawEllipse (centre.x - radius, centre.y - radius,
                          radius * 2.0f, radius * 2.0f, 1.4f);
    graphics.setColour (red);
    graphics.fillEllipse (centre.x - 2.0f, centre.y - 2.0f, 4.0f, 4.0f);
}

void DrumRackEditor::resized()
{
    auto content = getLocalBounds().reduced (12);
    headerBounds = content.removeFromTop (36);
    content.removeFromTop (8);
    padGridBounds = content.removeFromLeft (196);
    content.removeFromLeft (8);
    auto right = content;
    padInfoBounds = right.removeFromTop (50);
    right.removeFromTop (6);
    padEffectsBounds = right.removeFromTop (68);
    right.removeFromTop (6);
    padKnobsBounds = right.removeFromTop (96);
    right.removeFromTop (6);
    padTogglesBounds = right;

    auto header = headerBounds;
    const int buttonY = header.getY() + 6;
    clearButton.setBounds (header.removeFromRight (44).withY (buttonY).withHeight (24));
    header.removeFromRight (4);
    redoButton.setBounds (header.removeFromRight (42).withY (buttonY).withHeight (24));
    header.removeFromRight (4);
    undoButton.setBounds (header.removeFromRight (42).withY (buttonY).withHeight (24));
    header.removeFromRight (6);
    headerBadgeBounds = header.removeFromRight (112).withY (buttonY).withHeight (24);
    selectedPadLabel.setBounds (headerBadgeBounds);

    auto info = padInfoBounds.reduced (8, 4);
    padTitle.setBounds (info.removeFromTop (16));
    info.removeFromTop (2);
    loadButton.setBounds (info.removeFromLeft (48));
    info.removeFromLeft (4);
    clearSelectedButton.setBounds (info.removeFromLeft (44));
    info.removeFromLeft (4);
    modeBox.setBounds (info);

    effectsLabel.setBounds (padEffectsBounds.getX() + 8, padEffectsBounds.getY() + 2, 54, 11);
    auto effectControls = padEffectsBounds.reduced (8, 2);
    effectControls.removeFromTop (12);
    effectBox.setBounds (effectControls.removeFromTop (20));
    effectControls.removeFromTop (4);
    auto effectButtons = effectControls.removeFromTop (22);
    const std::array<std::pair<DrumRackEffectButton*, int>, 5> effectButtonWidths {{
        { &editEffectButton, 52 }, { &removeEffectButton, 58 },
        { &bypassEffectButton, 58 }, { &moveEffectUpButton, 42 },
        { &moveEffectDownButton, 50 }
    }};
    constexpr int effectButtonGap = 4;
    constexpr int effectButtonRowWidth = 52 + 58 + 58 + 42 + 50 + effectButtonGap * 4;
    effectButtons.removeFromLeft ((effectButtons.getWidth() - effectButtonRowWidth) / 2);
    for (const auto& [button, width] : effectButtonWidths)
    {
        button->setBounds (effectButtons.removeFromLeft (width));
        effectButtons.removeFromLeft (effectButtonGap);
    }

    const std::array<std::pair<juce::Label*, ThemeKnobSlider*>, 4> knobs {{
        { &gainLabel, &gainSlider }, { &pitchLabel, &pitchSlider },
        { &startLabel, &startSlider }, { &endLabel, &endSlider }
    }};
    const std::array<juce::Label*, 4> values {
        &gainValue, &pitchValue, &startValue, &endValue
    };
    auto knobArea = padKnobsBounds.reduced (5, 4);
    const int knobCellWidth = knobArea.getWidth() / 4;
    for (std::size_t index = 0; index < knobs.size(); ++index)
    {
        const int x = knobArea.getX() + static_cast<int> (index) * knobCellWidth;
        const int width = index + 1 == knobs.size()
            ? knobArea.getRight() - x : knobCellWidth;
        auto cell = knobArea.withX (x).withWidth (width);
        knobs[index].first->setBounds (cell.removeFromTop (16));
        values[index]->setBounds (cell.removeFromBottom (17));
        knobs[index].second->setBounds (
            cell.withSizeKeepingCentre (nativePluginUi::kKnobDrum,
                                        nativePluginUi::kKnobDrum));
    }

    auto toggles = padTogglesBounds.reduced (8, 3);
    reverseButton.setBounds (toggles.removeFromLeft (92));
    toggles.removeFromLeft (6);
    loopButton.setBounds (toggles.removeFromLeft (72));

    const auto grid = padGridBounds.reduced (6);
    constexpr std::array<int, 4> rowCounts { 4, 4, 3, 3 };
    const int rowHeight = grid.getHeight() / static_cast<int> (rowCounts.size());
    int padIndex = 0;
    for (int row = 0; row < static_cast<int> (rowCounts.size()); ++row)
    {
        const int count = rowCounts[static_cast<std::size_t> (row)];
        const int gap = 4;
        const int cellWidth = (grid.getWidth() - gap * (count - 1)) / count;
        const int rowWidth = cellWidth * count + gap * (count - 1);
        const int startX = grid.getX() + (grid.getWidth() - rowWidth) / 2;
        for (int column = 0; column < count; ++column, ++padIndex)
        {
            const int pad = DrumRackProcessor::visiblePadIndices[
                static_cast<std::size_t> (padIndex)];
            pads[static_cast<std::size_t> (padIndex)]->setBounds (
                startX + column * (cellWidth + gap),
                grid.getY() + row * rowHeight + 2,
                cellWidth, rowHeight - 4);
            pads[static_cast<std::size_t> (padIndex)]->setTooltip (
                "Key " + padKeyboardKey (pad) + " - MIDI "
                    + juce::String (DrumRackProcessor::firstMidiNote + pad));
        }
    }
}

bool DrumRackEditor::isInterestedInDragSource (const SourceDetails& details)
{
    const auto file = audioFileFromDrag (details.description);
    return (file.existsAsFile() && isAudioSampleFile (file))
        || pluginIdentifierFromDrag (details.description).isNotEmpty()
        || juce::isPositiveAndBelow (padIndexFromDrag (details.description),
                                     DrumRackProcessor::numPads);
}

void DrumRackEditor::itemDragEnter (const SourceDetails& details)
{
    updateDropCursor (details.localPosition.toFloat());
    const auto description = details.description.toString();
    if (description.startsWith ("audio:"))
        previewSampleDropAtScreenPosition (
            juce::File (description.substring (6)), localPointToGlobal (details.localPosition));
    else if (description.startsWith ("plugin:"))
        previewPluginDropAtScreenPosition (localPointToGlobal (details.localPosition));
    else
        updateDropTarget (details.localPosition);
}

void DrumRackEditor::itemDragMove (const SourceDetails& details)
{
    itemDragEnter (details);
}

void DrumRackEditor::itemDragExit (const SourceDetails&)
{
    clearDropPreview();
}

void DrumRackEditor::itemDropped (const SourceDetails& details)
{
    const int padAtPosition = padAt (details.localPosition);
    const int pad = padAtPosition >= 0 ? padAtPosition : selectedPad;
    dropDescriptionOnPad (pad, details.description);
}

bool DrumRackEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return ! files.isEmpty() && isAudioSampleFile (juce::File (files[0]));
}

void DrumRackEditor::fileDragEnter (const juce::StringArray& files, int x, int y)
{
    updateDropCursor (juce::Point<float> (static_cast<float> (x), static_cast<float> (y)));
    if (files.size() == 1)
        previewSampleDropAtScreenPosition (juce::File (files[0]),
                                            localPointToGlobal (juce::Point<int> (x, y)));
    else
        updateDropTarget ({ x, y });
}

void DrumRackEditor::fileDragMove (const juce::StringArray& files, int x, int y)
{
    fileDragEnter (files, x, y);
}

void DrumRackEditor::fileDragExit (const juce::StringArray&)
{
    clearDropPreview();
}

void DrumRackEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    const int padAtPosition = padAt ({ x, y });
    const int pad = padAtPosition >= 0 ? padAtPosition : selectedPad;
    dropFilesOnPad (pad, files);
}

void DrumRackEditor::chooseSample()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Load Sample for MIDI "
            + juce::String (DrumRackProcessor::firstMidiNote + selectedPad), juce::File(),
        "*.wav;*.aif;*.aiff;*.flac;*.ogg");
    juce::Component::SafePointer<DrumRackEditor> safeThis (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                  | juce::FileBrowserComponent::canSelectFiles,
        [safeThis] (const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;
            const auto file = chooser.getResult();
            if (! file.existsAsFile())
                return;
            juce::String error;
            if (! safeThis->processor.loadPadFromFile (safeThis->selectedPad, file, error))
            {
                AppModalDialog::show (
                    *safeThis.getComponent(), "Drum Master", error, AppModalDialog::Icon::Warning,
                    { { "OK", 1, AppModalDialog::ButtonStyle::Primary } });
                return;
            }
            safeThis->refreshPadLabels();
            safeThis->refreshPadControls();
            safeThis->refreshHistoryButtons();
        });
}

void DrumRackEditor::selectPad (int pad)
{
    if (pad < 0 || pad >= DrumRackProcessor::numPads)
        return;
    selectedPad = pad;
    selectedEffect = -1;
    refreshPadLabels();
    refreshPadControls();
}

bool DrumRackEditor::keyPressed (const juce::KeyPress& key)
{
    return handleKeyPress (key, this);
}

bool DrumRackEditor::keyPressed (const juce::KeyPress& key, juce::Component* source)
{
    return handleKeyPress (key, source);
}

bool DrumRackEditor::handleKeyPress (const juce::KeyPress& key, juce::Component* source)
{
    if (key.isKeyCode (juce::KeyPress::spaceKey) && onTransportKeyPress)
        return onTransportKeyPress (key);

    if (dynamic_cast<juce::TextEditor*> (source) != nullptr
        || dynamic_cast<juce::ComboBox*> (source) != nullptr)
        return false;

    const bool command = key.getModifiers().isCtrlDown() || key.getModifiers().isCommandDown();
    const auto keyCode = static_cast<int> (juce::CharacterFunctions::toUpperCase (
        static_cast<juce::juce_wchar> (key.getKeyCode())));
    if (command && ! key.getModifiers().isAltDown()
        && (keyCode == 'Z' || keyCode == 'Y'))
    {
        const bool changed = keyCode == 'Y' || key.getModifiers().isShiftDown()
            ? processor.redo() : processor.undo();
        if (changed)
        {
            refreshPadLabels();
            refreshPadControls();
            refreshHistoryButtons();
        }
        return true;
    }

    if (key.isKeyCode (juce::KeyPress::deleteKey)
        && ! key.getModifiers().isAnyModifierKeyDown())
    {
        clearSelectedPad();
        return true;
    }

    if (! command && ! key.getModifiers().isAltDown())
    {
        const auto mapping = std::find_if (
            DrumRackProcessor::computerMidiKeyboardMap.begin(),
            DrumRackProcessor::computerMidiKeyboardMap.end(),
            [keyCode] (const auto& item) { return item.first == keyCode; });
        if (mapping != DrumRackProcessor::computerMidiKeyboardMap.end())
        {
            selectPad (mapping->second);
            processor.triggerPad (mapping->second);
            return true;
        }
    }

    return false;
}

void DrumRackEditor::addKeyListenerRecursively (juce::Component& component)
{
    component.addKeyListener (this);
    for (int index = 0; index < component.getNumChildComponents(); ++index)
        if (auto* child = component.getChildComponent (index))
            addKeyListenerRecursively (*child);
}

void DrumRackEditor::timerCallback()
{
    processor.collectRetiredPadEffects();
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto triggeredPads = processor.consumeTriggeredPads();
    bool changed = false;
    constexpr double flashDurationMs = 260.0;
    for (int pad = 0; pad < DrumRackProcessor::numPads; ++pad)
    {
        const auto mask = std::uint32_t { 1 } << pad;
        if ((triggeredPads & mask) != 0)
            padFlashUntil[static_cast<std::size_t> (pad)] = now + flashDurationMs;
        const double remaining = padFlashUntil[static_cast<std::size_t> (pad)] - now;
        const double progress = std::clamp (1.0 - remaining / flashDurationMs, 0.0, 1.0);
        const float alpha = remaining > 0.0
            ? static_cast<float> (0.72 * std::sin (progress * juce::MathConstants<double>::pi))
            : 0.0f;
        if (std::abs (padFlashAlpha[static_cast<std::size_t> (pad)] - alpha) > 0.01f)
        {
            padFlashAlpha[static_cast<std::size_t> (pad)] = alpha;
            changed = true;
        }
    }
    if (changed)
        refreshPadLabels();
    refreshHistoryButtons();
    if (dropCursorActive)
        repaint();
}

void DrumRackEditor::clearSelectedPad()
{
    processor.clearPad (selectedPad);
    refreshPadLabels();
    refreshPadControls();
    refreshHistoryButtons();
}

int DrumRackEditor::padAt (juce::Point<int> position) const
{
    for (int index = 0; index < DrumRackProcessor::visiblePadCount; ++index)
        if (pads[static_cast<std::size_t> (index)]->getBounds().contains (position))
            return DrumRackProcessor::visiblePadIndices[static_cast<std::size_t> (index)];
    return -1;
}

void DrumRackEditor::updateDropCursor (juce::Point<float> position)
{
    if (! getLocalBounds().toFloat().contains (position))
        return;

    if (! dropCursorActive)
        dropCursorPulseStartMs = juce::Time::getMillisecondCounterHiRes();
    dropCursorPosition = position;
    dropCursorActive = true;
    repaint();
}

void DrumRackEditor::updateDropCursorAtScreenPosition (juce::Point<int> screenPosition)
{
    updateDropCursor (getLocalPoint (nullptr, screenPosition).toFloat());
}

void DrumRackEditor::updateDropTarget (juce::Point<int> position)
{
    updateDropCursor (position.toFloat());
    updateDropTargetPad (padAt (position));
}

void DrumRackEditor::updateDropTargetPad (int pad)
{
    if (dropTargetPad == pad)
        return;
    dropTargetPad = pad;
    refreshPadLabels();
}

void DrumRackEditor::clearDropTargetPad (int pad)
{
    if (dropTargetPad == pad)
        clearDropPreview();
}

void DrumRackEditor::dropDescriptionOnPad (int pad, const juce::var& description)
{
    clearDropPreview();
    if (! juce::isPositiveAndBelow (pad, DrumRackProcessor::numPads))
        return;

    const int sourcePad = padIndexFromDrag (description);
    if (sourcePad >= 0)
    {
        if (processor.swapPads (sourcePad, pad))
        {
            refreshPadLabels();
            if (selectedPad == sourcePad || selectedPad == pad)
                refreshPadControls();
            refreshHistoryButtons();
        }
        return;
    }

    const auto pluginIdentifier = pluginIdentifierFromDrag (description);
    if (pluginIdentifier.isNotEmpty() && onPadEffectRequested)
    {
        onPadEffectRequested (pad, pluginIdentifier);
        return;
    }

    const auto file = audioFileFromDrag (description);
    if (file.existsAsFile())
        loadSampleIntoPad (pad, file);
}

void DrumRackEditor::dropFilesOnPad (int pad, const juce::StringArray& files)
{
    clearDropPreview();
    if (juce::isPositiveAndBelow (pad, DrumRackProcessor::numPads)
        && ! files.isEmpty())
        loadSampleIntoPad (pad, juce::File (files[0]));
}

bool DrumRackEditor::loadSampleIntoPad (int pad, const juce::File& file)
{
    juce::String error;
    if (! processor.loadPadFromFile (pad, file, error))
    {
        AppModalDialog::show (
            *this, "Drum Master", error, AppModalDialog::Icon::Warning,
            { { "OK", 1, AppModalDialog::ButtonStyle::Primary } });
        refreshPadLabels();
        return false;
    }

    refreshPadLabels();
    refreshHistoryButtons();
    if (pad == selectedPad)
        refreshPadControls();
    return true;
}

bool DrumRackEditor::dropSampleAtScreenPosition (const juce::File& file,
                                                  juce::Point<int> screenPosition)
{
    if (! getScreenBounds().contains (screenPosition))
        return false;

    const int pad = padAt (getLocalPoint (nullptr, screenPosition));
    clearDropPreview();
    selectPad (pad >= 0 ? pad : selectedPad);
    if (! isAudioSampleFile (file))
    {
        const auto error = processor.sampleFileLoadError (file);
        AppModalDialog::show (
            *this, "Drum Master", error, AppModalDialog::Icon::Warning,
            { { "OK", 1, AppModalDialog::ButtonStyle::Primary } });
        return true;
    }
    loadSampleIntoPad (selectedPad, file);
    return true;
}

bool DrumRackEditor::previewSampleDropAtScreenPosition (
    const juce::File& file, juce::Point<int> screenPosition)
{
    if (! getScreenBounds().contains (screenPosition))
    {
        clearDropPreview();
        return false;
    }

    updateDropCursorAtScreenPosition (screenPosition);
    const auto path = file.getFullPathName();
    const bool sampleChanged = dropPreviewFile != path;
    if (sampleChanged)
    {
        dropPreviewFile = path;
        dropPreviewError = processor.sampleFileLoadError (file);
    }
    const int pad = padAt (getLocalPoint (nullptr, screenPosition));
    const int targetPad = pad >= 0 ? pad : selectedPad;
    if (targetPad != dropTargetPad)
        updateDropTargetPad (targetPad);
    for (int index = 0; index < DrumRackProcessor::visiblePadCount; ++index)
    {
        const int padIndex = DrumRackProcessor::visiblePadIndices[static_cast<std::size_t> (index)];
        pads[static_cast<std::size_t> (index)]->setTooltip (
            padIndex == dropTargetPad ? dropPreviewError : juce::String());
    }
    if (! dropPreviewError.isEmpty())
    {
        padTitle.setText ("Cannot drop: " + dropPreviewError, juce::dontSendNotification);
        padTitle.setTooltip (dropPreviewError);
    }
    else
    {
        refreshPadInspectorText();
    }
    if (sampleChanged && targetPad == dropTargetPad)
        refreshPadLabels();
    return true;
}

bool DrumRackEditor::previewPluginDropAtScreenPosition (juce::Point<int> screenPosition)
{
    if (! getScreenBounds().contains (screenPosition))
    {
        clearDropPreview();
        return false;
    }

    updateDropCursorAtScreenPosition (screenPosition);
    dropPreviewFile.clear();
    dropPreviewError.clear();
    const int pad = padAt (getLocalPoint (nullptr, screenPosition));
    updateDropTargetPad (pad >= 0 ? pad : selectedPad);
    refreshPadLabels();
    return true;
}

void DrumRackEditor::clearDropPreview()
{
    const bool hadCursor = dropCursorActive;
    dropCursorActive = false;
    if (dropPreviewFile.isEmpty() && dropTargetPad < 0 && dropPreviewError.isEmpty()
        && ! hadCursor)
        return;
    dropPreviewFile.clear();
    dropPreviewError.clear();
    updateDropTargetPad (-1);
    for (auto& padButton : pads)
        if (padButton != nullptr)
            padButton->setTooltip ({});
    refreshPadLabels();
    refreshPadInspectorText();
    repaint();
}

bool DrumRackEditor::dropPluginAtScreenPosition (const juce::String& identifier,
                                                  juce::Point<int> screenPosition)
{
    if (! getScreenBounds().contains (screenPosition) || identifier.isEmpty()
        || ! onPadEffectRequested)
        return false;

    const int pad = padAt (getLocalPoint (nullptr, screenPosition));
    clearDropPreview();
    selectPad (pad >= 0 ? pad : selectedPad);
    onPadEffectRequested (selectedPad, identifier);
    return true;
}

juce::String DrumRackEditor::padKeyboardKey (int pad) const
{
    if (pad < 0 || pad >= DrumRackProcessor::numPads)
        return {};
    const auto mapping = std::find_if (
        DrumRackProcessor::computerMidiKeyboardMap.begin(),
        DrumRackProcessor::computerMidiKeyboardMap.end(),
        [pad] (const auto& item) { return item.second == pad; });
    return mapping == DrumRackProcessor::computerMidiKeyboardMap.end()
        ? juce::String()
        : juce::String::charToString (static_cast<juce::juce_wchar> (mapping->first));
}

void DrumRackEditor::refreshPadLabels()
{
    for (int index = 0; index < DrumRackProcessor::visiblePadCount; ++index)
    {
        const int pad = DrumRackProcessor::visiblePadIndices[static_cast<std::size_t> (index)];
        auto* button = pads[static_cast<std::size_t> (index)].get();
        const bool hasSample = processor.padSampleLength (pad) > 0;
        const auto sampleName = hasSample ? processor.padName (pad) : juce::String ("Empty");
        const bool sharp = isSharpPad (pad);
        button->setContent (padKeyboardKey (pad), sampleName, hasSample, sharp,
                            pad == selectedPad,
                            padFlashAlpha[static_cast<std::size_t> (pad)],
                            pad == dropTargetPad, dropPreviewError.isEmpty());
    }
}

void DrumRackEditor::refreshPadControls()
{
    const auto settings = processor.padSettings (selectedPad);
    const int sampleLength = processor.padSampleLength (selectedPad);
    refreshPadInspectorText();
    gainSlider.setValue (settings.gain, juce::dontSendNotification);
    pitchSlider.setValue (settings.pitchSemitones, juce::dontSendNotification);
    startSlider.setValue (sampleLength > 0
        ? 1000.0 * settings.startSample / sampleLength : 0.0, juce::dontSendNotification);
    endSlider.setValue (sampleLength > 0
        ? 1000.0 * (settings.endSample > 0 ? settings.endSample : sampleLength) / sampleLength
        : 1000.0, juce::dontSendNotification);
    reverseButton.setToggleState (settings.reverse, juce::dontSendNotification);
    loopButton.setToggleState (settings.loop, juce::dontSendNotification);
    loopButton.setEnabled (settings.mode == DrumRackProcessor::PlaybackMode::Classic);
    modeBox.setSelectedId (settings.mode == DrumRackProcessor::PlaybackMode::Classic ? 2 : 1,
                           juce::dontSendNotification);
    clearSelectedButton.setEnabled (sampleLength > 0);
    updatePadValueLabels();
    refreshPadEffects (true);
}

void DrumRackEditor::refreshPadInspectorText()
{
    const auto key = padKeyboardKey (selectedPad);
    const auto midiNote = juce::String (DrumRackProcessor::firstMidiNote + selectedPad);
    const auto sampleName = processor.padSampleLength (selectedPad) > 0
        ? processor.padName (selectedPad) : juce::String ("Empty");
    const auto padIdentity = "KEY " + key + " - MIDI " + midiNote;
    const auto inspectorText = "Selected pad: " + key + " - MIDI " + midiNote
                             + " - " + sampleName;
    selectedPadLabel.setText (padIdentity, juce::dontSendNotification);
    padTitle.setText (inspectorText, juce::dontSendNotification);
    padTitle.setTooltip (inspectorText);
}

void DrumRackEditor::updatePadValueLabels()
{
    const auto gain = gainSlider.getValue();
    gainValue.setText (gain > 0.000001
        ? juce::String (juce::Decibels::gainToDecibels (gain), 1) + " dB"
        : "-inf dB", juce::dontSendNotification);
    pitchValue.setText (juce::String (static_cast<int> (std::lround (pitchSlider.getValue())))
                            + " st", juce::dontSendNotification);
    startValue.setText (juce::String (startSlider.getValue() * 0.1, 0) + "%",
                        juce::dontSendNotification);
    endValue.setText (juce::String (endSlider.getValue() * 0.1, 0) + "%",
                      juce::dontSendNotification);
}

void DrumRackEditor::refreshPadEffects (bool selectLast)
{
    const auto effects = processor.padEffects (selectedPad);
    const int previousSelection = selectedEffect;
    updatingEffectSelection = true;
    effectBox.clear (juce::dontSendNotification);
    for (int index = 0; index < static_cast<int> (effects.size()); ++index)
        effectBox.addItem (juce::String (index + 1) + ": "
                               + effects[static_cast<std::size_t> (index)].name
                               + (effects[static_cast<std::size_t> (index)].bypassed
                                      ? " (bypass)" : ""),
                           index + 1);
    selectedEffect = effects.empty() ? -1
        : selectLast || previousSelection < 0 || previousSelection >= static_cast<int> (effects.size())
            ? static_cast<int> (effects.size()) - 1 : previousSelection;
    effectBox.setSelectedId (selectedEffect + 1, juce::dontSendNotification);
    updatingEffectSelection = false;
    refreshPadEffectButtons();
}

void DrumRackEditor::refreshPadEffectButtons()
{
    const auto effects = processor.padEffects (selectedPad);
    const bool validSelection = selectedEffect >= 0
        && selectedEffect < static_cast<int> (effects.size());
    editEffectButton.setEnabled (validSelection);
    removeEffectButton.setEnabled (validSelection);
    bypassEffectButton.setEnabled (validSelection);
    moveEffectUpButton.setEnabled (validSelection && selectedEffect > 0);
    moveEffectDownButton.setEnabled (validSelection
        && selectedEffect + 1 < static_cast<int> (effects.size()));
    if (validSelection)
    {
        const bool bypassed = effects[static_cast<std::size_t> (selectedEffect)].bypassed;
        bypassEffectButton.setToggleState (bypassed, juce::dontSendNotification);
        bypassEffectButton.setButtonText (bypassed ? "Enable" : "Bypass");
    }
}

void DrumRackEditor::refreshHistoryButtons()
{
    undoButton.setEnabled (processor.canUndo());
    redoButton.setEnabled (processor.canRedo());
}

void DrumRackEditor::applyPadSettings()
{
    auto settings = processor.padSettings (selectedPad);
    settings.gain = static_cast<float> (gainSlider.getValue());
    settings.pitchSemitones = static_cast<int> (std::lround (pitchSlider.getValue()));
    settings.reverse = reverseButton.getToggleState();
    settings.loop = loopButton.getToggleState();
    settings.mode = modeBox.getSelectedId() == 2 ? DrumRackProcessor::PlaybackMode::Classic
                                                  : DrumRackProcessor::PlaybackMode::OneShot;

    const int sampleLength = processor.padSampleLength (selectedPad);
    if (sampleLength > 0)
    {
        settings.startSample = std::clamp (static_cast<int> (std::lround (
            startSlider.getValue() * sampleLength / 1000.0)), 0, sampleLength - 1);
        settings.endSample = std::clamp (static_cast<int> (std::lround (
            endSlider.getValue() * sampleLength / 1000.0)), settings.startSample + 1, sampleLength);
    }
    processor.setPadSettings (selectedPad, settings);
    loopButton.setEnabled (settings.mode == DrumRackProcessor::PlaybackMode::Classic);
    updatePadValueLabels();
}
