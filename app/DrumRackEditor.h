#pragma once

#include "DrumRackProcessor.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxLavaKnobControl.h"
#include "MxPanel.h"
#include "MxPluginShell.h"
#include "MxToggle.h"
#include "MxValueField.h"

class DrumRackEditor final : public juce::AudioProcessorEditor,
                             public juce::DragAndDropContainer,
                             public juce::DragAndDropTarget,
                             public juce::FileDragAndDropTarget,
                             private juce::KeyListener,
                             private juce::Timer
{
public:
    explicit DrumRackEditor (DrumRackProcessor&);
    ~DrumRackEditor() override;

    std::function<bool (const juce::KeyPress&)> onTransportKeyPress;
    std::function<void (int, const juce::String&)> onPadEffectRequested;
    std::function<void (int, int)> onPadEffectEditorRequested;
    std::function<void (int)> onPadEffectsChanged;

    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void refreshPadEffects (bool selectLast = false);
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int x, int y) override;
    void fileDragMove (const juce::StringArray&, int x, int y) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;
    bool previewSampleDropAtScreenPosition (const juce::File&, juce::Point<int> screenPosition);
    bool previewPluginDropAtScreenPosition (juce::Point<int> screenPosition);
    void clearDropPreview();
    bool dropSampleAtScreenPosition (const juce::File&, juce::Point<int> screenPosition);
    bool dropPluginAtScreenPosition (const juce::String&, juce::Point<int> screenPosition);

private:
    class PadButton;
    class Body final : public juce::Component
    {
    public:
        explicit Body (DrumRackEditor&);
        void resized() override;

    private:
        DrumRackEditor& owner;
    };
    void chooseSample();
    void selectPad (int pad);
    int displayPadNumber (int pad) const;
    int padAt (juce::Point<int> position) const;
    void updateDropTarget (juce::Point<int> position);
    void updateDropTargetPad (int pad);
    void updateDropCursor (juce::Point<float> position);
    void updateDropCursorAtScreenPosition (juce::Point<int> screenPosition);
    void clearDropTargetPad (int pad);
    void dropDescriptionOnPad (int pad, const juce::var& description);
    void dropFilesOnPad (int pad, const juce::StringArray& files);
    bool loadSampleIntoPad (int pad, const juce::File& file);
    juce::String padKeyboardKey (int pad) const;
    bool handleKeyPress (const juce::KeyPress&, juce::Component* source);
    bool keyPressed (const juce::KeyPress&, juce::Component* source) override;
    void addKeyListenerRecursively (juce::Component&);
    void timerCallback() override;
    void clearSelectedPad();
    void refreshPadControls();
    void refreshPadInspectorText();
    void refreshPadLabels();
    void refreshHistoryButtons();
    void refreshPadEffectButtons();
    void applyPadSettings();
    void updatePadValueLabels();
    void resizedBody();

    DrumRackProcessor& processor;
    Body body;
    mx::MxPanel padPanel { {}, {} }, inspectorPanel { {}, {} };
    mx::MxInsetSection effectsSection;
    mx::MxPluginShell shell;
    mx::MxValueField padTitle, effectsLabel { "Pad Effects" };
    mx::MxButton keyButton { "KEY A - MIDI 60" };
    mx::MxButton clearButton { "Clear" }, undoButton { "Undo" }, redoButton { "Redo" };
    mx::MxButton loadButton { "Load" }, clearSelectedButton { "Clear" };
    mx::MxButton editEffectButton { "Open" }, removeEffectButton { "Remove" },
                 bypassEffectButton { "Bypass" }, moveEffectUpButton { "Up" },
                 moveEffectDownButton { "Down" };
    mx::MxLavaKnobControl gainSlider {
        "pad_1_volume", "Volume", mx::MxPluginKnobSize::Main,
        mx::MxValuePill::Unit::decibels, 0.0, 4.0
    };
    mx::MxLavaKnobControl pitchSlider {
        "pad_1_transpose", "Transpose", mx::MxPluginKnobSize::Main,
        mx::MxValuePill::Unit::number, -48.0, 48.0
    };
    mx::MxLavaKnobControl startSlider {
        "pad_1_start", "Start (%)", mx::MxPluginKnobSize::Main,
        mx::MxValuePill::Unit::percent, 0.0, 100.0
    };
    mx::MxLavaKnobControl endSlider {
        "pad_1_end", "End (%)", mx::MxPluginKnobSize::Main,
        mx::MxValuePill::Unit::percent, 0.0, 100.0
    };
    mx::MxToggle reverseButton { "Reverse" }, loopButton { "Loop" };
    mx::MxComboBox modeBox { "playback_mode" };
    mx::MxComboBox effectBox { "pad_effects" };
    std::array<std::unique_ptr<PadButton>, DrumRackProcessor::visiblePadCount> pads;
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::array<double, DrumRackProcessor::numPads> padFlashUntil {};
    std::array<float, DrumRackProcessor::numPads> padFlashAlpha {};
    std::array<int, DrumRackProcessor::numPads> knownPadSampleLengths {};
    std::array<juce::String, DrumRackProcessor::numPads> knownPadNames {};
    bool knownPadStateInitialised = false;
    juce::String dropPreviewFile, dropPreviewError;
    juce::Point<float> dropCursorPosition;
    double dropCursorPulseStartMs = 0.0;
    int selectedPad = 0;
    int selectedEffect = -1;
    int dropTargetPad = -1;
    bool updatingEffectSelection = false, dropCursorActive = false;
};
