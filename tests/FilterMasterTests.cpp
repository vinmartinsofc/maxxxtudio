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

void disableOtherFilters (FilterMasterProcessor& processor)
{
    for (int index = 2; index <= FilterMasterProcessor::filterCount; ++index)
        set (processor, "filter_" + juce::String (index) + "_enabled", 0.0f);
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

TEST_CASE ("Filter Master exposes four stable filters and modulation parameters",
           "[filter-master]")
{
    FilterMasterProcessor processor;
    auto& parameters = processor.getParameters();
    for (int index = 1; index <= FilterMasterProcessor::filterCount; ++index)
    {
        const auto prefix = "filter_" + juce::String (index) + "_";
        REQUIRE (parameters.getParameter (prefix + "enabled") != nullptr);
        REQUIRE (parameters.getParameter (prefix + "cutoff") != nullptr);
        REQUIRE (parameters.getParameter (prefix + "q") != nullptr);
        REQUIRE (parameters.getParameter (prefix + "drive") != nullptr);
        REQUIRE (parameters.getParameter (prefix + "lfo_cutoff_amount") != nullptr);
        REQUIRE (parameters.getParameter (prefix + "env_cutoff_amount") != nullptr);
    }
    REQUIRE (parameters.getParameter ("routing") != nullptr);
    REQUIRE (parameters.getParameter ("lfo_rate_hz") != nullptr);
    REQUIRE (parameters.getParameter ("lfo_sync") != nullptr);
    REQUIRE (parameters.getParameter ("env_attack_ms") != nullptr);
}

TEST_CASE ("Filter Master low-pass cutoff and selectable slopes shape the signal",
           "[filter-master]")
{
    FilterMasterProcessor processor;
    set (processor, "filter_1_type", 0.0f);
    set (processor, "filter_1_cutoff", 1000.0f);
    set (processor, "filter_1_q", 0.707f);
    set (processor, "filter_1_drive", 0.0f);
    set (processor, "filter_1_slope", 1.0f);
    set (processor, "mix", 100.0f);
    disableOtherFilters (processor);

    const auto passband = processSine (processor, 100.0f);
    const auto stopband12 = processSine (processor, 10000.0f);
    REQUIRE (passband > 0.25f);
    REQUIRE (stopband12 < passband * 0.08f);

    set (processor, "filter_1_slope", 3.0f);
    const auto stopband48 = processSine (processor, 10000.0f);
    REQUIRE (stopband48 < stopband12 * 0.2f);
}

TEST_CASE ("Filter Master band-pass, notch, and shelf types remain finite",
           "[filter-master]")
{
    for (int type = 2; type <= 5; ++type)
    {
        FilterMasterProcessor processor;
        set (processor, "filter_1_type", static_cast<float> (type));
        set (processor, "filter_1_slope", 1.0f);
        set (processor, "filter_1_cutoff", 1200.0f);
        set (processor, "filter_1_q", 1.4f);
        set (processor, "filter_1_gain", 6.0f);
        set (processor, "mix", 100.0f);
        disableOtherFilters (processor);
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

TEST_CASE ("Filter Master serial and parallel routing have distinct behavior",
           "[filter-master]")
{
    FilterMasterProcessor processor;
    set (processor, "filter_1_type", 0.0f);
    set (processor, "filter_1_cutoff", 500.0f);
    set (processor, "filter_1_q", 0.707f);
    set (processor, "filter_1_slope", 1.0f);
    set (processor, "filter_2_enabled", 1.0f);
    set (processor, "filter_2_type", 1.0f);
    set (processor, "filter_2_cutoff", 2000.0f);
    set (processor, "filter_2_q", 0.707f);
    set (processor, "filter_2_slope", 1.0f);
    set (processor, "filter_3_enabled", 0.0f);
    set (processor, "filter_4_enabled", 0.0f);
    set (processor, "mix", 100.0f);

    set (processor, "routing", 0.0f);
    const auto serial = processSine (processor, 1000.0f);
    set (processor, "routing", 1.0f);
    const auto parallel = processSine (processor, 1000.0f);
    REQUIRE (serial < parallel * 0.5f);
    REQUIRE (parallel > 0.04f);
}

TEST_CASE ("Filter Master preserves parameters and publishes analyzer samples",
           "[filter-master]")
{
    FilterMasterProcessor processor;
    set (processor, "filter_3_type", 5.0f);
    set (processor, "filter_3_cutoff", 4200.0f);
    set (processor, "filter_3_env_cutoff_amount", 1.25f);
    set (processor, "routing", 1.0f);
    juce::MemoryBlock state;
    processor.getStateInformation (state);

    FilterMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (restored.getParameterValue ("filter_3_type") == 5.0f);
    REQUIRE (restored.getParameterValue ("filter_3_cutoff") == 4200.0f);
    REQUIRE (restored.getParameterValue ("filter_3_env_cutoff_amount") == 1.25f);
    REQUIRE (restored.getParameterValue ("routing") == 1.0f);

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

TEST_CASE ("Filter Master editor creates its MxUi shell and response display",
           "[filter-master][mx-ui]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    FilterMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

    REQUIRE (editor != nullptr);
    CHECK (editor->getWidth() == mx::MxLayoutTokens::filterSizeMWidth);
    CHECK (editor->getHeight() == mx::MxLayoutTokens::filterSizeMHeight);
    auto* shell = dynamic_cast<mx::MxPluginShell*> (editor->getChildComponent (0));
    REQUIRE (shell != nullptr);
    CHECK (shell->arePresetControlsVisible());
    auto* preset = findComboBox (*editor, "preset");
    REQUIRE (preset != nullptr);
    CHECK (preset->getNumItems() >= 5);
    const juce::StringArray presetNames {
        "Init", "Subsonic Cut", "Warm Low Pass", "Vocal Presence", "Resonant Sweep"
    };
    CHECK (preset->getWidth()
           == mx::MxPresetBar::selectorWidthForNames (presetNames));
    preset->setSelectedId (2, juce::sendNotificationSync);
    CHECK (preset->getTooltip() == "Subsonic Cut");
    CHECK (std::abs (processor.getParameterValue ("filter_1_cutoff") - 30.0f) < 0.01f);

    for (const auto size : std::array<juce::Point<int>, 3> {{
             { mx::MxLayoutTokens::filterSizeSWidth,
               mx::MxLayoutTokens::filterSizeSHeight },
             { mx::MxLayoutTokens::filterSizeMWidth,
               mx::MxLayoutTokens::filterSizeMHeight },
             { mx::MxLayoutTokens::filterSizeLWidth,
               mx::MxLayoutTokens::filterSizeLHeight }
         }})
    {
        editor->setSize (size.x, size.y);
        juce::Image resizedImage (juce::Image::ARGB, size.x, size.y, true);
        juce::Graphics resizedGraphics (resizedImage);
        editor->paintEntireComponent (resizedGraphics, true);
        CHECK (shell->getDisplayBounds().getHeight()
               >= mx::MxLayoutTokens::filterMinimumDisplayHeight);
        CHECK (shell->getBodyBounds().getHeight()
               >= mx::MxLayoutTokens::filterMinimumBodyHeight);
        CHECK (shell->getDisplayBounds().getBottom()
               <= shell->getBodyBounds().getY());
    }

    for (const auto width : std::array<int, 3> {
             mx::MxLayoutTokens::filterSizeSWidth,
             mx::MxLayoutTokens::filterSizeMWidth,
             mx::MxLayoutTokens::filterSizeLWidth
         })
    {
        editor->setSize (width, mx::MxLayoutTokens::filterSizeSHeight);
        CHECK (shell->getBodyBounds().getHeight()
               >= mx::MxLayoutTokens::filterMinimumBodyHeight);
    }
    SUCCEED();
}
