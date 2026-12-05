#include "ScopeMasterProcessor.h"
#include "AudioEngine.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <memory>

TEST_CASE ("Scope Master passes audio through and captures left and right waveforms")
{
    ScopeMasterProcessor processor;
    processor.prepareToPlay (1000.0, 8);

    juce::AudioBuffer<float> buffer (2, 8);
    juce::MidiBuffer midi;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, sample < 4 ? -0.25f : 0.5f);
        buffer.setSample (1, sample, sample < 4 ? 0.75f : -0.125f);
    }

    processor.processBlock (buffer, midi);

    REQUIRE (std::abs (processor.consumePeak (0) - 0.5f) < 0.0001f);
    REQUIRE (std::abs (processor.consumePeak (1) - 0.75f) < 0.0001f);
    REQUIRE (processor.consumePeak (0) == 0.0f);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto expected = channel == 0
                ? (sample < 4 ? -0.25f : 0.5f)
                : (sample < 4 ? 0.75f : -0.125f);
            REQUIRE (buffer.getSample (channel, sample) == expected);
        }

    std::array<ScopeMasterProcessor::ScopeColumn, 8> snapshot {};
    REQUIRE (processor.copyScopeSnapshot (snapshot.data(), static_cast<int> (snapshot.size())) == 2);
    REQUIRE (std::abs (snapshot[0].minimum[0] + 0.25f) < 0.0001f);
    REQUIRE (std::abs (snapshot[0].maximum[0] + 0.25f) < 0.0001f);
    REQUIRE (std::abs (snapshot[0].minimum[1] - 0.75f) < 0.0001f);
    REQUIRE (std::abs (snapshot[0].maximum[1] - 0.75f) < 0.0001f);
    REQUIRE (std::abs (snapshot[1].minimum[0] - 0.5f) < 0.0001f);
    REQUIRE (std::abs (snapshot[1].maximum[0] - 0.5f) < 0.0001f);
    REQUIRE (std::abs (snapshot[1].minimum[1] + 0.125f) < 0.0001f);
    REQUIRE (std::abs (snapshot[1].maximum[1] + 0.125f) < 0.0001f);
}

TEST_CASE ("Scope Master integrates as a native effect with a freeze-only editor")
{
    juce::ScopedJuceInitialiser_GUI gui;
    ScopeMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

    REQUIRE (editor != nullptr);
    REQUIRE (editor->getWidth() == 900);
    REQUIRE_FALSE (editor->isResizable());

    juce::TextButton* freezeButton = nullptr;
    for (int index = 0; index < editor->getNumChildComponents(); ++index)
        if (auto* button = dynamic_cast<juce::TextButton*> (editor->getChildComponent (index)))
            freezeButton = button;

    REQUIRE (freezeButton != nullptr);
    REQUIRE (freezeButton->getButtonText() == "FREEZE DISPLAY");
    freezeButton->setToggleState (true, juce::sendNotificationSync);
    REQUIRE (freezeButton->getButtonText() == "RESUME DISPLAY");

    juce::Component* meter = nullptr;
    for (int index = 0; index < editor->getNumChildComponents(); ++index)
        if (editor->getChildComponent (index)->getName() == "scope_meter")
            meter = editor->getChildComponent (index);
    REQUIRE (meter != nullptr);
    REQUIRE_FALSE (meter->isVisible());

    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    const auto deviceId = engine.addNativeEffect (1, AudioEngine::scopeMasterPluginIdentifier);
    REQUIRE (deviceId > 0);
    const auto devices = engine.devices (1);
    REQUIRE (devices.size() == 1);
    REQUIRE (devices.front().name == "Scope Master");
}
