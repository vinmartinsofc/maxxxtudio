#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "AudioEngine.h"
#include <functional>
#include <memory>
#include <vector>

class AudioExportDialog final : public juce::Component,
                                private juce::ComponentListener
{
public:
    struct Context
    {
        double projectSampleRate = 44100.0;
        double bpm = 120.0;
        double arrangementEndBeat = 0.0;
        double loopStartBeat = 0.0;
        double loopEndBeat = 0.0;
        double selectionStartBeat = 0.0;
        double selectionEndBeat = 0.0;
    };

    struct Result
    {
        AudioExportOptions exportOptions;
        double sampleRate = 0.0;
        double tailSeconds = 2.0;
        bool useLoopRange = false;
        bool hasCustomRange = false;
        double startBeat = 0.0;
        double endBeat = 0.0;
    };

    static void show (juce::Component& parent,
                      const Context& context,
                      std::function<void (Result)> onConfirm,
                      std::function<void()> onCancel = {});

    ~AudioExportDialog() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    class FormatTabButton;
    class DialogActionButton;

    AudioExportDialog (juce::Component& parent,
                       const Context& context,
                       std::function<void (Result)> onConfirm,
                       std::function<void()> onCancel);

    void componentMovedOrResized (juce::Component&, bool, bool) override;
    void selectFormat (AudioExportFormat format);
    void populateQualityOptions();
    void populateSampleRateOptions();
    void updateSummary();
    bool parseTailSeconds (double& outTail) const;
    double selectedSampleRate() const;
    AudioExportOptions buildExportOptions() const;
    std::pair<double, double> activeBeatRange() const;
    void confirmExport();
    void dismiss (bool confirmed);

    juce::Component::SafePointer<juce::Component> parent;
    Context context;
    std::function<void (Result)> onConfirm;
    std::function<void()> onCancel;

    AudioExportFormat selectedFormat = AudioExportFormat::Wav;
    int lastWavBitDepthId = 2;   // 24-bit
    int lastFlacBitDepthId = 2;  // 24-bit
    int lastMp3BitrateId = 4;    // 320 kbps
    int lastLosslessRateId = 1;  // Project sample rate
    int lastMp3RateId = 1;       // 44100 Hz

    std::vector<std::unique_ptr<FormatTabButton>> formatButtons;
    juce::ComboBox qualityBox;
    juce::ComboBox sampleRateBox;
    juce::ComboBox rangeBox;
    juce::TextEditor tailEditor;
    juce::ToggleButton normalizeToggle;
    juce::Label summaryLabel;
    std::unique_ptr<DialogActionButton> exportButton;
    std::unique_ptr<DialogActionButton> cancelButton;
    juce::Rectangle<int> dialogBounds;
    bool tailInvalid = false;
};
