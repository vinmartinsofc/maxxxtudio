#include <catch2/catch_test_macros.hpp>
#include "AudioEngine.h"
#include "MxAssets.h"
#include "MxKnob.h"
#include "MxPluginShell.h"
#include "MxTabBar.h"
#include "PanMasterProcessor.h"
#include <algorithm>
#include <array>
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

float parameterValue (PanMasterProcessor& processor, const char* id)
{
    return processor.getParameters().getRawParameterValue (id)->load();
}

void process (PanMasterProcessor& processor, juce::AudioBuffer<float>& buffer)
{
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
}
}

TEST_CASE ("Pan Master preserves stereo at the centered full-width setting")
{
    PanMasterProcessor processor;
    processor.setParameterValue ("mode", 0.0f);
    processor.setParameterValue ("rate_hz", 0.03f);
    processor.setParameterValue ("offset_deg", 0.0f);
    processor.setParameterValue ("width_deg", 210.0f);
    processor.setParameterValue ("smoothing_ms", 0.0f);
    processor.prepareToPlay (44100.0, 1);

    juce::AudioBuffer<float> buffer (2, 1);
    buffer.setSample (0, 0, 0.8f);
    buffer.setSample (1, 0, 0.2f);
    process (processor, buffer);

    REQUIRE (std::abs (buffer.getSample (0, 0) - 0.8f) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (1, 0) - 0.2f) < 0.0001f);
}

TEST_CASE ("Pan Master keeps the stereo source when sweep width is zero")
{
    PanMasterProcessor processor;
    processor.setParameterValue ("mode", 1.0f);
    processor.setParameterValue ("width_deg", 0.0f);
    processor.setParameterValue ("smoothing_ms", 0.0f);
    processor.prepareToPlay (44100.0, 1);

    juce::AudioBuffer<float> buffer (2, 1);
    buffer.setSample (0, 0, 0.8f);
    buffer.setSample (1, 0, 0.2f);
    process (processor, buffer);

    REQUIRE (std::abs (buffer.getSample (0, 0) - 0.8f) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (1, 0) - 0.2f) < 0.0001f);
}

TEST_CASE ("Pan Master plays editable step positions at the selected rhythm rate")
{
    PanMasterProcessor processor;
    processor.setParameterValue ("mode", 1.0f);
    processor.setParameterValue ("clock_mode", 0.0f);
    processor.setParameterValue ("rate_hz", 2.0f);
    processor.setParameterValue ("width_deg", 210.0f);
    processor.setParameterValue ("smoothing_ms", 0.0f);
    processor.setParameterValue ("step_1", -1.0f);
    processor.setParameterValue ("step_2", 1.0f);
    processor.prepareToPlay (16.0, 2);

    juce::AudioBuffer<float> leftStep (2, 1);
    leftStep.setSample (0, 0, 0.5f);
    leftStep.setSample (1, 0, 0.5f);
    process (processor, leftStep);
    REQUIRE (leftStep.getSample (0, 0) > 0.7f);
    REQUIRE (std::abs (leftStep.getSample (1, 0)) < 0.0001f);

    juce::AudioBuffer<float> rightStep (2, 1);
    rightStep.setSample (0, 0, 0.5f);
    rightStep.setSample (1, 0, 0.5f);
    process (processor, rightStep);
    REQUIRE (std::abs (rightStep.getSample (0, 0)) < 0.0001f);
    REQUIRE (rightStep.getSample (1, 0) > 0.7f);
}

TEST_CASE ("Pan Master applies offset and serializes its editable pattern")
{
    PanMasterProcessor processor;
    processor.setParameterValue ("mode", 1.0f);
    processor.setParameterValue ("offset_deg", 105.0f);
    processor.setParameterValue ("width_deg", 0.0f);
    processor.setParameterValue ("smoothing_ms", 0.0f);
    processor.setParameterValue ("step_3", 0.73f);
    processor.prepareToPlay (44100.0, 1);

    juce::AudioBuffer<float> buffer (2, 1);
    buffer.setSample (0, 0, 0.5f);
    buffer.setSample (1, 0, 0.5f);
    process (processor, buffer);
    REQUIRE (std::abs (processor.getCurrentPan() - 1.0f) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (0, 0)) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (1, 0) - 0.7071067f) < 0.0001f);

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    PanMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (std::abs (parameterValue (restored, "mode") - 1.0f) < 0.0001f);
    REQUIRE (std::abs (parameterValue (restored, "offset_deg") - 105.0f) < 0.0001f);
    REQUIRE (std::abs (parameterValue (restored, "step_3") - 0.73f) < 0.01f);
}

TEST_CASE ("Pan Master manual trigger moves the random-step target")
{
    PanMasterProcessor processor;
    processor.setParameterValue ("mode", 4.0f);
    processor.setParameterValue ("smoothing_ms", 0.0f);
    processor.setParameterValue ("threshold_db", -18.0f);
    processor.prepareToPlay (44100.0, 1);
    processor.triggerManual();

    juce::AudioBuffer<float> buffer (2, 4);
    buffer.clear();
    process (processor, buffer);

    REQUIRE (processor.getTriggerCount() == 1);
    REQUIRE (std::abs (processor.getCurrentPan()) > 0.01f);
}

TEST_CASE ("Pan Master is registered as a native effect without repurposing the legacy ID")
{
    REQUIRE (AudioEngine::isNativeEffectIdentifier (PanMasterProcessor::pluginIdentifier));
    REQUIRE_FALSE (AudioEngine::isNativeEffectIdentifier (AudioEngine::autoPanPluginIdentifier));

    AudioEngine engine;
    constexpr int trackId = 731;
    engine.addTrack (trackId);
    const int deviceId = engine.addNativeEffect (trackId, PanMasterProcessor::pluginIdentifier);
    REQUIRE (deviceId > 0);

    const auto devices = engine.devices (trackId);
    const auto panMaster = std::find_if (devices.begin(), devices.end(),
        [] (const DeviceInfo& device)
        {
            return device.pluginIdentifier == PanMasterProcessor::pluginIdentifier;
        });
    REQUIRE (panMaster != devices.end());
    REQUIRE (panMaster->name == "Pan Master");
}

TEST_CASE ("Pan Master M editor exposes every parameter control")
{
    const auto wood = mx::MxAssets::getOriginalImage (mx::Asset::panMasterWood);
    REQUIRE (wood.isValid());
    CHECK (wood.getWidth() == 1344);
    CHECK (wood.getHeight() == 768);

    PanMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);
    editor->setBounds (0, 0, 640, 260);
    editor->resized();

    constexpr std::array<const char*, 27> parameterIds {
        "mode", "shape", "clock_mode", "division", "rate_hz", "tempo_bpm",
        "offset_deg", "width_deg", "smoothing_ms",
        "step_1", "step_2", "step_3", "step_4", "step_5", "step_6", "step_7", "step_8",
        "dynamics_mode", "threshold_db", "attack_ms", "release_ms",
        "rate_mod_octaves", "width_mod_percent", "offset_mod_deg",
        "filter_type", "filter_cutoff_hz", "trigger_divider"
    };

    CHECK (editor->getWidth() == 640);
    CHECK (editor->getHeight() == 260);
    for (const auto* id : parameterIds)
    {
        auto* control = findComponent (*editor, id);
        REQUIRE (control != nullptr);
        CHECK (control->getWidth() > 0);
        CHECK (control->getHeight() > 0);
        REQUIRE (control->getParentComponent() != nullptr);
        CHECK (control->getParentComponent()->getLocalBounds().contains (
            control->getBounds()));
        if (auto* knob = dynamic_cast<mx::MxKnob*> (control))
            CHECK (knob->getDiameter() == mx::MxKnob::diameterFor (mx::KnobSize::S));
    }

    auto* shell = dynamic_cast<mx::MxPluginShell*> (
        findComponent (*editor, "pan_master_shell"));
    REQUIRE (shell != nullptr);
    auto* drawer = findComponent (*editor, "pan_master_tweak_drawer");
    REQUIRE (drawer != nullptr);

    CHECK (shell->getSizeClass() == mx::MxSizeClass::M);
    shell->setSecondaryPanelVisible (false);
    CHECK_FALSE (shell->isSecondaryPanelVisible());
    shell->setSecondaryPanelHeightOverride (178);
    shell->setSecondaryPanelVisible (true);
    editor->setBounds (0, 0, 640, 436);
    editor->resized();
    CHECK (shell->isSecondaryPanelVisible());
    CHECK (drawer->isVisible());
    CHECK (drawer->getHeight() == 178);
    CHECK (drawer->getWidth() == 616);
    for (const auto* id : parameterIds)
    {
        auto* control = findComponent (*editor, id);
        REQUIRE (control != nullptr);
        REQUIRE (control->getParentComponent() != nullptr);
        CHECK (control->getParentComponent()->getLocalBounds().contains (
            control->getBounds()));
    }

    auto* tabs = dynamic_cast<mx::MxTabBar*> (
        findComponent (*editor, "pan_master_tweak_tabs"));
    REQUIRE (tabs != nullptr);
    tabs->setSelectedIndex (1);
    CHECK (findComponent (*editor, "step_1")->isVisible());
    tabs->setSelectedIndex (2);
    CHECK (findComponent (*editor, "filter_type")->isVisible());
}

TEST_CASE ("Pan Master main controls follow the selected movement and clock")
{
    for (int mode = 0; mode < 6; ++mode)
    {
        PanMasterProcessor processor;
        processor.setParameterValue ("mode", static_cast<float> (mode));
        processor.setParameterValue ("clock_mode", 0.0f);
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        REQUIRE (editor != nullptr);

        CHECK (findComponent (*editor, "shape")->isVisible() == (mode == 0));
        CHECK (findComponent (*editor, "rate_hz")->isVisible());
        CHECK_FALSE (findComponent (*editor, "tempo_bpm")->isVisible());
        CHECK (findComponent (*editor, "manual_trigger")->isVisible()
               == (mode == 4 || mode == 5));

        auto* tabs = dynamic_cast<mx::MxTabBar*> (
            findComponent (*editor, "pan_master_tweak_tabs"));
        REQUIRE (tabs != nullptr);
        tabs->setSelectedIndex (1);
        auto* firstStep = dynamic_cast<mx::MxKnob*> (
            findComponent (*editor, "step_1"));
        REQUIRE (firstStep != nullptr);
        CHECK (firstStep->isEnabled() == (mode == 1 || mode == 2));
        tabs->setSelectedIndex (2);
        auto* filter = findComponent (*editor, "filter_type");
        auto* divider = findComponent (*editor, "trigger_divider");
        REQUIRE (filter != nullptr);
        REQUIRE (divider != nullptr);
        CHECK (filter->isEnabled() == (mode == 4));
        CHECK (divider->isEnabled() == (mode == 4 || mode == 5));

        PanMasterProcessor hostClockProcessor;
        hostClockProcessor.setParameterValue ("mode", static_cast<float> (mode));
        hostClockProcessor.setParameterValue ("clock_mode", 1.0f);
        std::unique_ptr<juce::AudioProcessorEditor> hostClockEditor (
            hostClockProcessor.createEditor());
        REQUIRE (hostClockEditor != nullptr);
        CHECK (findComponent (*hostClockEditor, "tempo_bpm")->isVisible());
        CHECK_FALSE (findComponent (*hostClockEditor, "rate_hz")->isVisible());
        CHECK (findComponent (*hostClockEditor, "division")->isVisible());
    }
}

TEST_CASE ("Pan Master only enables Tweak controls when their mode uses them")
{
    for (int mode = 0; mode < 6; ++mode)
    {
        PanMasterProcessor processor;
        processor.setParameterValue ("mode", static_cast<float> (mode));
        processor.setParameterValue ("dynamics_mode", 0.0f);
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        REQUIRE (editor != nullptr);

        auto* tabs = dynamic_cast<mx::MxTabBar*> (
            findComponent (*editor, "pan_master_tweak_tabs"));
        REQUIRE (tabs != nullptr);
        tabs->setSelectedIndex (0);
        const auto triggerMode = mode == 4 || mode == 5;
        CHECK (findComponent (*editor, "threshold_db")->isEnabled() == triggerMode);
        CHECK (findComponent (*editor, "attack_ms")->isEnabled() == triggerMode);
        CHECK (findComponent (*editor, "release_ms")->isEnabled() == triggerMode);
        CHECK_FALSE (findComponent (*editor, "rate_mod_octaves")->isEnabled());
        CHECK_FALSE (findComponent (*editor, "width_mod_percent")->isEnabled());
        CHECK_FALSE (findComponent (*editor, "offset_mod_deg")->isEnabled());

        tabs->setSelectedIndex (1);
        CHECK (findComponent (*editor, "step_1")->isEnabled()
               == (mode == 1 || mode == 2));
        tabs->setSelectedIndex (2);
        CHECK (findComponent (*editor, "filter_type")->isEnabled() == (mode == 4));
        CHECK (findComponent (*editor, "filter_cutoff_hz")->isEnabled() == (mode == 4));
        CHECK (findComponent (*editor, "trigger_divider")->isEnabled() == triggerMode);
    }
}
