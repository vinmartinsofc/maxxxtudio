#include "EchoMasterProcessor.h"
#include "AudioEngine.h"
#include <catch2/catch_test_macros.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <memory>

namespace
{
void set (EchoMasterProcessor& processor, const juce::String& id, float value)
{
    processor.setParameterValue (id, value);
}

void processImpulse (EchoMasterProcessor& processor, juce::AudioBuffer<float>& buffer)
{
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
}
}

TEST_CASE ("Echo Master single, dual, and ping-pong modes produce timed echoes",
           "[echo-master]")
{
    EchoMasterProcessor processor;
    set (processor, "sync_mode", 2.0f);
    set (processor, "style", 22.0f);
    set (processor, "delay_ms", 10.0f);
    set (processor, "delay_right_ms", 20.0f);
    set (processor, "mix", 100.0f);
    set (processor, "feedback", 50.0f);
    processor.prepareToPlay (1000.0, 256);

    juce::AudioBuffer<float> single (2, 40);
    single.clear();
    single.setSample (0, 0, 1.0f);
    processImpulse (processor, single);
    REQUIRE (single.getSample (0, 10) > 0.1f);

    set (processor, "mode", 1.0f);
    processor.prepareToPlay (1000.0, 256);
    juce::AudioBuffer<float> dual (2, 40);
    dual.clear();
    dual.setSample (0, 0, 1.0f);
    dual.setSample (1, 0, 1.0f);
    processImpulse (processor, dual);
    REQUIRE (dual.getSample (0, 10) > 0.1f);
    REQUIRE (std::abs (dual.getSample (1, 10)) < 0.01f);
    REQUIRE (dual.getSample (1, 20) > 0.1f);

    set (processor, "mode", 2.0f);
    set (processor, "delay_right_ms", 10.0f);
    processor.prepareToPlay (1000.0, 256);
    juce::AudioBuffer<float> pingPong (2, 40);
    pingPong.clear();
    pingPong.setSample (0, 0, 1.0f);
    processImpulse (processor, pingPong);
    REQUIRE (pingPong.getSample (0, 10) > 0.1f);
    REQUIRE (pingPong.getSample (1, 20) > 0.05f);

    processor.prepareToPlay (1000.0, 256);
    juce::AudioBuffer<float> mono (1, 40);
    mono.clear();
    mono.setSample (0, 0, 1.0f);
    processImpulse (processor, mono);
    REQUIRE (mono.getSample (0, 10) > 0.1f);
}

TEST_CASE ("Echo Master rhythm taps are editable and tempo synchronized", "[echo-master]")
{
    EchoMasterProcessor processor;
    set (processor, "mode", 3.0f);
    set (processor, "sync_mode", 1.0f);
    set (processor, "tempo_bpm", 120.0f);
    set (processor, "repeat_count", 1.0f);
    set (processor, "tap_time_0", 0.25f);
    set (processor, "tap_level_0", 1.0f);
    set (processor, "feedback", 0.0f);
    set (processor, "mix", 100.0f);
    set (processor, "style", 22.0f);
    processor.prepareToPlay (1000.0, 256);

    juce::AudioBuffer<float> buffer (2, 180);
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);
    buffer.setSample (1, 0, 1.0f);
    processImpulse (processor, buffer);
    REQUIRE (buffer.getSample (0, 125) > 0.1f);
    REQUIRE (buffer.getSample (1, 125) > 0.1f);
}

TEST_CASE ("Echo Master saves and restores named rhythm patterns", "[echo-master]")
{
    EchoMasterProcessor processor;
    set (processor, "mode", 3.0f);
    set (processor, "repeat_count", 2.0f);
    set (processor, "pattern_length_beats", 3.0f);
    set (processor, "tap_time_0", 0.25f);
    set (processor, "tap_level_0", 0.4f);

    REQUIRE (processor.saveRhythmPattern ("Offbeat"));
    CHECK (processor.getSavedRhythmPatternNames().contains ("Offbeat"));
    CHECK_FALSE (processor.saveRhythmPattern ("  "));

    set (processor, "repeat_count", 1.0f);
    set (processor, "pattern_length_beats", 1.0f);
    set (processor, "tap_time_0", 0.5f);
    REQUIRE (processor.loadRhythmPattern ("offbeat"));
    CHECK (processor.getParameters().getRawParameterValue ("mode")->load() == 3.0f);
    CHECK (processor.getParameters().getRawParameterValue ("repeat_count")->load() == 2.0f);
    CHECK (std::abs (processor.getParameters().getRawParameterValue ("tap_time_0")->load()
                     - 0.25f) < 0.001f);

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    EchoMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (restored.getSavedRhythmPatternNames().contains ("Offbeat"));
}

TEST_CASE ("Echo Master bounds its feedback and is registered as a native effect",
           "[echo-master]")
{
    AudioEngine engine;
    engine.addTrack (41, roll::TrackType::Audio);
    const auto deviceId = engine.addNativeEffect (41, AudioEngine::echoMasterPluginIdentifier);
    REQUIRE (deviceId > 0);
    const auto devices = engine.devices (41);
    REQUIRE (devices.size() == 1);
    CHECK (devices.front().pluginIdentifier == AudioEngine::echoMasterPluginIdentifier);
    CHECK (devices.front().name == "Echo Master");

    EchoMasterProcessor processor;
    set (processor, "sync_mode", 2.0f);
    set (processor, "delay_ms", 1.0f);
    set (processor, "feedback", 100.0f);
    set (processor, "mix", 100.0f);
    set (processor, "style", 22.0f);
    processor.prepareToPlay (1000.0, 2048);
    juce::AudioBuffer<float> buffer (2, 2048);
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);
    processImpulse (processor, buffer);
    CHECK (processor.getOutputPeakLeft() < 2.0f);
    CHECK (processor.getOutputPeakRight() < 2.0f);
}

TEST_CASE ("Echo Master feedback decays instead of sustaining indefinitely", "[echo-master]")
{
    EchoMasterProcessor processor;
    set (processor, "sync_mode", 2.0f);
    set (processor, "delay_ms", 1.0f);
    set (processor, "feedback", 100.0f);
    set (processor, "mix", 100.0f);
    set (processor, "style", 22.0f);
    processor.prepareToPlay (1000.0, 2048);

    juce::AudioBuffer<float> buffer (2, 1024);
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);
    processImpulse (processor, buffer);

    CHECK (std::abs (buffer.getSample (0, 1000)) < 0.01f);
    CHECK (processor.getOutputPeakLeft() < 2.0f);
}

TEST_CASE ("Echo Master keeps dry gain independent and serializes mode and taps",
           "[echo-master]")
{
    EchoMasterProcessor processor;
    set (processor, "sync_mode", 2.0f);
    set (processor, "mix", 0.0f);
    set (processor, "input_gain_db", -24.0f);
    set (processor, "output_gain_db", 18.0f);
    processor.prepareToPlay (44100.0, 32);
    juce::AudioBuffer<float> dry (2, 1);
    dry.setSample (0, 0, 0.25f);
    dry.setSample (1, 0, -0.5f);
    processImpulse (processor, dry);
    REQUIRE (std::abs (dry.getSample (0, 0) - 0.25f) < 0.001f);
    REQUIRE (std::abs (dry.getSample (1, 0) + 0.5f) < 0.001f);

    set (processor, "mode", 3.0f);
    set (processor, "tap_time_7", 3.25f);
    juce::MemoryBlock state;
    processor.getStateInformation (state);
    EchoMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (restored.getParameters().getRawParameterValue ("mode")->load() == 3.0f);
    REQUIRE (std::abs (restored.getParameters().getRawParameterValue ("tap_time_7")->load()
                       - 3.25f) < 0.001f);
}

TEST_CASE ("Echo Master editor exposes all control groups at once",
           "[echo-master]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    EchoMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor->getWidth() == 900);
    REQUIRE (editor->getHeight() == 620);
    juce::Component* rhythmEditor = nullptr;
    juce::ComboBox* modeSelector = nullptr;
    juce::ComboBox* patternSelector = nullptr;
    juce::TextButton* saveButton = nullptr;
    juce::Slider* tweakSlider = nullptr;
    juce::Slider* styleSlider = nullptr;
    juce::ComboBox* divisionSelector = nullptr;
    bool hasTweakTab = false;
    bool hasStyleTab = false;
    for (int i = 0; i < editor->getNumChildComponents(); ++i)
    {
        auto* child = editor->getChildComponent (i);
        if (child->getName() == "rhythm_editor")
            rhythmEditor = child;
        if (child->getName() == "mode")
            modeSelector = dynamic_cast<juce::ComboBox*> (child);
        if (child->getName() == "rhythm_preset")
            patternSelector = dynamic_cast<juce::ComboBox*> (child);
        if (child->getName() == "save_pattern")
            saveButton = dynamic_cast<juce::TextButton*> (child);
        if (child->getName() == "width")
            tweakSlider = dynamic_cast<juce::Slider*> (child);
        if (child->getName() == "low_eq_gain")
            styleSlider = dynamic_cast<juce::Slider*> (child);
        if (child->getName() == "division_left")
            divisionSelector = dynamic_cast<juce::ComboBox*> (child);
        hasTweakTab |= child->getName() == "tweak";
        hasStyleTab |= child->getName() == "style_edit";
    }
    REQUIRE (rhythmEditor != nullptr);
    REQUIRE (modeSelector != nullptr);
    REQUIRE (patternSelector != nullptr);
    REQUIRE (saveButton != nullptr);
    REQUIRE (tweakSlider != nullptr);
    REQUIRE (styleSlider != nullptr);
    REQUIRE (divisionSelector != nullptr);
    CHECK_FALSE (hasTweakTab);
    CHECK_FALSE (hasStyleTab);
    CHECK (rhythmEditor->isVisible());
    CHECK (patternSelector->isVisible());
    CHECK (saveButton->isVisible());
    CHECK (tweakSlider->isVisible());
    CHECK (styleSlider->isVisible());
    CHECK (divisionSelector->isVisible());
}
