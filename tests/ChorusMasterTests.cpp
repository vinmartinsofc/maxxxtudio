#include "AudioEngine.h"
#include "ChorusMasterProcessor.h"
#include "MxComboBox.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <memory>

namespace
{
void set (ChorusMasterProcessor& processor, const juce::String& id, float value)
{
    processor.setParameterValue (id, value);
}

void process (ChorusMasterProcessor& processor, juce::AudioBuffer<float>& buffer)
{
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
}

juce::Component* findNamedComponent (juce::Component& root, const juce::String& name)
{
    if (root.getName() == name)
        return &root;
    for (int index = 0; index < root.getNumChildComponents(); ++index)
        if (auto* match = findNamedComponent (*root.getChildComponent (index), name))
            return match;
    return nullptr;
}
}

TEST_CASE ("Chorus Master dry mix and bypass preserve the input", "[chorus-master]")
{
    for (const auto bypass : { false, true })
    {
        ChorusMasterProcessor processor;
        set (processor, "mix", 0.0f);
        set (processor, "bypass", bypass ? 1.0f : 0.0f);
        processor.prepareToPlay (48000.0, 512);

        juce::AudioBuffer<float> buffer (2, 512);
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                buffer.setSample (channel, sample,
                    std::sin (static_cast<float> (sample) * 0.037f + channel * 0.2f));
        const auto input = buffer;
        process (processor, buffer);

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                CHECK (buffer.getSample (channel, sample) == input.getSample (channel, sample));
    }
}

TEST_CASE ("Chorus Master produces smooth stereo modulation", "[chorus-master]")
{
    ChorusMasterProcessor processor;
    set (processor, "rate", 0.8f);
    set (processor, "depth", 1.0f);
    set (processor, "delay", 16.0f);
    set (processor, "width", 1.0f);
    set (processor, "feedback", 0.35f);
    set (processor, "mix", 1.0f);
    processor.prepareToPlay (48000.0, 1024);

    juce::AudioBuffer<float> buffer (2, 48000);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto value = 0.3f * std::sin (
            2.0f * 3.14159265358979323846f * 220.0f * sample / 48000.0f);
        buffer.setSample (0, sample, value);
        buffer.setSample (1, sample, value);
    }
    process (processor, buffer);

    double leftRightDifference = 0.0;
    double outputEnergy = 0.0;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto left = buffer.getSample (0, sample);
        const auto right = buffer.getSample (1, sample);
        CHECK (std::isfinite (left));
        CHECK (std::isfinite (right));
        leftRightDifference += std::abs (left - right);
        outputEnergy += static_cast<double> (left) * left + static_cast<double> (right) * right;
    }
    CHECK (leftRightDifference / buffer.getNumSamples() > 0.01);
    CHECK (outputEnergy > 1.0);
    CHECK (processor.phase() >= 0.0f);
    CHECK (processor.phase() < 1.0f);
}

TEST_CASE ("Chorus Master stores its parameters and registers as a native effect",
           "[chorus-master]")
{
    ChorusMasterProcessor processor;
    set (processor, "mode", 1.0f);
    set (processor, "rate_mode", 1.0f);
    set (processor, "division", 4.0f);
    set (processor, "depth", 0.72f);

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    ChorusMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (restored.getParameters().getRawParameterValue ("mode")->load() == 1.0f);
    CHECK (restored.getParameters().getRawParameterValue ("rate_mode")->load() == 1.0f);
    CHECK (restored.getParameters().getRawParameterValue ("division")->load() == 4.0f);
    CHECK (restored.getParameters().getRawParameterValue ("depth")->load()
           == Catch::Approx (0.72f).margin (0.001f));

    AudioEngine engine;
    engine.addTrack (72, roll::TrackType::Audio);
    const auto deviceId = engine.addNativeEffect (
        72, AudioEngine::chorusMasterPluginIdentifier);
    REQUIRE (deviceId > 0);
    const auto devices = engine.devices (72);
    REQUIRE (devices.size() == 1);
    CHECK (devices.front().pluginIdentifier == AudioEngine::chorusMasterPluginIdentifier);
    CHECK (devices.front().name == "Chorus Master");
}

TEST_CASE ("Chorus Master editor creates its MxUi shell and controls", "[chorus-master]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    ChorusMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);
    CHECK (editor->getWidth() == 460);
    CHECK (editor->getHeight() == 300);
    CHECK (findNamedComponent (*editor, "chorus_master_controls") != nullptr);
    CHECK (findNamedComponent (*editor, "chorus_motion_display") != nullptr);
    CHECK (findNamedComponent (*editor, "rate") != nullptr);
    CHECK (findNamedComponent (*editor, "bypass") != nullptr);
    auto* preset = dynamic_cast<mx::MxComboBox*> (
        findNamedComponent (*editor, "preset"));
    REQUIRE (preset != nullptr);
    CHECK (preset->getComboBox().getNumItems() >= 5);
    CHECK (preset->getComboBox().getItemText (1).startsWith ("Subtle Width"));
    CHECK (preset->getSelectedId() == 1);
    preset->getComboBox().setSelectedId (2, juce::sendNotificationSync);
    CHECK (preset->getSelectedId() == 2);
    CHECK (std::abs (processor.getParameters().getRawParameterValue ("depth")->load()
                     - 0.25f) < 0.001f);
}
