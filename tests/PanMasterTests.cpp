#include <catch2/catch_test_macros.hpp>
#include "AudioEngine.h"
#include "PanMasterProcessor.h"
#include <algorithm>
#include <cmath>

namespace
{
float parameterValue (PanMasterProcessor& processor, const char* id)
{
    return processor.getParameters().getRawParameterValue (id)->load();
}

void process (PanMasterProcessor& processor, juce::AudioBuffer<float>& buffer)
{
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
}
}

TEST_CASE ("Pan Master preserves stereo at the centered full-width setting")
{
    PanMasterProcessor processor;
    processor.setParameterValue ("mode", 0.0f);
    processor.setParameterValue ("rate_hz", 0.03f);
    processor.setParameterValue ("offset_deg", 0.0f);
    processor.setParameterValue ("width_deg", 210.0f);
    processor.setParameterValue ("smoothing_ms", 0.0f);
    processor.prepareToPlay (44100.0, 1);

    juce::AudioBuffer<float> buffer (2, 1);
    buffer.setSample (0, 0, 0.8f);
    buffer.setSample (1, 0, 0.2f);
    process (processor, buffer);

    REQUIRE (std::abs (buffer.getSample (0, 0) - 0.8f) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (1, 0) - 0.2f) < 0.0001f);
}

TEST_CASE ("Pan Master keeps the stereo source when sweep width is zero")
{
    PanMasterProcessor processor;
    processor.setParameterValue ("mode", 1.0f);
    processor.setParameterValue ("width_deg", 0.0f);
    processor.setParameterValue ("smoothing_ms", 0.0f);
    processor.prepareToPlay (44100.0, 1);

    juce::AudioBuffer<float> buffer (2, 1);
    buffer.setSample (0, 0, 0.8f);
    buffer.setSample (1, 0, 0.2f);
    process (processor, buffer);

    REQUIRE (std::abs (buffer.getSample (0, 0) - 0.8f) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (1, 0) - 0.2f) < 0.0001f);
}

TEST_CASE ("Pan Master plays editable step positions at the selected rhythm rate")
{
    PanMasterProcessor processor;
    processor.setParameterValue ("mode", 1.0f);
    processor.setParameterValue ("clock_mode", 0.0f);
    processor.setParameterValue ("rate_hz", 2.0f);
    processor.setParameterValue ("width_deg", 210.0f);
    processor.setParameterValue ("smoothing_ms", 0.0f);
    processor.setParameterValue ("step_1", -1.0f);
    processor.setParameterValue ("step_2", 1.0f);
    processor.prepareToPlay (16.0, 2);

    juce::AudioBuffer<float> leftStep (2, 1);
    leftStep.setSample (0, 0, 0.5f);
    leftStep.setSample (1, 0, 0.5f);
    process (processor, leftStep);
    REQUIRE (leftStep.getSample (0, 0) > 0.7f);
    REQUIRE (std::abs (leftStep.getSample (1, 0)) < 0.0001f);

    juce::AudioBuffer<float> rightStep (2, 1);
    rightStep.setSample (0, 0, 0.5f);
    rightStep.setSample (1, 0, 0.5f);
    process (processor, rightStep);
    REQUIRE (std::abs (rightStep.getSample (0, 0)) < 0.0001f);
    REQUIRE (rightStep.getSample (1, 0) > 0.7f);
}

TEST_CASE ("Pan Master applies offset and serializes its editable pattern")
{
    PanMasterProcessor processor;
    processor.setParameterValue ("mode", 1.0f);
    processor.setParameterValue ("offset_deg", 105.0f);
    processor.setParameterValue ("width_deg", 0.0f);
    processor.setParameterValue ("smoothing_ms", 0.0f);
    processor.setParameterValue ("step_3", 0.73f);
    processor.prepareToPlay (44100.0, 1);

    juce::AudioBuffer<float> buffer (2, 1);
    buffer.setSample (0, 0, 0.5f);
    buffer.setSample (1, 0, 0.5f);
    process (processor, buffer);
    REQUIRE (std::abs (processor.getCurrentPan() - 1.0f) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (0, 0)) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (1, 0) - 0.7071067f) < 0.0001f);

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    PanMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (std::abs (parameterValue (restored, "mode") - 1.0f) < 0.0001f);
    REQUIRE (std::abs (parameterValue (restored, "offset_deg") - 105.0f) < 0.0001f);
    REQUIRE (std::abs (parameterValue (restored, "step_3") - 0.73f) < 0.01f);
}

TEST_CASE ("Pan Master manual trigger moves the random-step target")
{
    PanMasterProcessor processor;
    processor.setParameterValue ("mode", 4.0f);
    processor.setParameterValue ("smoothing_ms", 0.0f);
    processor.setParameterValue ("threshold_db", -18.0f);
    processor.prepareToPlay (44100.0, 1);
    processor.triggerManual();

    juce::AudioBuffer<float> buffer (2, 4);
    buffer.clear();
    process (processor, buffer);

    REQUIRE (processor.getTriggerCount() == 1);
    REQUIRE (std::abs (processor.getCurrentPan()) > 0.01f);
}

TEST_CASE ("Pan Master is registered as a native effect without repurposing the legacy ID")
{
    REQUIRE (AudioEngine::isNativeEffectIdentifier (PanMasterProcessor::pluginIdentifier));
    REQUIRE_FALSE (AudioEngine::isNativeEffectIdentifier (AudioEngine::autoPanPluginIdentifier));

    AudioEngine engine;
    constexpr int trackId = 731;
    engine.addTrack (trackId);
    const int deviceId = engine.addNativeEffect (trackId, PanMasterProcessor::pluginIdentifier);
    REQUIRE (deviceId > 0);

    const auto devices = engine.devices (trackId);
    const auto panMaster = std::find_if (devices.begin(), devices.end(),
        [] (const DeviceInfo& device)
        {
            return device.pluginIdentifier == PanMasterProcessor::pluginIdentifier;
        });
    REQUIRE (panMaster != devices.end());
    REQUIRE (panMaster->name == "Pan Master");
}
