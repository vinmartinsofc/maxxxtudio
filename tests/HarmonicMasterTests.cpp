#include <catch2/catch_test_macros.hpp>
#include "AudioEngine.h"
#include "HarmonicMasterProcessor.h"
#include "MxButton.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxLayoutTokens.h"
#include "StereoLevelMeter.h"
#include "MxPluginShell.h"
#include "MxToggle.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>

namespace
{
void process (HarmonicMasterProcessor& processor, juce::AudioBuffer<float>& buffer)
{
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
}

void visitComponents (juce::Component& parent,
                      const std::function<void (juce::Component&)>& visitor)
{
    for (int index = 0; index < parent.getNumChildComponents(); ++index)
    {
        auto& child = *parent.getChildComponent (index);
        visitor (child);
        visitComponents (child, visitor);
    }
}
}

TEST_CASE ("Harmonic Master effect amount at zero is transparent")
{
    HarmonicMasterProcessor processor;
    processor.setParameterValue ("effect", 0.0f);
    processor.setParameterValue ("input_db", 0.0f);
    processor.setParameterValue ("output_db", 0.0f);
    processor.prepareToPlay (44100.0, 4);

    juce::AudioBuffer<float> buffer (2, 4);
    buffer.setSample (0, 0, 1.25f);
    buffer.setSample (1, 0, -0.75f);
    process (processor, buffer);

    REQUIRE (buffer.getSample (0, 0) == 1.25f);
    REQUIRE (buffer.getSample (1, 0) == -0.75f);
    REQUIRE (processor.inputOverloaded());
    REQUIRE (processor.outputOverloaded());
}

TEST_CASE ("Harmonic Master adds a smooth, curve-controlled harmonic response")
{
    HarmonicMasterProcessor processor;
    processor.setParameterValue ("effect", 100.0f);
    processor.prepareToPlay (44100.0, 1);
    juce::AudioBuffer<float> buffer (1, 1);
    buffer.setSample (0, 0, 0.25f);
    process (processor, buffer);

    REQUIRE (buffer.getSample (0, 0) > 0.25f);
    REQUIRE (buffer.getSample (0, 0) < 1.0f);
    REQUIRE (processor.getEffectActivity() > 0.0f);

    const auto subtle = HarmonicMasterProcessor::shapeSample (0.5f, -50.0f);
    const auto aggressive = HarmonicMasterProcessor::shapeSample (0.5f, 50.0f);
    REQUIRE (subtle > 0.5f);
    REQUIRE (aggressive > subtle);
    REQUIRE (HarmonicMasterProcessor::shapeSample (1.0f, 0.0f) == 1.0f);
}

TEST_CASE ("Harmonic Master input clip mode and output gain are independent")
{
    HarmonicMasterProcessor processor;
    processor.setParameterValue ("effect", 100.0f);
    processor.setParameterValue ("input_db", 12.0f);
    processor.setParameterValue ("clip_0db", 1.0f);
    processor.setParameterValue ("output_db", -6.0f);
    processor.prepareToPlay (44100.0, 1);

    juce::AudioBuffer<float> limited (1, 1);
    limited.setSample (0, 0, 0.5f);
    process (processor, limited);
    const float limitedResult = limited.getSample (0, 0);
    REQUIRE (limitedResult > 0.4f);
    REQUIRE (limitedResult < 1.0f);
    REQUIRE (processor.inputOverloaded());

    processor.setParameterValue ("effect", 0.0f);
    processor.setParameterValue ("input_db", 0.0f);
    processor.setParameterValue ("output_db", 6.0f);
    juce::AudioBuffer<float> outputGain (1, 1);
    outputGain.setSample (0, 0, 0.6f);
    process (processor, outputGain);
    REQUIRE (outputGain.getSample (0, 0) > 0.99f);
    REQUIRE (processor.outputOverloaded());
}

TEST_CASE ("Harmonic Master three-band crossover remains finite and state is restored")
{
    HarmonicMasterProcessor processor;
    processor.setParameterValue ("band_split", 1.0f);
    processor.setParameterValue ("curve", 35.0f);
    processor.prepareToPlay (44100.0, 512);

    juce::AudioBuffer<float> buffer (2, 512);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto tone = 0.7f * std::sin (2.0 * juce::MathConstants<double>::pi
                                           * 440.0 * sample / 44100.0);
        buffer.setSample (0, sample, static_cast<float> (tone));
        buffer.setSample (1, sample, static_cast<float> (tone * 0.75));
    }
    process (processor, buffer);
    bool finiteOutput = true;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            finiteOutput = finiteOutput && std::isfinite (buffer.getSample (channel, sample));
    REQUIRE (finiteOutput);

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    HarmonicMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (restored.getParameters().getRawParameterValue ("band_split")->load() == 1.0f);
    REQUIRE (std::abs (restored.getParameters().getRawParameterValue ("curve")->load() - 35.0f)
             < 0.02f);
}

TEST_CASE ("Harmonic Master meter peaks can be cleared without changing processing")
{
    HarmonicMasterProcessor processor;
    processor.setParameterValue ("input_db", 12.0f);
    processor.setParameterValue ("output_db", 12.0f);
    processor.prepareToPlay (44100.0, 1);
    juce::AudioBuffer<float> buffer (2, 1);
    buffer.setSample (0, 0, 0.5f);
    buffer.setSample (1, 0, 0.25f);
    process (processor, buffer);

    REQUIRE (processor.getInputPeak (0) > 0.0f);
    REQUIRE (processor.getOutputPeak (0) > 0.0f);
    REQUIRE (processor.inputOverloaded());
    REQUIRE (processor.outputOverloaded());
    processor.clearInputMeterPeaks();
    processor.clearOutputMeterPeaks();
    CHECK (processor.getInputPeak (0) == 0.0f);
    CHECK (processor.getOutputPeak (0) == 0.0f);
    CHECK (processor.getEffectActivity() == 0.0f);
    CHECK_FALSE (processor.inputOverloaded());
    CHECK_FALSE (processor.outputOverloaded());
}

TEST_CASE ("Harmonic Master editor uses MxUi controls and its native effect is registered")
{
    juce::ScopedJuceInitialiser_GUI gui;
    HarmonicMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor->getWidth() == 640);
    REQUIRE (editor->getHeight() == 360);

    int meterCount = 0;
    std::array<bool, 4> hasKnob {};
    bool hasTransferDisplay = false;
    int toggleCount = 0;
    mx::MxPluginShell* shell = nullptr;
    mx::MxButton* resetButton = nullptr;
    juce::ComboBox* presetSelector = nullptr;
    juce::Component* clipControl = nullptr;
    juce::Component* inputMeter = nullptr;
    juce::Component* outputMeter = nullptr;
    juce::Component* activityMeter = nullptr;
    visitComponents (*editor, [&] (juce::Component& child)
    {
        if (auto* meter = dynamic_cast<StereoLevelMeter*> (&child))
        {
            CHECK (meter->getChannelCount() == 1);
            ++meterCount;
        }
        if (child.getName() == "input_meter")
            inputMeter = &child;
        else if (child.getName() == "output_meter")
            outputMeter = &child;
        else if (child.getName() == "effect_meter")
            activityMeter = &child;
        if (dynamic_cast<mx::MxToggle*> (&child) != nullptr)
        {
            ++toggleCount;
            if (child.getName() == "clip_0db")
                clipControl = &child;
        }
        if (auto* knob = dynamic_cast<mx::MxKnob*> (&child))
        {
            constexpr std::array<const char*, 4> parameterIds {
                "input_db", "effect", "curve", "output_db"
            };
            for (std::size_t index = 0; index < parameterIds.size(); ++index)
                if (knob->getName() == parameterIds[index]
                    && knob->getDiameter() == mx::MxLayoutTokens::mainKnob)
                    hasKnob[index] = true;
        }
        if (child.getName() == "transfer_display")
            hasTransferDisplay = true;
        if (auto* pluginShell = dynamic_cast<mx::MxPluginShell*> (&child))
            shell = pluginShell;
        if (auto* button = dynamic_cast<mx::MxButton*> (&child);
            button != nullptr && button->getButtonText() == "RESET")
            resetButton = button;
        if (auto* combo = dynamic_cast<juce::ComboBox*> (&child);
            combo != nullptr && combo->getName() == "preset")
            presetSelector = combo;
    });

    REQUIRE (meterCount == 5);
    for (const auto foundKnob : hasKnob)
        REQUIRE (foundKnob);
    REQUIRE (hasTransferDisplay);
    REQUIRE (toggleCount == 3);
    REQUIRE (clipControl != nullptr);
    REQUIRE (inputMeter != nullptr);
    REQUIRE (outputMeter != nullptr);
    REQUIRE (activityMeter != nullptr);
    REQUIRE (shell != nullptr);
    REQUIRE (resetButton != nullptr);
    CHECK (shell->arePresetControlsVisible());
    CHECK (shell->getSelectedPresetId() == 1);
    CHECK (shell->getSizeClass() == mx::MxSizeClass::M);
    CHECK (shell->getWidth() == mx::MxLayoutTokens::sizeClassWidth (mx::MxSizeClass::M));
    CHECK (shell->getHeight() == mx::MxLayoutTokens::sizeClassHeight (mx::MxSizeClass::M));
    CHECK (shell->getDisplayBounds().getHeight() == 120);
    CHECK (shell->getDisplayBounds().getBottom() < shell->getBodyBounds().getY());

    REQUIRE (presetSelector != nullptr);
    CHECK (presetSelector->getNumItems() >= 5);
    presetSelector->setSelectedId (2, juce::sendNotificationSync);
    CHECK (processor.getParameters().getRawParameterValue ("input_db")->load() == 3.0f);
    CHECK (processor.getParameters().getRawParameterValue ("effect")->load() == 28.0f);
    processor.setParameterValue ("input_db", 12.0f);
    processor.setParameterValue ("effect", 25.0f);
    resetButton->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
    CHECK (processor.getParameters().getRawParameterValue ("input_db")->load() == 0.0f);
    CHECK (processor.getParameters().getRawParameterValue ("effect")->load() == 0.0f);

    REQUIRE (AudioEngine::isNativeEffectIdentifier (HarmonicMasterProcessor::pluginIdentifier));
    AudioEngine engine;
    constexpr int trackId = 732;
    engine.addTrack (trackId);
    const int deviceId = engine.addNativeEffect (trackId, HarmonicMasterProcessor::pluginIdentifier);
    REQUIRE (deviceId > 0);
    const auto devices = engine.devices (trackId);
    const auto found = std::find_if (devices.begin(), devices.end(),
        [] (const DeviceInfo& device)
        {
            return device.pluginIdentifier == HarmonicMasterProcessor::pluginIdentifier;
        });
    REQUIRE (found != devices.end());
    REQUIRE (found->name == "Harmonic Master");
}
