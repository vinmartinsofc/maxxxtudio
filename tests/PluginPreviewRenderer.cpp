#include "NativeEffectProcessors.h"
#include "ChorusMasterProcessor.h"
#include "HarmonicMasterProcessor.h"
#include "MeterMasterProcessor.h"
#include "ReverbMasterProcessor.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGrHistory.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <cmath>
#include <iostream>
#include <memory>

float refreshNativeEffectEditorForPreview (juce::AudioProcessorEditor*);

namespace
{
constexpr double previewSampleRate = 48000.0;

void setNormalized (juce::AudioProcessor& processor, const juce::String& id, float value)
{
    for (auto* parameter : processor.getParameters())
        if (const auto* identified =
                dynamic_cast<const juce::AudioProcessorParameterWithID*> (parameter);
            identified != nullptr && identified->paramID == id)
            parameter->setValueNotifyingHost (value);
}

template <typename Processor, typename Fill>
void feed (Processor& processor, int blockCount, int blockSize, Fill&& fill)
{
    juce::AudioBuffer<float> block (2, blockSize);
    juce::MidiBuffer midi;
    for (int blockIndex = 0; blockIndex < blockCount; ++blockIndex)
    {
        fill (block, blockIndex);
        processor.processBlock (block, midi);
    }
}

void feedCompressor (CompMasterProcessor& processor)
{
    setNormalized (processor, "threshold", 0.48f);
    setNormalized (processor, "ratio", 0.72f);
    setNormalized (processor, "attack", 0.3f);
    setNormalized (processor, "release", 0.52f);
    processor.setRateAndBufferSizeDetails (previewSampleRate, 400);
    processor.prepareToPlay (previewSampleRate, 400);
    double phase = 0.0;
    feed (processor, 120, 400, [&phase] (juce::AudioBuffer<float>& block, int index)
    {
        auto level = 0.06f + 0.84f * static_cast<float> (index % 120) / 119.0f;
        if (index % 24 < 4)
            level = 0.95f;
        for (int sample = 0; sample < block.getNumSamples(); ++sample)
        {
            const auto value = level * static_cast<float> (std::sin (phase));
            phase += 2.0 * juce::MathConstants<double>::pi * 173.0 / previewSampleRate;
            block.setSample (0, sample, value);
            block.setSample (1, sample, value * 0.92f);
        }
    });
}

void feedReverb (ReverbMasterProcessor& processor, bool useDefaultMix = false)
{
    if (! useDefaultMix)
        processor.setParameterValue ("mix", 65.0f);
    processor.setRateAndBufferSizeDetails (previewSampleRate, 256);
    processor.prepareToPlay (previewSampleRate, 256);
    double phase = 0.0;
    feed (processor, 96, 256, [&phase] (juce::AudioBuffer<float>& block, int index)
    {
        const auto level = index % 24 < 5 ? 0.9f : 0.2f;
        for (int sample = 0; sample < block.getNumSamples(); ++sample)
        {
            const auto value = level * static_cast<float> (
                0.7 * std::sin (phase) + 0.3 * std::sin (phase * 2.13));
            phase += 2.0 * juce::MathConstants<double>::pi * 137.0 / previewSampleRate;
            block.setSample (0, sample, value);
            block.setSample (1, sample, value * 0.86f);
        }
    });
}

void feedEqualizer (EqMasterProcessor& processor)
{
    const auto normalizedFrequency = [] (float frequency)
    {
        return std::log (frequency / 20.0f) / std::log (1000.0f);
    };
    setNormalized (processor, "band2_frequency", normalizedFrequency (180.0f));
    setNormalized (processor, "band2_gain", 0.39f);
    setNormalized (processor, "band4_frequency", normalizedFrequency (2600.0f));
    setNormalized (processor, "band4_gain", 0.66f);
    setNormalized (processor, "band4_quality", 0.58f);
    setNormalized (processor, "band7_frequency", normalizedFrequency (9000.0f));
    setNormalized (processor, "band7_gain", 0.59f);
    processor.setRateAndBufferSizeDetails (previewSampleRate, 256);
    processor.prepareToPlay (previewSampleRate, 256);
    constexpr std::size_t toneCount = 128;
    std::array<double, toneCount> frequencies {};
    std::array<float, toneCount> weights {};
    std::array<double, toneCount> phases {};
    for (std::size_t tone = 0; tone < toneCount; ++tone)
    {
        const auto position = (static_cast<double> (tone) + 0.5)
                            / static_cast<double> (toneCount);
        frequencies[tone] = 20.0 * std::pow (1000.0, position);
        auto emphasis = 1.0f;
        if (tone >= 70 && tone <= 74)
            emphasis = 2.2f;
        else if ((tone >= 40 && tone <= 44) || (tone >= 94 && tone <= 98))
            emphasis = 0.38f;
        weights[tone] = 0.018f * emphasis
                      / std::sqrt (static_cast<float> (frequencies[tone] / 20.0));
    }
    feed (processor, 64, 256, [&] (juce::AudioBuffer<float>& block, int)
    {
        for (int sample = 0; sample < block.getNumSamples(); ++sample)
        {
            auto value = 0.0f;
            for (std::size_t tone = 0; tone < frequencies.size(); ++tone)
            {
                value += weights[tone] * static_cast<float> (std::sin (phases[tone]));
                phases[tone] += 2.0 * juce::MathConstants<double>::pi
                              * frequencies[tone] / previewSampleRate;
            }
            block.setSample (0, sample, value);
            block.setSample (1, sample, value * 0.91f);
        }
    });
}

void feedMeterMaster (MeterMasterProcessor& processor, float leftAmplitude,
                      float rightAmplitude)
{
    processor.setRateAndBufferSizeDetails (previewSampleRate, 256);
    processor.prepareToPlay (previewSampleRate, 256);
    double phase = 0.0;
    constexpr int blockCount = 600;
    constexpr int blockSize = 256;
    const auto phaseIncrement = 2.0 * juce::MathConstants<double>::pi
                              * 1000.0 / previewSampleRate;
    feed (processor, blockCount, blockSize,
          [&phase, phaseIncrement, leftAmplitude, rightAmplitude]
          (juce::AudioBuffer<float>& block, int)
    {
        for (int sample = 0; sample < block.getNumSamples(); ++sample)
        {
            const auto value = static_cast<float> (std::sin (phase));
            phase += phaseIncrement;
            if (phase >= 2.0 * juce::MathConstants<double>::pi)
                phase -= 2.0 * juce::MathConstants<double>::pi;
            block.setSample (0, sample, value * leftAmplitude);
            block.setSample (1, sample, value * rightAmplitude);
        }
    });
}

juce::Component* findNamed (juce::Component& root, const juce::String& name)
{
    if (root.getName() == name)
        return &root;
    for (int index = 0; index < root.getNumChildComponents(); ++index)
        if (auto* result = findNamed (*root.getChildComponent (index), name))
            return result;
    return nullptr;
}

bool capture (std::unique_ptr<juce::AudioProcessorEditor> editor,
              const juce::File& destination, bool curveMode = false,
              bool populateGrHistory = false)
{
    if (editor == nullptr)
        return false;
editor->setTopLeftPosition (-10000, -10000);
editor->addToDesktop (juce::ComponentPeer::windowIsTemporary);
    editor->setVisible (true);

    auto* curveButton = curveMode
        ? dynamic_cast<mx::MxButton*> (findNamed (*editor, "comp_display_mode")) : nullptr;
    const bool restoreMode = curveButton != nullptr && ! curveButton->getToggleState();
    if (restoreMode)
        curveButton->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (80);
    juce::Timer::callPendingTimersSynchronously();
    const auto analyzerPeak = refreshNativeEffectEditorForPreview (editor.get());
    if (analyzerPeak > 0.0f)
        std::cout << "Synthetic EQ spectrum peak: " << analyzerPeak << '\n';
    if (populateGrHistory)
        if (auto* history = dynamic_cast<mx::MxGrHistory*> (
                findNamed (*editor, "mx_gr_history")))
            for (int index = 0; index < mx::MxGrHistory::historyCapacity; ++index)
            {
                auto level = 2.0f + 6.0f
                    * (0.5f + 0.5f * std::sin (static_cast<float> (index) * 0.12f));
                if (index % 30 < 4)
                    level += 10.0f;
                history->pushGainReductionDb (level);
            }

    const auto image = editor->createComponentSnapshot (
        editor->getLocalBounds(), true, 2.0f);
    if (restoreMode)
        curveButton->triggerClick();
    editor->setVisible (false);
    editor->removeFromDesktop();
    if (! image.isValid())
        return false;

    destination.getParentDirectory().createDirectory();
    if (destination.existsAsFile() && ! destination.deleteFile())
        return false;
    juce::FileOutputStream output (destination);
    juce::PNGImageFormat png;
    if (! output.openedOk() || ! png.writeImageToStream (image, output))
        return false;
    output.flush();
    return true;
}
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto previewStage = argc > 2 ? juce::String (argv[2]) : juce::String();
    const bool renderCompStagePreview = previewStage == "--comp-stage2a"
                                     || previewStage == "--comp-stage2b"
                                     || previewStage == "--comp-stage2c";
    const juce::File outputDirectory = argc > 1
        ? juce::File (argv[1])
        : juce::File::getCurrentWorkingDirectory()
              .getChildFile ("docs").getChildFile ("previews");

    if (previewStage == "--meter-master-previews")
    {
        struct MeterPreview
        {
            const char* filename;
            float leftAmplitude;
            float rightAmplitude;
        };
        constexpr std::array<MeterPreview, 4> previews {{
            { "meter_master_stereo_sine.png", 0.5f, 0.5f },
            { "meter_master_left_only.png", 0.5f, 0.0f },
            { "meter_master_inverted_right.png", 0.5f, -0.5f },
            { "meter_master_over.png", 1.5f, 1.5f }
        }};

        for (const auto& specification : previews)
        {
            MeterMasterProcessor meter;
            feedMeterMaster (meter, specification.leftAmplitude,
                             specification.rightAmplitude);
            const auto preview = outputDirectory.getChildFile (specification.filename);
            if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (
                               meter.createEditor()), preview))
            {
                std::cerr << "Failed to write Meter Master preview: "
                          << specification.filename << '\n';
                return 1;
            }
            std::cout << preview.getFullPathName() << '\n';
        }
        return 0;
    }

    if (previewStage == "--stage5-previews")
    {
        HarmonicMasterProcessor harmonic;
        const auto harmonicPreview = outputDirectory.getChildFile ("stage5_harmonic.png");
        if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (
                           harmonic.createEditor()), harmonicPreview))
        {
            std::cerr << "Failed to write the Harmonic Master Stage 5 preview.\n";
            return 1;
        }

        ChorusMasterProcessor chorus;
        const auto chorusPreview = outputDirectory.getChildFile ("stage5_chorus.png");
        if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (
                           chorus.createEditor()), chorusPreview))
        {
            std::cerr << "Failed to write the Chorus Master Stage 5 preview.\n";
            return 1;
        }

        std::cout << harmonicPreview.getFullPathName() << '\n'
                  << chorusPreview.getFullPathName() << '\n';
        return 0;
    }

    CompMasterProcessor compressor;
    feedCompressor (compressor);
    if (renderCompStagePreview)
    {
        const auto previewName = previewStage == "--comp-stage2b" ? "stage2b_comp.png"
            : previewStage == "--comp-stage2c" ? "stage2c_comp.png"
            : "stage2a_comp.png";
        const auto preview = outputDirectory.getChildFile (previewName);
        if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (
                           compressor.createEditor()), preview, false,
                       previewStage == "--comp-stage2c"))
        {
            std::cerr << "Failed to write the Comp Master stage preview.\n";
            return 1;
        }
        std::cout << preview.getFullPathName() << '\n';
        return 0;
    }

    ReverbMasterProcessor reverb;
    feedReverb (reverb, previewStage == "--reverb-stage3");
    if (previewStage == "--reverb-stage3")
    {
        const auto preview = outputDirectory.getChildFile ("stage3_reverb.png");
        if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (
                           reverb.createEditor()), preview))
        {
            std::cerr << "Failed to write the Reverb Master Stage 3 preview.\n";
            return 1;
        }
        std::cout << preview.getFullPathName() << '\n';
        return 0;
    }

    EqMasterProcessor equalizer;
    const bool renderSilentEqPreview = previewStage == "--eq-stage4-silent";
    if (! renderSilentEqPreview)
        feedEqualizer (equalizer);
    if (previewStage == "--eq-stage4" || renderSilentEqPreview)
    {
        auto editor = std::unique_ptr<juce::AudioProcessorEditor> (
            equalizer.createEditor());
        if (editor == nullptr)
        {
            std::cerr << "Failed to create the EQ Master Stage 4 editor.\n";
            return 1;
        }
        if (auto* analyzer = dynamic_cast<mx::MxComboBox*> (
                findNamed (*editor, "eq_analyzer_mode")))
            analyzer->setSelectedId (3);
        const auto preview = outputDirectory.getChildFile (
            renderSilentEqPreview ? "stage4_eq_silent.png" : "stage4_eq.png");
        if (! capture (std::move (editor), preview))
        {
            std::cerr << "Failed to write the EQ Master Stage 4 preview.\n";
            return 1;
        }
        std::cout << preview.getFullPathName() << '\n';
        return 0;
    }

    const auto compPreview = outputDirectory.getChildFile ("stage1_comp.png");
    const auto reverbPreview = outputDirectory.getChildFile ("stage1_reverb.png");
    const auto eqPreview = outputDirectory.getChildFile ("stage1_eq.png");
    if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (compressor.createEditor()),
                   compPreview, true)
        || ! capture (std::unique_ptr<juce::AudioProcessorEditor> (reverb.createEditor()),
                      reverbPreview)
        || ! capture (std::unique_ptr<juce::AudioProcessorEditor> (equalizer.createEditor()),
                      eqPreview))
    {
        std::cerr << "Failed to write one or more preview images.\n";
        return 1;
    }

    std::cout << compPreview.getFullPathName() << '\n'
              << reverbPreview.getFullPathName() << '\n'
              << eqPreview.getFullPathName() << '\n';

    std::cout << "Synthetic Reverb peaks: input "
              << reverb.getInputPeak (0) << ", wet " << reverb.getWetPeak (0) << '\n';
    return 0;
}
