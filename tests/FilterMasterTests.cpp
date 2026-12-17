#include "FilterMasterProcessor.h"
#include "MxLayoutTokens.h"
#include "MxPluginShell.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace
{
void set (FilterMasterProcessor& processor, const juce::String& id, float value)
{
    processor.setParameterValue (id, value);
}

float processSine (FilterMasterProcessor& processor, float frequency)
{
    constexpr double sampleRate = 48000.0;
    constexpr int sampleCount = 8192;
    processor.prepareToPlay (sampleRate, 512);
    juce::AudioBuffer<float> buffer (2, sampleCount);
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto value = static_cast<float> (0.5 * std::sin (2.0 * std::numbers::pi
            * static_cast<double> (frequency) * sample / sampleRate));
        buffer.setSample (0, sample, value);
        buffer.setSample (1, sample, value);
    }
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);

    double energy = 0.0;
    constexpr int analysisStart = sampleCount / 2;
    for (int sample = analysisStart; sample < sampleCount; ++sample)
        energy += static_cast<double> (buffer.getSample (0, sample))
                * static_cast<double> (buffer.getSample (0, sample));
    return static_cast<float> (std::sqrt (energy / (sampleCount - analysisStart)));
}

juce::ComboBox* findComboBox (juce::Component& root, const juce::String& name)
{
    if (root.getName() == name)
        if (auto* combo = dynamic_cast<juce::ComboBox*> (&root))
            return combo;
    for (int index = 0; index < root.getNumChildComponents(); ++index)
        if (auto* result = findComboBox (*root.getChildComponent (index), name))
            return result;
    return nullptr;
}
}

TEST_CASE ("Filter Master exposes a single basic filter without LFO or multi-band routing",
           "[filter-master]")
{
    FilterMasterProcessor processor;
    auto& parameters = processor.getParameters();

    REQUIRE (parameters.getParameter ("type") != nullptr);
    REQUIRE (parameters.getParameter ("slope") != nullptr);
    REQUIRE (parameters.getParameter ("cutoff") != nullptr);
    REQUIRE (parameters.getParameter ("q") != nullptr);
    REQUIRE (parameters.getParameter ("gain") != nullptr);
    REQUIRE (parameters.getParameter ("mix") != nullptr);
    REQUIRE (parameters.getParameter ("output_gain_db") != nullptr);
    REQUIRE (parameters.getParameter ("bypass") != nullptr);

    // Multi-filter, routing, LFO, and envelope modulation parameters must be removed.
    CHECK (parameters.getParameter ("filter_1_cutoff") == nullptr);
    CHECK (parameters.getParameter ("filter_2_cutoff") == nullptr);
    CHECK (parameters.getParameter ("routing") == nullptr);
    CHECK (parameters.getParameter ("lfo_sync") == nullptr);
    CHECK (parameters.getParameter ("lfo_rate_hz") == nullptr);
    CHECK (parameters.getParameter ("lfo_division") == nullptr);
    CHECK (parameters.getParameter ("env_attack_ms") == nullptr);
    CHECK (parameters.getParameter ("env_release_ms") == nullptr);
}

TEST_CASE ("Filter Master cutoff, slope, mix, and bypass shape audio cleanly",
           "[filter-master]")
{
    FilterMasterProcessor processor;
    set (processor, "type", 0.0f);
    set (processor, "cutoff", 1000.0f);
    set (processor, "q", 0.707f);
    set (processor, "slope", 1.0f);
    set (processor, "mix", 100.0f);

    const auto passband = processSine (processor, 100.0f);
    const auto stopband12 = processSine (processor, 10000.0f);
    REQUIRE (passband > 0.25f);
    REQUIRE (stopband12 < passband * 0.08f);

    set (processor, "slope", 3.0f);
    const auto stopband48 = processSine (processor, 10000.0f);
    REQUIRE (stopband48 < stopband12 * 0.2f);

    set (processor, "mix", 0.0f);
    const auto dryMix = processSine (processor, 10000.0f);
    CHECK (std::abs (dryMix - passband) < 0.05f);

    set (processor, "mix", 100.0f);
    set (processor, "bypass", 1.0f);
    const auto bypassed = processSine (processor, 10000.0f);
    CHECK (std::abs (bypassed - passband) < 0.05f);
}

TEST_CASE ("Filter Master band-pass, notch, and shelf modes remain finite",
           "[filter-master]")
{
    for (int type = 2; type <= 5; ++type)
    {
        FilterMasterProcessor processor;
        set (processor, "type", static_cast<float> (type));
        set (processor, "slope", 1.0f);
        set (processor, "cutoff", 1200.0f);
        set (processor, "q", 1.4f);
        set (processor, "gain", 6.0f);
        set (processor, "mix", 100.0f);
        processor.prepareToPlay (48000.0, 256);

        juce::AudioBuffer<float> impulse (2, 256);
        impulse.clear();
        impulse.setSample (0, 0, 0.5f);
        impulse.setSample (1, 0, 0.5f);
        juce::MidiBuffer midi;
        processor.processBlock (impulse, midi);

        for (int channel = 0; channel < impulse.getNumChannels(); ++channel)
            CHECK (std::all_of (
                impulse.getReadPointer (channel),
                impulse.getReadPointer (channel) + impulse.getNumSamples(),
                [] (float sample) { return std::isfinite (sample); }));
    }
}

TEST_CASE ("Filter Master preserves parameters and publishes spectrum snapshots",
           "[filter-master]")
{
    FilterMasterProcessor processor;
    set (processor, "type", 5.0f);
    set (processor, "cutoff", 4200.0f);
    set (processor, "gain", 5.5f);
    set (processor, "mix", 80.0f);
    juce::MemoryBlock state;
    processor.getStateInformation (state);

    FilterMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (restored.getParameterValue ("type") == 5.0f);
    REQUIRE (std::abs (restored.getParameterValue ("cutoff") - 4200.0f) < 0.1f);
    REQUIRE (std::abs (restored.getParameterValue ("gain") - 5.5f) < 0.05f);
    REQUIRE (std::abs (restored.getParameterValue ("mix") - 80.0f) < 0.1f);

    restored.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buffer (2, FilterMasterProcessor::spectrumBufferSize + 1);
    buffer.clear();
    buffer.setSample (0, 0, 0.5f);
    buffer.setSample (1, 0, 0.5f);
    juce::MidiBuffer midi;
    restored.processBlock (buffer, midi);
    std::array<float, FilterMasterProcessor::spectrumBufferSize> snapshot {};
    REQUIRE (restored.copySpectrumSnapshot (snapshot.data(),
                                             FilterMasterProcessor::spectrumBufferSize));
    REQUIRE (std::all_of (snapshot.begin(), snapshot.end(),
                          [] (float sample) { return std::isfinite (sample); }));
}

TEST_CASE ("Filter Master editor creates its compact MxUi shell and basic controls",
           "[filter-master][mx-ui]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    FilterMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

    REQUIRE (editor != nullptr);
    CHECK (editor->getWidth() == mx::MxLayoutTokens::chainSizeMWidth);
    CHECK (editor->getHeight() == mx::MxLayoutTokens::chainSizeMHeight);
    auto* shell = dynamic_cast<mx::MxPluginShell*> (editor->getChildComponent (0));
    REQUIRE (shell != nullptr);
    CHECK (shell->arePresetControlsVisible());

    auto* preset = findComboBox (*editor, "preset");
    REQUIRE (preset != nullptr);
    CHECK (preset->getNumItems() >= 5);
    preset->setSelectedId (2, juce::sendNotificationSync);
    CHECK (preset->getTooltip() == "Subsonic Cut");
    CHECK (std::abs (processor.getParameterValue ("cutoff") - 30.0f) < 0.01f);

    CHECK (findComboBox (*editor, "filter_type") != nullptr);
    CHECK (findComboBox (*editor, "filter_slope") != nullptr);
    CHECK (findComboBox (*editor, "lfo_division") == nullptr);

    for (const auto size : std::array<juce::Point<int>, 3> {{
             { mx::MxLayoutTokens::chainSizeSWidth, mx::MxLayoutTokens::chainSizeSHeight },
             { mx::MxLayoutTokens::chainSizeMWidth, mx::MxLayoutTokens::chainSizeMHeight },
             { mx::MxLayoutTokens::chainSizeLWidth, mx::MxLayoutTokens::chainSizeLHeight }
         }})
    {
        editor->setSize (size.x, size.y);
        juce::Image resizedImage (juce::Image::ARGB, size.x, size.y, true);
        juce::Graphics resizedGraphics (resizedImage);
        editor->paintEntireComponent (resizedGraphics, true);
        CHECK (shell->getDisplayBounds().getHeight() >= 96);
        CHECK (shell->getDisplayBounds().getBottom() <= shell->getBodyBounds().getY());
    }
}
