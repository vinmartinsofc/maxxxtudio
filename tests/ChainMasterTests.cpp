#include <catch2/catch_test_macros.hpp>
#include "AudioEngine.h"
#include "NativeEffectProcessors.h"
#include "MxPluginShell.h"
#include <cmath>
#include <vector>

namespace
{
void setNormalizedParameter (ChainMasterProcessor& processor, const juce::String& id, float value)
{
    if (auto* parameter = processor.parameters.getParameter (id))
        parameter->setValueNotifyingHost (value);
}
}

TEST_CASE ("Chain Master applies its editable envelope and persists its shape")
{
    ChainMasterProcessor processor;
    processor.prepareToPlay (48000.0, 512);
    processor.setShape ({ { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } });
    setNormalizedParameter (processor, "depth", 1.0f);
    setNormalizedParameter (processor, "mix", 1.0f);
    setNormalizedParameter (processor, "smoothing", 0.0f);
    setNormalizedParameter (processor, "time_mode", 1.0f);

    juce::AudioBuffer<float> buffer (4, 256);
    buffer.clear();
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 1.0f);
        buffer.setSample (1, sample, 1.0f);
    }
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
    CHECK (std::abs (buffer.getSample (0, 200)) < 0.02f);

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    ChainMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (restored.getShape().size() == 2);
    CHECK (std::abs (restored.shapeValueAt (0.5f)) < 0.001f);
}

TEST_CASE ("Chain Master exposes factory patterns and routes track sidechains")
{
    const auto names = ChainMasterProcessor::factoryPresetNames();
    REQUIRE (names.size() >= 16);
    CHECK (names.contains ("Kick Gap 1/16"));
    CHECK (names.contains ("Sine"));
    CHECK (names.contains ("Square"));

    ChainMasterProcessor presets;
    REQUIRE (presets.shapeValueAt (0.5f) > 0.9f);
    const auto risingSaw = names.indexOf ("Rising Saw");
    REQUIRE (risingSaw >= 0);
    presets.loadFactoryPreset (risingSaw);
    CHECK (std::abs (presets.shapeValueAt (0.25f) - 0.25f) < 0.01f);
    presets.loadFactoryPreset (names.indexOf ("Square"));
    CHECK (presets.shapeValueAt (0.25f) > 0.9f);
    CHECK (presets.shapeValueAt (0.75f) < 0.1f);

    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    engine.addTrack (2, roll::TrackType::Audio);
    const int deviceId = engine.addNativeEffect (1, AudioEngine::chainMasterPluginIdentifier);
    REQUIRE (deviceId > 0);
    CHECK (AudioEngine::isNativeEffectIdentifier (AudioEngine::chainMasterPluginIdentifier));

    int sidechainConnections = 0;
    for (const auto& node : engine.graph().getNodes())
        if (node->getProcessor()->getName() == "Chain Master")
            for (const auto& connection : engine.graph().getConnections())
                if (connection.destination.nodeID == node->nodeID
                    && (connection.destination.channelIndex == 2
                        || connection.destination.channelIndex == 3))
                    ++sidechainConnections;
    CHECK (sidechainConnections == 2);
}

TEST_CASE ("Chain Master editor is hosted by the shared Mx UI shell")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    ChainMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);
    CHECK (editor->getWidth() == mx::MxLayoutTokens::chainSizeMWidth);
    CHECK (editor->getHeight() == mx::MxLayoutTokens::chainSizeMHeight);
}
