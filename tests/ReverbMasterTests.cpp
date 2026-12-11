#include "ReverbMasterProcessor.h"
#include "AudioEngine.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

namespace
{
void set (ReverbMasterProcessor& processor, const juce::String& id, float value)
{
    processor.setParameterValue (id, value);
}

void process (ReverbMasterProcessor& processor, juce::AudioBuffer<float>& buffer)
{
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
}
}

TEST_CASE ("Reverb Master dry mix preserves the input", "[reverb-master]")
{
    ReverbMasterProcessor processor;
    set (processor, "mix", 0.0f);
    processor.prepareToPlay (44100.0, 16);

    juce::AudioBuffer<float> buffer (2, 4);
    buffer.setSample (0, 0, 0.25f);
    buffer.setSample (0, 1, -0.5f);
    buffer.setSample (1, 0, 0.75f);
    buffer.setSample (1, 1, -0.125f);
    process (processor, buffer);

    CHECK (buffer.getSample (0, 0) == 0.25f);
    CHECK (buffer.getSample (0, 1) == -0.5f);
    CHECK (buffer.getSample (1, 0) == 0.75f);
    CHECK (buffer.getSample (1, 1) == -0.125f);
}

TEST_CASE ("Reverb Master produces a wet tail after its pre-delay", "[reverb-master]")
{
    ReverbMasterProcessor processor;
    set (processor, "predelay_ms", 10.0f);
    set (processor, "mix", 100.0f);
    processor.prepareToPlay (1000.0, 128);

    juce::AudioBuffer<float> buffer (2, 128);
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);
    buffer.setSample (1, 0, 1.0f);
    process (processor, buffer);

    CHECK (buffer.getSample (0, 0) == 0.0f);
    auto tailEnergy = 0.0f;
    for (int sample = 11; sample < buffer.getNumSamples(); ++sample)
        tailEnergy += std::abs (buffer.getSample (0, sample))
                    + std::abs (buffer.getSample (1, sample));
    CHECK (tailEnergy > 0.1f);
}

TEST_CASE ("Reverb Master restores parameters and registers as a native effect",
           "[reverb-master]")
{
    ReverbMasterProcessor processor;
    set (processor, "mode", 2.0f);
    set (processor, "decay_s", 6.5f);
    set (processor, "width", 72.0f);

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    ReverbMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (restored.getParameters().getRawParameterValue ("mode")->load() == 2.0f);
    CHECK (std::abs (restored.getParameters().getRawParameterValue ("decay_s")->load()
                     - 6.5f) < 0.02f);
    CHECK (std::abs (restored.getParameters().getRawParameterValue ("width")->load()
                     - 72.0f) < 0.02f);

    AudioEngine engine;
    engine.addTrack (51, roll::TrackType::Audio);
    const auto deviceId = engine.addNativeEffect (
        51, AudioEngine::reverbMasterPluginIdentifier);
    REQUIRE (deviceId > 0);
    const auto devices = engine.devices (51);
    REQUIRE (devices.size() == 1);
    CHECK (devices.front().pluginIdentifier == AudioEngine::reverbMasterPluginIdentifier);
    CHECK (devices.front().name == "Reverb Master");
}
