#pragma once

#include "DrumRackProcessor.h"
#include "ThemeKnobSlider.h"

class DrumRackEffectButton final : public juce::TextButton
{
public:
    explicit DrumRackEffectButton (const juce::String& text) : juce::TextButton (text) {}
    void paintButton (juce::Graphics&, bool mouseOver, bool buttonDown) override;
};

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

    void paint (juce::Graphics&) override;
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
    void chooseSample();
    void selectPad (int pad);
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

    DrumRackProcessor& processor;
    juce::Rectangle<int> headerBounds, headerBadgeBounds, padGridBounds, padInfoBounds,
                         padEffectsBounds, padKnobsBounds, padTogglesBounds;
    juce::Label selectedPadLabel, padTitle;
    juce::TextButton clearButton { "Clear" };
    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" };
    juce::TextButton loadButton { "Load" }, clearSelectedButton { "Clear" };
    DrumRackEffectButton editEffectButton { "Open" }, removeEffectButton { "Remove" },
                         bypassEffectButton { "Bypass" }, moveEffectUpButton { "Up" },
                         moveEffectDownButton { "Down" };
    juce::Label modeLabel { {}, "Playback Mode" };
    juce::Label effectsLabel { {}, "Pad Effects" };
    juce::Label gainLabel { {}, "Volume" }, pitchLabel { {}, "Transpose" };
    juce::Label startLabel { {}, "Start (%)" }, endLabel { {}, "End (%)" };
    juce::Label gainValue, pitchValue, startValue, endValue;
    ThemeKnobSlider gainSlider, pitchSlider, startSlider, endSlider;
    juce::ToggleButton reverseButton { "Reverse" }, loopButton { "Loop" };
    juce::ComboBox modeBox;
    juce::ComboBox effectBox;
    std::array<std::unique_ptr<PadButton>, DrumRackProcessor::visiblePadCount> pads;
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::array<double, DrumRackProcessor::numPads> padFlashUntil {};
    std::array<float, DrumRackProcessor::numPads> padFlashAlpha {};
    juce::String dropPreviewFile, dropPreviewError;
    juce::Point<float> dropCursorPosition;
    double dropCursorPulseStartMs = 0.0;
    int selectedPad = 0;
    int selectedEffect = -1;
    int dropTargetPad = -1;
    bool updatingEffectSelection = false, dropCursorActive = false;
};
