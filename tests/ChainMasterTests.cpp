#include <catch2/catch_test_macros.hpp>
#include "AudioEngine.h"
#include "NativeEffectProcessors.h"
#include "MxComboBox.h"
#include "MxPluginShell.h"
#include "StereoLevelMeter.h"
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace
{
void setDenormalizedParameter (ChainMasterProcessor& processor, const juce::String& id, float physicalValue)
{
    if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (processor.parameters.getParameter (id)))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (physicalValue));
}

float rmsOfSineBandDucking (float toneHz, bool bandEnabled)
{
    ChainMasterProcessor processor;
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;
    processor.prepareToPlay (sampleRate, blockSize);
    processor.setSidechainSourceTrackId (2);

    setDenormalizedParameter (processor, "attack", 0.5f);
    setDenormalizedParameter (processor, "sustain", 0.0f);
    setDenormalizedParameter (processor, "decay", 600.0f);
    setDenormalizedParameter (processor, "release", 400.0f);
    setDenormalizedParameter (processor, "mix", 100.0f);
    setDenormalizedParameter (processor, "band_enabled", bandEnabled ? 1.0f : 0.0f);
    setDenormalizedParameter (processor, "low_freq", 40.0f);
    setDenormalizedParameter (processor, "high_freq", 250.0f);

    double phase = 0.0;
    const double phaseIncrement = juce::MathConstants<double>::twoPi * static_cast<double> (toneHz) / sampleRate;

    double lastBlockSumSq = 0.0;
    juce::AudioBuffer<float> buffer (4, blockSize);
    juce::MidiBuffer midi;

    for (int block = 0; block < 8; ++block)
    {
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const float tone = static_cast<float> (std::sin (phase));
            phase += phaseIncrement;
            buffer.setSample (0, sample, tone);
            buffer.setSample (1, sample, tone);
            buffer.setSample (2, sample, 0.5f);
            buffer.setSample (3, sample, 0.5f);
        }
        processor.processBlock (buffer, midi);

        if (block == 7)
        {
            lastBlockSumSq = 0.0;
            for (int sample = 0; sample < blockSize; ++sample)
            {
                const float y = buffer.getSample (0, sample);
                lastBlockSumSq += static_cast<double> (y) * static_cast<double> (y);
            }
        }
    }
    return static_cast<float> (std::sqrt (lastBlockSumSq / static_cast<double> (blockSize)));
}
}

TEST_CASE ("Chain Master exposes ASDR and mix, ducks on sidechain, and persists state")
{
    ChainMasterProcessor processor;
    CHECK (processor.parameters.getParameter ("attack") != nullptr);
    CHECK (processor.parameters.getParameter ("sustain") != nullptr);
    CHECK (processor.parameters.getParameter ("decay") != nullptr);
    CHECK (processor.parameters.getParameter ("release") != nullptr);
    CHECK (processor.parameters.getParameter ("mix") != nullptr);
    CHECK (processor.parameters.getParameter ("band_enabled") != nullptr);
    CHECK (processor.parameters.getParameter ("low_freq") != nullptr);
    CHECK (processor.parameters.getParameter ("high_freq") != nullptr);
    CHECK (processor.parameters.getParameter ("bypass") != nullptr);

    // Legacy shape / time parameters must be removed.
    CHECK (processor.parameters.getParameter ("depth") == nullptr);
    CHECK (processor.parameters.getParameter ("smoothing") == nullptr);
    CHECK (processor.parameters.getParameter ("time_mode") == nullptr);
    CHECK (processor.parameters.getParameter ("swing") == nullptr);
    CHECK (processor.parameters.getParameter ("threshold") == nullptr);
    CHECK (processor.parameters.getParameter ("free_rate") == nullptr);

    processor.prepareToPlay (48000.0, 512);
    processor.setSidechainSourceTrackId (3);
    setDenormalizedParameter (processor, "attack", 0.5f);
    setDenormalizedParameter (processor, "sustain", 0.0f);
    setDenormalizedParameter (processor, "decay", 400.0f);
    setDenormalizedParameter (processor, "release", 200.0f);
    setDenormalizedParameter (processor, "mix", 100.0f);

    juce::AudioBuffer<float> buffer (4, 512);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 1.0f);
        buffer.setSample (1, sample, 1.0f);
        buffer.setSample (2, sample, sample < 64 ? 0.8f : 0.0f);
        buffer.setSample (3, sample, sample < 64 ? 0.8f : 0.0f);
    }
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
    CHECK (std::abs (buffer.getSample (0, 200)) < 0.25f);
    CHECK (processor.currentGainReduction() > 0.5f);

    // Mix at 0% leaves dry signal untouched even while triggered.
    setDenormalizedParameter (processor, "mix", 0.0f);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 1.0f);
        buffer.setSample (1, sample, 1.0f);
        buffer.setSample (2, sample, 0.8f);
        buffer.setSample (3, sample, 0.8f);
    }
    processor.processBlock (buffer, midi);
    CHECK (std::abs (buffer.getSample (0, 400) - 1.0f) < 0.01f);

    // State roundtrip persists ASDR, Band, Mix, and Sidechain source track ID.
    setDenormalizedParameter (processor, "attack", 12.0f);
    setDenormalizedParameter (processor, "sustain", 42.0f);
    setDenormalizedParameter (processor, "mix", 75.0f);
    setDenormalizedParameter (processor, "band_enabled", 1.0f);
    juce::MemoryBlock state;
    processor.getStateInformation (state);

    ChainMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (restored.getSidechainSourceTrackId() == 3);
    CHECK (std::abs (restored.parameters.getRawParameterValue ("attack")->load() - 12.0f) < 0.2f);
    CHECK (std::abs (restored.parameters.getRawParameterValue ("sustain")->load() - 42.0f) < 0.5f);
    CHECK (std::abs (restored.parameters.getRawParameterValue ("mix")->load() - 75.0f) < 0.5f);
    CHECK (restored.parameters.getRawParameterValue ("band_enabled")->load() >= 0.5f);
}

TEST_CASE ("Chain Master frequency band limits ducking to chosen spectrum")
{
    const float inBandDuckedRms = rmsOfSineBandDucking (110.0f, true);
    const float outOfBandRms = rmsOfSineBandDucking (4000.0f, true);

    CHECK (inBandDuckedRms < 0.15f);
    CHECK (outOfBandRms > 0.60f);
}

TEST_CASE ("Chain Master routes sidechain only from the chosen trigger track")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    engine.addTrack (2, roll::TrackType::Audio);
    engine.addTrack (3, roll::TrackType::Audio);

    const int deviceId = engine.addNativeEffect (1, AudioEngine::chainMasterPluginIdentifier);
    REQUIRE (deviceId > 0);
    CHECK (AudioEngine::isNativeEffectIdentifier (AudioEngine::chainMasterPluginIdentifier));
    CHECK (engine.chainMasterSidechainTrack (1, deviceId) == 0);

    const auto countSidechainConnections = [&engine] ()
    {
        int count = 0;
        for (const auto& node : engine.graph().getNodes())
            if (node->getProcessor()->getName() == "Chain Master")
                for (const auto& connection : engine.graph().getConnections())
                    if (connection.destination.nodeID == node->nodeID
                        && (connection.destination.channelIndex == 2
                            || connection.destination.channelIndex == 3))
                        ++count;
        return count;
    };

    // Unassigned trigger has zero sidechain connections.
    CHECK (countSidechainConnections() == 0);

    // Assigning track 2 connects only 2 stereo channels from track 2.
    REQUIRE (engine.setChainMasterSidechainTrack (1, deviceId, 2));
    CHECK (engine.chainMasterSidechainTrack (1, deviceId) == 2);
    CHECK (countSidechainConnections() == 2);

    // Self-sidechain is disallowed and resolves to None (0).
    REQUIRE (engine.setChainMasterSidechainTrack (1, deviceId, 1));
    CHECK (engine.chainMasterSidechainTrack (1, deviceId) == 0);
    CHECK (countSidechainConnections() == 0);
}

TEST_CASE ("Chain Master editor hosts ASDR, band controls, and sidechain selector")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    ChainMasterProcessor processor;
    int selectedFromUi = -1;
    processor.sidechainSourcesProvider = [] ()
    {
        return std::vector<std::pair<int, juce::String>> {
            { 0, "None (Tempo Sync)" },
            { 2, "Kick" },
            { 3, "Snare" }
        };
    };
    processor.onSidechainSourceSelected = [&selectedFromUi, &processor] (int sourceTrackId)
    {
        selectedFromUi = sourceTrackId;
        processor.setSidechainSourceTrackId (sourceTrackId);
    };

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);
    CHECK (editor->getWidth() == mx::MxLayoutTokens::chainSizeMWidth);
    CHECK (editor->getHeight() == mx::MxLayoutTokens::chainSizeMHeight);

    mx::MxPluginShell* shell = nullptr;
    mx::MxComboBox* preset = nullptr;
    mx::MxComboBox* sidechainBox = nullptr;
    std::vector<StereoLevelMeter*> meters;
    std::function<void (juce::Component&)> visit = [&] (juce::Component& parent)
    {
        if (auto* candidate = dynamic_cast<mx::MxPluginShell*> (&parent))
            shell = candidate;
        if (auto* combo = dynamic_cast<mx::MxComboBox*> (&parent))
        {
            if (combo->getName() == "preset")
                preset = combo;
            else if (combo->getName() == "sidechain_source")
                sidechainBox = combo;
        }
        if (auto* meter = dynamic_cast<StereoLevelMeter*> (&parent))
            meters.push_back (meter);
        for (int index = 0; index < parent.getNumChildComponents(); ++index)
            visit (*parent.getChildComponent (index));
    };
    visit (*editor);

    REQUIRE (shell != nullptr);
    REQUIRE (preset != nullptr);
    REQUIRE (sidechainBox != nullptr);
    REQUIRE (meters.size() == 3);
    CHECK (shell->arePresetControlsVisible());
    CHECK (preset->getComboBox().getNumItems() >= 4);
    REQUIRE (sidechainBox->getComboBox().getNumItems() == 3);

    // Select Track 2 ("Kick", item ID 2 + 1 = 3).
    sidechainBox->getComboBox().setSelectedId (3, juce::sendNotificationSync);
    CHECK (selectedFromUi == 2);
    CHECK (processor.getSidechainSourceTrackId() == 2);
}
