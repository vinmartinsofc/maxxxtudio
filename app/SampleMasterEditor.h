#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SampleMasterProcessor.h"
#include "ThemeKnobSlider.h"
#include <array>
#include <memory>
#include <vector>

class SampleMasterEditor final : public juce::AudioProcessorEditor,
                                 public juce::DragAndDropTarget,
                                 public juce::FileDragAndDropTarget,
                                 private juce::Timer
{
public:
    explicit SampleMasterEditor (SampleMasterProcessor&);
    ~SampleMasterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    bool dropSampleAtScreenPosition (const juce::File&, juce::Point<int> screenPosition);
    bool previewSampleDropAtScreenPosition (const juce::File&, juce::Point<int> screenPosition);
    void clearDropPreview();

private:
    class WaveformView;
    class AdsrView;
    class AuditionButton;

    struct KnobUnit
    {
        std::unique_ptr<ThemeKnobSlider> slider;
        std::unique_ptr<juce::Label> titleLabel;
        std::unique_ptr<juce::Label> valueLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::Rectangle<int> bounds;
    };

    void addKnob (std::vector<KnobUnit>& target,
                  const juce::String& paramId,
                  const juce::String& title,
                  bool bipolar = false);
    void refreshSampleUi();
    void updateKnobReadouts();
    void openSampleChooser();
    void loadSampleFile (const juce::File&);
    void layoutKnobRow (std::vector<KnobUnit>& row, juce::Rectangle<int> area);
    void timerCallback() override;

    SampleMasterProcessor& sampleProcessor;
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::Label titleLabel;
    juce::Label sampleInfoLabel;
    juce::Label scaleStatusLabel;
    juce::Label pitchBadgeLabel;
    juce::Label pitchSectionLabel, ampSectionLabel, filterSectionLabel;

    juce::TextButton loadButton { "Load..." };
    juce::TextButton clearButton { "Clear" };
    std::unique_ptr<AuditionButton> auditionButton;
    juce::TextButton autoTuneButton { "Auto-Tune Root" };
    juce::TextButton fitScaleButton { "Fit to Scale" };
    juce::TextButton scaleLockButton { "Scale Lock" };
    juce::TextButton loopButton { "Loop" };
    juce::TextButton reverseButton { "Reverse" };
    juce::TextButton filterButton { "Filter" };
    juce::ComboBox modeBox;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> scaleLockAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> loopAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reverseAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> filterAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;

    std::unique_ptr<WaveformView> waveformView;
    std::unique_ptr<AdsrView> adsrView;

    std::vector<KnobUnit> pitchKnobs;
    std::vector<KnobUnit> ampKnobs;
    std::vector<KnobUnit> filterKnobs;

    juce::Rectangle<int> scaleBarBounds, pitchCardBounds, ampCardBounds, filterCardBounds;
    bool dragHovering = false;
    juce::String statusMessage;
};
