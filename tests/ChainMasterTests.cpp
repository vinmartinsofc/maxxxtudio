#include <catch2/catch_test_macros.hpp>
#include "AudioEngine.h"
#include "NativeEffectProcessors.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxPluginShell.h"
#include "StereoLevelMeter.h"
#include <array>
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

    processor.setShape ({
        { 0.0f, 0.02f, 0.0f, ChainMasterProcessor::PointWeight::Hard },
        { 0.60f, 0.02f, 0.0f, ChainMasterProcessor::PointWeight::Hard },
        { 1.0f, 1.0f, 0.0f, ChainMasterProcessor::PointWeight::Soft }
    });
    setDenormalizedParameter (processor, "trigger_mode", 2.0f); // Audio
    setDenormalizedParameter (processor, "smooth", 0.0f);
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

TEST_CASE ("Chain Master exposes VolumeShaper parameters, evaluates weights, captures sidechain waveform, and persists state")
{
    ChainMasterProcessor processor;
    CHECK (processor.parameters.getParameter ("lfo_mode") != nullptr);
    CHECK (processor.parameters.getParameter ("division") != nullptr);
    CHECK (processor.parameters.getParameter ("free_rate_hz") != nullptr);
    CHECK (processor.parameters.getParameter ("trigger_mode") != nullptr);
    CHECK (processor.parameters.getParameter ("looping") != nullptr);
    CHECK (processor.parameters.getParameter ("end_marker") != nullptr);
    CHECK (processor.parameters.getParameter ("smooth") != nullptr);
    CHECK (processor.parameters.getParameter ("trim_db") != nullptr);
    CHECK (processor.parameters.getParameter ("mix") != nullptr);
    CHECK (processor.parameters.getParameter ("show_sidechain") != nullptr);
    CHECK (processor.parameters.getParameter ("audio_thresh_db") != nullptr);
    CHECK (processor.parameters.getParameter ("audio_algo") != nullptr);
    CHECK (processor.parameters.getParameter ("audio_detail") != nullptr);
    CHECK (processor.parameters.getParameter ("audio_shift_ms") != nullptr);
    CHECK (processor.parameters.getParameter ("audio_low_hz") != nullptr);
    CHECK (processor.parameters.getParameter ("audio_high_hz") != nullptr);
    CHECK (processor.parameters.getParameter ("band_enabled") != nullptr);
    CHECK (processor.parameters.getParameter ("low_freq") != nullptr);
    CHECK (processor.parameters.getParameter ("high_freq") != nullptr);
    CHECK (processor.parameters.getParameter ("bypass") != nullptr);

    // Conflicting ADSR parameters must remain absent.
    CHECK (processor.parameters.getParameter ("attack") == nullptr);
    CHECK (processor.parameters.getParameter ("sustain") == nullptr);
    CHECK (processor.parameters.getParameter ("decay") == nullptr);
    CHECK (processor.parameters.getParameter ("release") == nullptr);

    // Top = 1.0 (0 dB pass-through), Bottom = 0.0 (-inf ducked).
    processor.setShape ({
        { 0.0f, 0.0f, 0.0f, ChainMasterProcessor::PointWeight::Hard },
        { 0.5f, 0.5f, 0.5f, ChainMasterProcessor::PointWeight::Soft },
        { 1.0f, 1.0f, 0.0f, ChainMasterProcessor::PointWeight::Soft }
    });
    CHECK (processor.envelopeValueAt (0.0f) < 0.01f);
    CHECK (std::abs (processor.envelopeValueAt (0.25f) - 0.25f) < 0.02f); // Hard linear midpoint
    CHECK (processor.envelopeValueAt (1.0f) > 0.99f);
    CHECK (processor.envelopeValueAt (0.75f) > 0.75f);

    processor.resetShapeToDefault();
    processor.prepareToPlay (48000.0, 512);
    processor.setSidechainSourceTrackId (3);
    setDenormalizedParameter (processor, "trigger_mode", 2.0f); // Audio trigger
    setDenormalizedParameter (processor, "smooth", 5.0f);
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
    CHECK (std::abs (buffer.getSample (0, 250)) < 0.25f);
    CHECK (processor.currentGainReduction() > 0.5f);

    ChainMasterProcessor::WaveformSnapshot snapshot;
    processor.copyWaveformSnapshot (snapshot);
    CHECK (snapshot.dry[0] > 0.5f);
    CHECK (snapshot.sidechain[0] > 0.5f);
    CHECK (snapshot.modulationTrace[0] < 0.5f);

    // Trim (+6 dB) boosts un-ducked flat curve output (~2x).
    processor.setShape ({
        { 0.0f, 1.0f, 0.0f, ChainMasterProcessor::PointWeight::Hard },
        { 1.0f, 1.0f, 0.0f, ChainMasterProcessor::PointWeight::Hard }
    });
    setDenormalizedParameter (processor, "trigger_mode", 0.0f); // Sync
    setDenormalizedParameter (processor, "smooth", 0.0f);
    setDenormalizedParameter (processor, "trim_db", 6.0f);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 0.4f);
        buffer.setSample (1, sample, 0.4f);
    }
    processor.processBlock (buffer, midi);
    CHECK (buffer.getSample (0, 400) > 0.75f);

    // Mix at 0% leaves dry signal untouched even with Trim/ducking.
    setDenormalizedParameter (processor, "mix", 0.0f);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 0.4f);
        buffer.setSample (1, sample, 0.4f);
    }
    processor.processBlock (buffer, midi);
    CHECK (std::abs (buffer.getSample (0, 400) - 0.4f) < 0.01f);

    // State roundtrip persists custom Shape nodes + PointWeight, parameters, and Sidechain source track ID.
    processor.setShape ({
        { 0.0f, 0.12f, 0.0f, ChainMasterProcessor::PointWeight::Hard },
        { 0.40f, 0.88f, -0.25f, ChainMasterProcessor::PointWeight::Medium },
        { 1.0f, 1.0f, 0.0f, ChainMasterProcessor::PointWeight::Soft }
    });
    setDenormalizedParameter (processor, "smooth", 24.5f);
    setDenormalizedParameter (processor, "trim_db", -3.5f);
    setDenormalizedParameter (processor, "mix", 75.0f);
    setDenormalizedParameter (processor, "band_enabled", 1.0f);
    setDenormalizedParameter (processor, "looping", 0.0f);
    setDenormalizedParameter (processor, "end_marker", 0.62f);
    juce::MemoryBlock state;
    processor.getStateInformation (state);

    ChainMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (restored.getSidechainSourceTrackId() == 3);
    CHECK (std::abs (restored.parameters.getRawParameterValue ("smooth")->load() - 24.5f) < 0.6f);
    CHECK (std::abs (restored.parameters.getRawParameterValue ("trim_db")->load() - (-3.5f)) < 0.2f);
    CHECK (std::abs (restored.parameters.getRawParameterValue ("mix")->load() - 75.0f) < 0.5f);
    CHECK (restored.parameters.getRawParameterValue ("band_enabled")->load() >= 0.5f);
    CHECK (restored.parameters.getRawParameterValue ("looping")->load() < 0.5f);
    CHECK (std::abs (restored.parameters.getRawParameterValue ("end_marker")->load() - 0.62f) < 0.02f);
    const auto restoredShape = restored.getShape();
    REQUIRE (restoredShape.size() == 3);
    CHECK (restoredShape[0].weight == ChainMasterProcessor::PointWeight::Hard);
    CHECK (restoredShape[1].weight == ChainMasterProcessor::PointWeight::Medium);
    CHECK (std::abs (restoredShape[1].x - 0.40f) < 0.01f);
    CHECK (std::abs (restoredShape[1].y - 0.88f) < 0.01f);
    CHECK (std::abs (restoredShape[1].tension - (-0.25f)) < 0.01f);
}

TEST_CASE ("Chain Master 1-Shot MIDI trigger runs to End Marker and holds")
{
    ChainMasterProcessor processor;
    processor.prepareToPlay (48000.0, 512);
    processor.setShape ({
        { 0.0f, 0.10f, 0.0f, ChainMasterProcessor::PointWeight::Hard },
        { 0.5f, 0.40f, 0.0f, ChainMasterProcessor::PointWeight::Hard },
        { 1.0f, 1.0f, 0.0f, ChainMasterProcessor::PointWeight::Hard }
    });
    setDenormalizedParameter (processor, "lfo_mode", 1.0f); // Hertz
    setDenormalizedParameter (processor, "free_rate_hz", 50.0f); // 20ms cycle
    setDenormalizedParameter (processor, "trigger_mode", 1.0f); // MIDI
    setDenormalizedParameter (processor, "looping", 0.0f); // 1-Shot
    setDenormalizedParameter (processor, "end_marker", 0.5f);
    setDenormalizedParameter (processor, "smooth", 0.0f);
    setDenormalizedParameter (processor, "mix", 100.0f);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);

    for (int block = 0; block < 4; ++block)
    {
        for (int s = 0; s < 512; ++s)
        {
            buffer.setSample (0, s, 1.0f);
            buffer.setSample (1, s, 1.0f);
        }
        processor.processBlock (buffer, midi);
        midi.clear();
    }

    // After >20ms, 1-shot must have stopped and held at end_marker (0.5 => gain ~0.40).
    CHECK (std::abs (buffer.getSample (0, 500) - 0.40f) < 0.05f);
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

    CHECK (countSidechainConnections() == 0);

    REQUIRE (engine.setChainMasterSidechainTrack (1, deviceId, 2));
    CHECK (engine.chainMasterSidechainTrack (1, deviceId) == 2);
    CHECK (countSidechainConnections() == 2);

    REQUIRE (engine.setChainMasterSidechainTrack (1, deviceId, 1));
    CHECK (engine.chainMasterSidechainTrack (1, deviceId) == 0);
    CHECK (countSidechainConnections() == 0);
}

TEST_CASE ("Chain Master editor hosts VolumeShaper wave editor, trigger controls, band split, and sidechain selector")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    ChainMasterProcessor processor;
    int selectedFromUi = -1;
    processor.sidechainSourcesProvider = [] ()
    {
        return std::vector<std::pair<int, juce::String>> {
            { 0, "None (Sync / Int)" },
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
    CHECK (editor->getWidth() == 760);
    CHECK (editor->getHeight() == 500);

    mx::MxPluginShell* shell = nullptr;
    mx::MxComboBox* preset = nullptr;
    mx::MxComboBox* sidechainBox = nullptr;
    mx::MxComboBox* divisionBox = nullptr;
    mx::MxComboBox* algoBox = nullptr;
    mx::MxGlassDisplay* display = nullptr;
    std::vector<StereoLevelMeter*> meters;
    std::function<void (juce::Component&)> visit = [&] (juce::Component& parent)
    {
        if (auto* candidate = dynamic_cast<mx::MxPluginShell*> (&parent))
            shell = candidate;
        if (auto* glass = dynamic_cast<mx::MxGlassDisplay*> (&parent))
            display = glass;
        if (auto* combo = dynamic_cast<mx::MxComboBox*> (&parent))
        {
            if (combo->getName() == "preset")
                preset = combo;
            else if (combo->getName() == "sidechain_source")
                sidechainBox = combo;
            else if (combo->getName() == "division_sync")
                divisionBox = combo;
            else if (combo->getName() == "audio_algo_box")
                algoBox = combo;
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
    REQUIRE (divisionBox != nullptr);
    REQUIRE (algoBox != nullptr);
    REQUIRE (display != nullptr);
    REQUIRE (meters.size() == 3);
    CHECK (shell->arePresetControlsVisible());
    CHECK (preset->getComboBox().getNumItems() >= 4);
    REQUIRE (sidechainBox->getComboBox().getNumItems() == 3);
    CHECK (divisionBox->getComboBox().getNumItems() == 17);
    CHECK (algoBox->getComboBox().getNumItems() == 3);

    // Select Track 2 ("Kick", item ID 2 + 1 = 3).
    sidechainBox->getComboBox().setSelectedId (3, juce::sendNotificationSync);
    CHECK (selectedFromUi == 2);
    CHECK (processor.getSidechainSourceTrackId() == 2);
}

TEST_CASE ("Chain Master SC Listen auditions incoming sidechain audio and flashes trigger feedback")
{
    ChainMasterProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    processor.setSidechainSourceTrackId (2);
    setDenormalizedParameter (processor, "trigger_mode", 2.0f); // Audio trigger
    setDenormalizedParameter (processor, "sc_listen", 1.0f);    // Audition sidechain

    juce::AudioBuffer<float> buffer (4, 256);
    for (int i = 0; i < 256; ++i)
    {
        buffer.setSample (0, i, 0.0f);
        buffer.setSample (1, i, 0.0f);
        buffer.setSample (2, i, 0.65f);
        buffer.setSample (3, i, 0.65f);
    }
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);

    CHECK (std::abs (buffer.getSample (0, 128) - 0.65f) < 0.01f);
    CHECK (std::abs (buffer.getSample (1, 128) - 0.65f) < 0.01f);
    CHECK (processor.sidechainLevel() > 0.4f);
    CHECK (processor.triggerFlashLevel() > 0.5f);
}
