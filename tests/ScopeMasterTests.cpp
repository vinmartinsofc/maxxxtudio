#include "ScopeMasterProcessor.h"
#include "AudioEngine.h"
#include "MxPluginShell.h"
#include "MxGlassDisplay.h"
#include "MxTabBar.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>
#include <memory>

namespace
{
juce::Component* findComponent (juce::Component& parent, const juce::String& name)
{
    if (parent.getName() == name)
        return &parent;

    for (int index = 0; index < parent.getNumChildComponents(); ++index)
        if (auto* found = findComponent (*parent.getChildComponent (index), name))
            return found;
    return nullptr;
}
}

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

TEST_CASE ("Scope Master publishes a real-time spectrum without changing the signal")
{
    ScopeMasterProcessor processor;
    processor.prepareToPlay (48000.0, ScopeMasterProcessor::spectrumFftSize);

    juce::AudioBuffer<float> buffer (2, ScopeMasterProcessor::spectrumFftSize);
    constexpr float frequency = 1500.0f;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto value = 0.5f * std::sin (
            juce::MathConstants<float>::twoPi * frequency
            * static_cast<float> (sample) / 48000.0f);
        buffer.setSample (0, sample, value);
        buffer.setSample (1, sample, value);
    }
    const auto original = buffer;
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            CHECK (buffer.getSample (channel, sample) == original.getSample (channel, sample));

    std::array<float, ScopeMasterProcessor::spectrumBinCount> spectrum {};
    REQUIRE (processor.copySpectrumSnapshot (
        spectrum.data(), static_cast<int> (spectrum.size())) == spectrum.size());
    const int expectedBin = juce::roundToInt (
        frequency * ScopeMasterProcessor::spectrumFftSize / 48000.0f);
    const auto peakBin = static_cast<int> (
        std::distance (spectrum.begin(), std::max_element (spectrum.begin(), spectrum.end())));
    CHECK (peakBin == expectedBin);
    CHECK (spectrum[static_cast<std::size_t> (peakBin)] > 0.2f);
    CHECK (processor.getAnalysisSampleRate() == 48000.0);
}

TEST_CASE ("Scope Master shell preserves its controls at a fixed size")
{
    juce::ScopedJuceInitialiser_GUI gui;
    ScopeMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

    REQUIRE (editor != nullptr);
    REQUIRE (editor->getWidth() == 640);
    REQUIRE (editor->getHeight() == 360);
    REQUIRE_FALSE (editor->isResizable());

    auto* shell = dynamic_cast<mx::MxPluginShell*> (
        findComponent (*editor, "scope_shell"));
    REQUIRE (shell != nullptr);
    REQUIRE (shell->getSizeClass() == mx::MxSizeClass::M);
    auto* tabs = dynamic_cast<mx::MxTabBar*> (
        findComponent (*editor, "scope_view_tabs"));
    REQUIRE (tabs != nullptr);
    CHECK (tabs->getSelectedIndex() == 0);
    auto* spectrumDisplay = findComponent (*editor, "scope_spectrum_display");
    auto* stereoDisplay = findComponent (*editor, "scope_stereo_display");
    REQUIRE (spectrumDisplay != nullptr);
    REQUIRE (stereoDisplay != nullptr);
    CHECK_FALSE (spectrumDisplay->isVisible());
    CHECK_FALSE (stereoDisplay->isVisible());
    tabs->setSelectedIndex (1);
    CHECK (spectrumDisplay->isVisible());
    CHECK_FALSE (stereoDisplay->isVisible());
    tabs->setSelectedIndex (2);
    CHECK_FALSE (spectrumDisplay->isVisible());
    CHECK (stereoDisplay->isVisible());
    tabs->setSelectedIndex (0);

    const auto captureDirectory = juce::SystemStats::getEnvironmentVariable (
        "MAXXXTUDIO_SCOPE_MASTER_SCREENSHOTS", {});
    if (captureDirectory.isNotEmpty())
    {
        const juce::File outputDirectory (captureDirectory);
        REQUIRE (outputDirectory.createDirectory());
        processor.prepareToPlay (48000.0, 48000);
        juce::AudioBuffer<float> signal (2, 48000);
        for (int sample = 0; sample < signal.getNumSamples(); ++sample)
        {
            const auto time = static_cast<float> (sample) / signal.getNumSamples();
            signal.setSample (
                0, sample, 0.35f * std::sin (time * juce::MathConstants<float>::twoPi));
            signal.setSample (
                1, sample, 0.60f * std::sin (time * juce::MathConstants<float>::twoPi));
        }
        juce::MidiBuffer midi;
        processor.processBlock (signal, midi);
        editor->addToDesktop (juce::ComponentPeer::windowIsTemporary);
        editor->setVisible (true);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        editor->repaint();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        const auto image = editor->createComponentSnapshot (
            editor->getLocalBounds(), {}, true);
        REQUIRE (image.isValid());
        const auto screenshot = outputDirectory.getChildFile ("Scope-Master-M.png");
        if (screenshot.existsAsFile())
            REQUIRE (screenshot.deleteFile());
        auto stream = screenshot.createOutputStream();
        REQUIRE (stream != nullptr);
        juce::PNGImageFormat png;
        REQUIRE (png.writeImageToStream (image, *stream));
    }

    auto* freezeButton = dynamic_cast<juce::TextButton*> (
        findComponent (*editor, "scope_freeze_button"));
    REQUIRE (freezeButton);
    REQUIRE (freezeButton->isVisible());
    REQUIRE (freezeButton->getButtonText() == "FREEZE DISPLAY");
    freezeButton->setToggleState (true, juce::dontSendNotification);
    freezeButton->onClick();
    REQUIRE (freezeButton->getButtonText() == "RESUME DISPLAY");

    auto* meter = findComponent (*editor, "scope_meter");
    REQUIRE (meter != nullptr);
    REQUIRE_FALSE (meter->isVisible());
    freezeButton->setToggleState (false, juce::dontSendNotification);
    freezeButton->onClick();
    REQUIRE (freezeButton->getButtonText() == "FREEZE DISPLAY");
    REQUIRE (meter->isVisible());

    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    const auto deviceId = engine.addNativeEffect (1, AudioEngine::scopeMasterPluginIdentifier);
    REQUIRE (deviceId > 0);
    const auto devices = engine.devices (1);
    REQUIRE (devices.size() == 1);
    REQUIRE (devices.front().name == "Scope Master");
}
