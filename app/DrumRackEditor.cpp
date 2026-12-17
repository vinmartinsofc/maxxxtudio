#include "DrumRackEditor.h"
#include "AppModalDialog.h"
#include "Fonts.h"
#include "MxAssets.h"
#include "MxLayoutTokens.h"
#include "MxSkin.h"
#include "MxSkinManager.h"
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

class DrumRackEditor::PadButton final : public juce::TextButton,
                                        public juce::DragAndDropTarget,
                                        public juce::FileDragAndDropTarget,
                                        private juce::ChangeListener
{
public:
    PadButton (DrumRackEditor& ownerToUse, int padToUse)
        : owner (ownerToUse), pad (padToUse), skin (mx::MxSkin::current())
    {
        mx::MxSkinManager::getInstance().addChangeListener (this);
    }

    ~PadButton() override
    {
        mx::MxSkinManager::getInstance().removeChangeListener (this);
    }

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
        dropTarget = isDropTarget;
        dropAllowed = isDropAllowed;
        setName ("Drum pad " + this->key);
        repaint();
    }

    void paintButton (juce::Graphics& graphics, bool mouseOver, bool isButtonDown) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
        constexpr float cornerRadius = 6.0f;
        const auto activePulse = juce::jlimit (0.0f, 1.0f, isButtonDown ? 1.0f : triggerAlpha);
        const auto topColour = ! isEnabled()
            ? skin.panelBottom.darker (0.12f)
            : isButtonDown
                ? skin.panelBottom
                : hasSample
                    ? skin.sectionGradientTop.brighter (mouseOver ? 0.14f : 0.06f)
                    : skin.meterWell.brighter (mouseOver ? 0.12f : 0.05f);
        const auto bottomColour = ! isEnabled()
            ? skin.meterWell
            : hasSample
                ? skin.sectionGradientBottom.brighter (mouseOver ? 0.08f : 0.02f)
                : skin.panelBottom.darker (mouseOver ? 0.0f : 0.06f);

        graphics.setGradientFill (juce::ColourGradient (
            topColour, bounds.getX(), bounds.getY(),
            bottomColour, bounds.getX(), bounds.getBottom(), false));
        graphics.fillRoundedRectangle (bounds, cornerRadius);

        if (sharp)
        {
            graphics.setColour (skin.windowBackground.withAlpha (0.20f));
            graphics.fillRoundedRectangle (bounds, cornerRadius);
        }

        if (selected || activePulse > 0.0f)
        {
            const auto tintAlpha = selected ? 0.08f : 0.0f;
            graphics.setColour (skin.accent.withAlpha (tintAlpha + 0.16f * activePulse));
            graphics.fillRoundedRectangle (bounds, cornerRadius);
        }

        graphics.setColour (skin.plateTopHighlight.withAlpha (isEnabled() ? 0.65f : 0.25f));
        graphics.drawLine (bounds.getX() + cornerRadius, bounds.getY() + 0.75f,
                           bounds.getRight() - cornerRadius, bounds.getY() + 0.75f, 1.0f);

        const auto borderColour = ! isEnabled() ? skin.pillInactiveBorder.withAlpha (0.45f)
            : selected || activePulse > 0.05f ? skin.accent.withAlpha (0.85f + 0.15f * activePulse)
            : mouseOver ? skin.textSecondary.withAlpha (0.45f)
            : hasSample ? skin.pillInactiveBorder.brighter (0.14f)
                        : skin.pillInactiveBorder;
        graphics.setColour (borderColour);
        graphics.drawRoundedRectangle (
            bounds.reduced (0.5f), cornerRadius,
            (selected || activePulse > 0.05f) ? 1.4f : 1.0f);

        if (dropTarget)
        {
            graphics.setColour ((dropAllowed ? skin.accent : skin.accentWarning)
                                    .withAlpha (0.78f));
            graphics.drawRoundedRectangle (bounds.reduced (1.5f), cornerRadius - 0.5f, 1.4f);
        }

        constexpr float ledSize = 5.5f;
        const juce::Rectangle<float> ledBounds (
            bounds.getRight() - 12.5f, bounds.getY() + 6.5f, ledSize, ledSize);
        if (hasSample && isEnabled())
        {
            graphics.setColour (skin.accentActive.withAlpha (0.26f));
            graphics.fillEllipse (ledBounds.expanded (2.5f));
            graphics.setColour (skin.accentActive);
            graphics.fillEllipse (ledBounds);
        }
        else
        {
            graphics.setColour (skin.grooveDark);
            graphics.fillEllipse (ledBounds);
            graphics.setColour (skin.pillInactiveBorder);
            graphics.drawEllipse (ledBounds, 0.75f);
        }

        graphics.setColour (skin.textPrimary.withAlpha (isEnabled() ? 1.0f : 0.42f));
        graphics.setFont (juce::Font (Fonts::label (mx::MxLayoutTokens::labelFontSize))
                              .withStyle (juce::Font::bold));
        graphics.drawText (key, juce::Rectangle<float> (bounds.getX() + 6.0f,
                           bounds.getY() + 4.0f, bounds.getWidth() - 22.0f, 15.0f),
                           juce::Justification::centredLeft, true);

        const auto sampleBounds = juce::Rectangle<float> (
            bounds.getX() + 6.0f, bounds.getBottom() - 20.0f,
            bounds.getWidth() - 12.0f, 13.0f);
        const auto sampleFont = juce::Font (Fonts::label (Fonts::TextTokens::minimumText));
        graphics.setColour (skin.textSecondary.withAlpha (isEnabled() ? 1.0f : 0.42f));
        graphics.setFont (sampleFont);
        graphics.drawText (elideSampleName (sample, sampleFont, sampleBounds.getWidth()),
                           sampleBounds, juce::Justification::centredLeft, true);
    }

    void resized() override { rebuildCaches(); }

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
    static juce::String elideSampleName (juce::String text, const juce::Font& font,
                                         float maxWidth)
    {
        const auto original = text;
        while (text.isNotEmpty()
               && juce::GlyphArrangement::getStringWidthInt (font, text + "...") > maxWidth)
            text = text.substring (0, text.length() - 1);
        return text.length() == original.length() ? original : text + "...";
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        skin = mx::MxSkin::current (getWidth(), getHeight(), getDesktopScaleFactor());
        repaint();
    }

    void rebuildCaches() {}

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
    bool dropTarget = false, dragStarted = false;
    float triggerAlpha = 0.0f;
    bool dropAllowed = true;
    mx::MxSkin skin;
};

DrumRackEditor::Body::Body (DrumRackEditor& editor) : owner (editor) {}

void DrumRackEditor::Body::resized()
{
    owner.resizedBody();
}

DrumRackEditor::~DrumRackEditor() = default;

DrumRackEditor::DrumRackEditor (DrumRackProcessor& owner)
    : juce::AudioProcessorEditor (owner),
      processor (owner),
      body (*this),
      shell ("Drum Master", "15-PAD SAMPLER", mx::MxSizeClass::M)
{
    setResizable (false, false);
    body.setName ("drum_master_body");
    padPanel.setName ("drum_pad_panel");
    inspectorPanel.setName ("drum_pad_inspector");
    shell.setPresetControlsVisible (false);
    shell.setResetControlVisible (false);
    shell.setSkin (mx::MxSkin::current());
    shell.addExtraAction (keyButton, 116);
    shell.addExtraAction (undoButton, 48);
    shell.addExtraAction (redoButton, 48);
    shell.addExtraAction (clearButton, 52);
    shell.setBody (body);
    addAndMakeVisible (shell);
    setSize (mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M).x,
             mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M).y);

    body.addChildComponent (padPanel);
    padPanel.setVisible (true);
    body.addChildComponent (inspectorPanel);
    inspectorPanel.setVisible (true);
    inspectorPanel.addChildComponent (effectsSection);
    effectsSection.setVisible (true);

    const auto addPanelChild = [] (juce::Component& parent, juce::Component& child)
    {
        parent.addChildComponent (child);
        child.setVisible (true);
    };

    addPanelChild (inspectorPanel, padTitle);
    addPanelChild (inspectorPanel, loadButton);
    addPanelChild (inspectorPanel, clearSelectedButton);
    addPanelChild (inspectorPanel, modeBox);
    addPanelChild (inspectorPanel, effectsLabel);
    addPanelChild (inspectorPanel, effectBox);
    for (auto* button : { &editEffectButton, &removeEffectButton, &bypassEffectButton,
                          &moveEffectUpButton, &moveEffectDownButton })
        addPanelChild (inspectorPanel, *button);
    for (auto* control : { &gainSlider, &pitchSlider, &startSlider, &endSlider })
        addPanelChild (inspectorPanel, *control);
    addPanelChild (inspectorPanel, reverseButton);
    addPanelChild (inspectorPanel, loopButton);

    padTitle.setTransparentBackground (true);
    padTitle.setTextRole (mx::MxValueField::TextRole::Primary);
    padTitle.setFont (juce::Font (Fonts::label (mx::MxLayoutTokens::labelFontSize))
                          .withStyle (juce::Font::bold));
    padTitle.setJustificationType (juce::Justification::centredLeft);
    effectsLabel.setTransparentBackground (true);
    effectsLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
    effectsLabel.setFont (juce::Font (Fonts::label (mx::MxLayoutTokens::groupLabelHeight)));
    keyButton.setActionStyle (true);
    keyButton.setPluginStandardStyle (true);
    keyButton.setEnabled (false);

    modeBox.addItem ("One-Shot", 1);
    modeBox.addItem ("Classic", 2);
    modeBox.getComboBox().setTooltip (
        "One-Shot ignores note-off; Classic can sustain loops while the note is held.");
    const std::array<mx::MxButton*, 10> buttons {{
        &clearButton, &undoButton, &redoButton, &loadButton, &clearSelectedButton,
        &editEffectButton, &removeEffectButton, &bypassEffectButton,
        &moveEffectUpButton, &moveEffectDownButton
    }};
    for (auto* button : buttons)
    {
        button->setActionStyle (true);
        button->setPluginStandardStyle (true);
    }
    bypassEffectButton.setClickingTogglesState (true);
    moveEffectUpButton.setTooltip ("Move the selected effect up one position in the chain.");
    moveEffectDownButton.setTooltip ("Move the selected effect down one position in the chain.");
    reverseButton.setName ("reverse");
    loopButton.setName ("loop");
    reverseButton.setPairLeftAligned (true);
    loopButton.setPairLeftAligned (true);

    gainSlider.getSlider().setRange (0.0, 4.0, 0.01);
    pitchSlider.getSlider().setRange (-48.0, 48.0, 1.0);
    startSlider.getSlider().setRange (0.0, 1000.0, 1.0);
    endSlider.getSlider().setRange (0.0, 1000.0, 1.0);
    gainSlider.getSlider().setDoubleClickReturnValue (true, 1.0);
    pitchSlider.getSlider().setDoubleClickReturnValue (true, 0.0);
    startSlider.getSlider().setDoubleClickReturnValue (true, 0.0);
    endSlider.getSlider().setDoubleClickReturnValue (true, 1000.0);
    gainSlider.setValueTextOverride ([] (double value)
    {
        return value > 0.000001
            ? juce::String (juce::Decibels::gainToDecibels (value), 1) + " dB"
            : juce::String ("-inf dB");
    });
    pitchSlider.setValueTextOverride ([] (double value)
    {
        return juce::String (static_cast<int> (std::lround (value))) + " st";
    });
    for (auto* control : { &startSlider, &endSlider })
        control->setValueTextOverride ([] (double value)
        {
            return juce::String (juce::roundToInt (value)) + "%";
        });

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
    effectBox.getComboBox().onChange = [this]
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
        addPanelChild (padPanel, *button);
        pads[static_cast<std::size_t> (index)] = std::move (button);
    }

    gainSlider.onValueChange = [this] { applyPadSettings(); };
    pitchSlider.onValueChange = [this] { applyPadSettings(); };
    startSlider.onValueChange = [this] { applyPadSettings(); };
    endSlider.onValueChange = [this] { applyPadSettings(); };
    reverseButton.onStateChange = [this] (bool) { applyPadSettings(); };
    loopButton.onStateChange = [this] (bool) { applyPadSettings(); };
    modeBox.getComboBox().onChange = [this] { applyPadSettings(); };

    refreshPadLabels();
    refreshPadControls();
    refreshHistoryButtons();
    resizedBody();
    addKeyListenerRecursively (*this);
    startTimerHz (30);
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
    const auto skin = mx::MxSkin::current();
    const auto accent = skin.accentClip;
    graphics.setColour (accent.withAlpha (0.18f + 0.16f * pulse));
    graphics.fillEllipse (centre.x - radius, centre.y - radius,
                          radius * 2.0f, radius * 2.0f);
    graphics.setColour (accent.withAlpha (0.75f));
    graphics.drawEllipse (centre.x - radius, centre.y - radius,
                          radius * 2.0f, radius * 2.0f, 1.4f);
    graphics.setColour (accent);
    graphics.fillEllipse (centre.x - 2.0f, centre.y - 2.0f, 4.0f, 4.0f);
}

void DrumRackEditor::resized()
{
    shell.setBounds (getLocalBounds());
}

void DrumRackEditor::resizedBody()
{
    auto content = body.getLocalBounds().reduced (4);
    constexpr int panelGap = 8;
    const int padWidth = juce::jlimit (
        258, 284, (content.getWidth() - panelGap) * 46 / 100);
    padPanel.setBounds (content.removeFromLeft (padWidth));
    content.removeFromLeft (panelGap);
    inspectorPanel.setBounds (content);

    auto grid = padPanel.getLocalBounds().reduced (8);
    constexpr std::array<int, 4> rowCounts { 4, 4, 3, 3 };
    constexpr int columnsPerPad = 4;
    constexpr int padGap = 4;
    const int uniformPadWidth = (grid.getWidth() - padGap * (columnsPerPad - 1))
                              / columnsPerPad;
    const int rowHeight = grid.getHeight() / static_cast<int> (rowCounts.size());
    int padIndex = 0;
    for (int row = 0; row < static_cast<int> (rowCounts.size()); ++row)
    {
        const int count = rowCounts[static_cast<std::size_t> (row)];
        const int rowWidth = uniformPadWidth * count + padGap * (count - 1);
        const int startX = grid.getX() + (grid.getWidth() - rowWidth) / 2;
        for (int column = 0; column < count; ++column, ++padIndex)
        {
            const int pad = DrumRackProcessor::visiblePadIndices[
                static_cast<std::size_t> (padIndex)];
            auto* padButton = pads[static_cast<std::size_t> (padIndex)].get();
            if (padButton == nullptr)
                continue;
            padButton->setBounds (
                startX + column * (uniformPadWidth + padGap),
                grid.getY() + row * rowHeight + 2, uniformPadWidth, rowHeight - 4);
            padButton->setTooltip (
                "Pad " + juce::String (displayPadNumber (pad))
                    + " - Key " + padKeyboardKey (pad));
        }
    }

    auto inspector = inspectorPanel.getLocalBounds().reduced (8, 6);
    padTitle.setBounds (inspector.removeFromTop (18));
    inspector.removeFromTop (3);
    auto selectedControls = inspector.removeFromTop (24);
    loadButton.setBounds (selectedControls.removeFromLeft (48));
    selectedControls.removeFromLeft (4);
    clearSelectedButton.setBounds (selectedControls.removeFromLeft (48));
    selectedControls.removeFromLeft (4);
    modeBox.setBounds (selectedControls);

    inspector.removeFromTop (6);
    const int effectsTop = inspector.getY();
    effectsLabel.setBounds (inspector.removeFromTop (13));
    inspector.removeFromTop (2);
    effectBox.setBounds (inspector.removeFromTop (22));
    inspector.removeFromTop (4);
    auto effectButtons = inspector.removeFromTop (22);
    const std::array<std::pair<mx::MxButton*, int>, 5> effectButtonWidths {{
        { &editEffectButton, 46 }, { &removeEffectButton, 50 },
        { &bypassEffectButton, 54 }, { &moveEffectUpButton, 38 },
        { &moveEffectDownButton, 44 }
    }};
    constexpr int effectButtonGap = 3;
    constexpr int effectButtonRowWidth = 46 + 50 + 54 + 38 + 44 + effectButtonGap * 4;
    effectButtons.removeFromLeft (juce::jmax (
        0, (effectButtons.getWidth() - effectButtonRowWidth) / 2));
    for (const auto& [button, width] : effectButtonWidths)
    {
        button->setBounds (effectButtons.removeFromLeft (width));
        effectButtons.removeFromLeft (effectButtonGap);
    }
    effectsSection.setBounds (0, effectsTop - 2, inspectorPanel.getWidth(),
                              13 + 2 + 22 + 4 + 22 + 4);

    inspector.removeFromTop (6);
    const auto knobHeight = gainSlider.getPreferredHeight();
    auto knobRow = inspector.removeFromTop (knobHeight);
    const int knobCellWidth = knobRow.getWidth() / 4;
    const std::array<mx::MxLavaKnobControl*, 4> knobs {
        &gainSlider, &pitchSlider, &startSlider, &endSlider
    };
    for (std::size_t index = 0; index < knobs.size(); ++index)
    {
        const int x = knobRow.getX() + static_cast<int> (index) * knobCellWidth;
        const int width = index + 1 == knobs.size()
            ? knobRow.getRight() - x : knobCellWidth;
        knobs[index]->setBounds (x, knobRow.getY(), width, knobHeight);
    }

    inspector.removeFromTop (3);
    auto toggles = inspector.removeFromTop (26);
    reverseButton.setBounds (toggles.removeFromLeft (132));
    toggles.removeFromLeft (10);
    loopButton.setBounds (toggles.removeFromLeft (100));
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
        "Load Sample for Pad " + juce::String (displayPadNumber (selectedPad)), juce::File(),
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
    bool sampleMetadataChanged = false;
    bool selectedPadMetadataChanged = false;
    constexpr double flashDurationMs = 260.0;
    for (int pad = 0; pad < DrumRackProcessor::numPads; ++pad)
    {
        const auto idx = static_cast<std::size_t> (pad);
        const int currentLength = processor.padSampleLength (pad);
        const auto currentName = processor.padName (pad);
        if (! knownPadStateInitialised
            || knownPadSampleLengths[idx] != currentLength
            || knownPadNames[idx] != currentName)
        {
            if (knownPadStateInitialised)
            {
                sampleMetadataChanged = true;
                if (pad == selectedPad)
                    selectedPadMetadataChanged = true;
            }
            knownPadSampleLengths[idx] = currentLength;
            knownPadNames[idx] = currentName;
        }
        const auto mask = std::uint32_t { 1 } << pad;
        if ((triggeredPads & mask) != 0)
            padFlashUntil[idx] = now + flashDurationMs;
        const double remaining = padFlashUntil[idx] - now;
        const double progress = std::clamp (1.0 - remaining / flashDurationMs, 0.0, 1.0);
        const float alpha = remaining > 0.0
            ? static_cast<float> (0.72 * std::sin (progress * juce::MathConstants<double>::pi))
            : 0.0f;
        if (std::abs (padFlashAlpha[idx] - alpha) > 0.01f)
        {
            padFlashAlpha[idx] = alpha;
            changed = true;
        }
    }
    knownPadStateInitialised = true;
    if (selectedPadMetadataChanged)
        refreshPadControls();
    if (changed || sampleMetadataChanged)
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
    {
        const auto* pad = pads[static_cast<std::size_t> (index)].get();
        const auto padBounds = getLocalArea (pad->getParentComponent(), pad->getBounds());
        if (padBounds.contains (position))
            return DrumRackProcessor::visiblePadIndices[static_cast<std::size_t> (index)];
    }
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

int DrumRackEditor::displayPadNumber (int pad) const
{
    const auto found = std::find (DrumRackProcessor::visiblePadIndices.begin(),
                                  DrumRackProcessor::visiblePadIndices.end(), pad);
    return found == DrumRackProcessor::visiblePadIndices.end()
        ? pad + 1
        : static_cast<int> (std::distance (
              DrumRackProcessor::visiblePadIndices.begin(), found)) + 1;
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
    gainSlider.getSlider().setValue (settings.gain, juce::dontSendNotification);
    pitchSlider.getSlider().setValue (settings.pitchSemitones, juce::dontSendNotification);
    startSlider.getSlider().setValue (sampleLength > 0
        ? 1000.0 * settings.startSample / sampleLength : 0.0, juce::dontSendNotification);
    endSlider.getSlider().setValue (sampleLength > 0
        ? 1000.0 * (settings.endSample > 0 ? settings.endSample : sampleLength) / sampleLength
        : 1000.0, juce::dontSendNotification);
    for (auto* control : { &gainSlider, &pitchSlider, &startSlider, &endSlider })
    {
        control->getSlider().setName ("pad_" + juce::String (selectedPad + 1)
            + (control == &gainSlider ? "_volume"
               : control == &pitchSlider ? "_transpose"
               : control == &startSlider ? "_start" : "_end"));
        control->refreshValue();
    }
    reverseButton.setToggleState (settings.reverse, juce::dontSendNotification);
    loopButton.setToggleState (settings.loop, juce::dontSendNotification);
    loopButton.setToggleEnabled (settings.mode == DrumRackProcessor::PlaybackMode::Classic);
    modeBox.setSelectedId (settings.mode == DrumRackProcessor::PlaybackMode::Classic ? 2 : 1,
                           juce::dontSendNotification);
    clearSelectedButton.setEnabled (sampleLength > 0);
    updatePadValueLabels();
    refreshPadEffects (true);
}

void DrumRackEditor::refreshPadInspectorText()
{
    const auto key = padKeyboardKey (selectedPad);
    const auto padNumber = juce::String (displayPadNumber (selectedPad));
    keyButton.setButtonText ("PAD " + padNumber + " - KEY " + key);
    padTitle.setText ({}, juce::dontSendNotification);
    padTitle.setTooltip ({});
}

void DrumRackEditor::updatePadValueLabels()
{
    for (auto* control : { &gainSlider, &pitchSlider, &startSlider, &endSlider })
        control->refreshValue();
}

void DrumRackEditor::refreshPadEffects (bool selectLast)
{
    const auto effects = processor.padEffects (selectedPad);
    const int previousSelection = selectedEffect;
    updatingEffectSelection = true;
    effectBox.clear();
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
    settings.gain = static_cast<float> (gainSlider.getSlider().getValue());
    settings.pitchSemitones = static_cast<int> (
        std::lround (pitchSlider.getSlider().getValue()));
    settings.reverse = reverseButton.getToggleState();
    settings.loop = loopButton.getToggleState();
    settings.mode = modeBox.getSelectedId() == 2 ? DrumRackProcessor::PlaybackMode::Classic
                                                  : DrumRackProcessor::PlaybackMode::OneShot;

    const int sampleLength = processor.padSampleLength (selectedPad);
    if (sampleLength > 0)
    {
        settings.startSample = std::clamp (static_cast<int> (std::lround (
            startSlider.getSlider().getValue() * sampleLength / 1000.0)), 0, sampleLength - 1);
        settings.endSample = std::clamp (static_cast<int> (std::lround (
            endSlider.getSlider().getValue() * sampleLength / 1000.0)),
            settings.startSample + 1, sampleLength);
    }
    processor.setPadSettings (selectedPad, settings);
    loopButton.setToggleEnabled (settings.mode == DrumRackProcessor::PlaybackMode::Classic);
    updatePadValueLabels();
}
