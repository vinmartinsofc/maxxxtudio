#include "EchoMasterProcessor.h"
#include "AudioEngine.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxKnob.h"
#include "MxLayoutTokens.h"
#include "StereoLevelMeter.h"
#include "MxPluginShell.h"
#include "MxTabBar.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include <catch2/catch_test_macros.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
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

template <typename ComponentType>
ComponentType* findNamedComponent (juce::Component& root, const juce::String& name)
{
    if (root.getName() == name)
        if (auto* match = dynamic_cast<ComponentType*> (&root))
            return match;

    for (int index = 0; index < root.getNumChildComponents(); ++index)
        if (auto* match = findNamedComponent<ComponentType> (
                *root.getChildComponent (index), name))
            return match;

    return nullptr;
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

TEST_CASE ("Echo Master reports stereo input peaks for its input meter", "[echo-master]")
{
    EchoMasterProcessor processor;
    processor.prepareToPlay (1000.0, 64);
    juce::AudioBuffer<float> buffer (2, 64);
    buffer.clear();
    buffer.addSample (0, 0, 0.25f);
    buffer.addSample (1, 0, -0.75f);
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);

    CHECK (processor.getInputPeakLeft() == 0.25f);
    CHECK (processor.getInputPeakRight() == 0.75f);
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

TEST_CASE ("Echo Master keeps main controls visible while secondary panels switch",
           "[echo-master]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    EchoMasterProcessor processor;
    const juce::String longPatternName = "A Very Long Saved Rhythm Pattern";
    REQUIRE (processor.saveRhythmPattern (longPatternName));
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor->getWidth() == 760);
    REQUIRE (editor->getHeight() == 440);

    auto* shell = findNamedComponent<mx::MxPluginShell> (*editor, {});
    auto* mainArea = findNamedComponent<juce::Component> (*editor, "echo_main_area");
    auto* secondaryArea = findNamedComponent<juce::Component> (
        *editor, "echo_secondary_panels");
    auto* tabs = findNamedComponent<mx::MxTabBar> (*editor, "secondary_tabs");
    auto* timeMode = findNamedComponent<juce::ComboBox> (*editor, "sync_mode");
    auto* mode = findNamedComponent<juce::ComboBox> (*editor, "mode");
    auto* bpm = findNamedComponent<mx::MxValueField> (*editor, "tempo_bpm_value");
    auto* rhythmEditor = findNamedComponent<juce::Component> (*editor, "rhythm_editor");
    REQUIRE (shell != nullptr);
    REQUIRE (mainArea != nullptr);
    REQUIRE (secondaryArea != nullptr);
    REQUIRE (tabs != nullptr);
    REQUIRE (timeMode != nullptr);
    REQUIRE (mode != nullptr);
    REQUIRE (bpm != nullptr);
    REQUIRE (rhythmEditor != nullptr);
    CHECK (shell->getSizeClass() == mx::MxSizeClass::L);
    CHECK (shell->arePresetControlsVisible());
    CHECK (shell->isSecondaryPanelVisible());
    auto* preset = findNamedComponent<juce::ComboBox> (*editor, "preset");
    REQUIRE (preset != nullptr);
    CHECK (preset->getNumItems() >= 15);
    preset->setSelectedId (2, juce::sendNotificationSync);
    CHECK (std::abs (processor.getParameters().getRawParameterValue ("delay_ms")->load()
                     - 120.0f) < 0.01f);
    CHECK (mainArea->getHeight() == mx::MxLayoutTokens::pluginMainAreaHeight);
    CHECK (secondaryArea->getHeight() == mx::MxLayoutTokens::pluginSecondaryAreaHeight);
    CHECK (mainArea->getBottom() + mx::MxLayoutTokens::gap <= secondaryArea->getY());
    auto* leftMainGroup = findNamedComponent<juce::Component> (*editor, "echo_main_knobs");
    auto* centerMainGroup = findNamedComponent<juce::Component> (*editor, "echo_main_center");
    auto* centerInset = findNamedComponent<juce::Component> (
        *editor, "echo_main_center_inset");
    auto* bpmControl = findNamedComponent<juce::Component> (*editor, "tempo_bpm_field");
    auto* rightMainGroup = findNamedComponent<juce::Component> (*editor, "echo_main_right");
    REQUIRE (leftMainGroup != nullptr);
    REQUIRE (centerMainGroup != nullptr);
    REQUIRE (centerInset != nullptr);
    REQUIRE (bpmControl != nullptr);
    REQUIRE (rightMainGroup != nullptr);
    CHECK (rightMainGroup->getWidth() == mx::MxLayoutTokens::mainRightGroupWidth);
    for (const auto* id : { "input_level_meter", "output_level_meter" })
    {
        auto* meterGroup = findNamedComponent<juce::Component> (*editor, id);
        REQUIRE (meterGroup != nullptr);
        CHECK (meterGroup->getX() >= mx::MxLayoutTokens::gap);
        CHECK (meterGroup->getRight()
               <= rightMainGroup->getWidth() - mx::MxLayoutTokens::gap);
    }
    CHECK (leftMainGroup->getRight() + mx::MxLayoutTokens::mainCenterGroupGap
           <= centerMainGroup->getX());
    CHECK (centerMainGroup->getRight() + mx::MxLayoutTokens::mainCenterGroupGap
           <= rightMainGroup->getX());
    CHECK (centerMainGroup->getWidth() == mx::MxLayoutTokens::mainCenterGroupWidth);
    const auto bpmBoundsInMainArea = bpmControl->getBounds().translated (
        centerMainGroup->getX(), centerMainGroup->getY());
    CHECK (bpmBoundsInMainArea.getX() >= centerInset->getX() + 8);
    CHECK (bpmBoundsInMainArea.getRight() <= centerInset->getRight() - 8);
    CHECK (bpmBoundsInMainArea.getY() >= centerInset->getY() + 8);
    CHECK (bpmBoundsInMainArea.getBottom() <= centerInset->getBottom() - 8);

    const std::array<const char*, 9> mainKnobs {
        "mix", "delay_ms", "delay_right_ms", "feedback", "low_cut_hz",
        "high_cut_hz", "input_gain_db", "saturation", "output_gain_db"
    };
    for (const auto* id : mainKnobs)
    {
        auto* knob = findNamedComponent<mx::MxKnob> (*editor, id);
        REQUIRE (knob != nullptr);
        CHECK (knob->getDiameter() == mx::MxLayoutTokens::mainKnob);
        CHECK (knob->isVisible());
    }

    for (const auto* id : { "width", "offset_ms", "accent", "balance",
                            "feedback_mix", "feedback_balance" })
    {
        auto* knob = findNamedComponent<mx::MxKnob> (*editor, id);
        REQUIRE (knob != nullptr);
        CHECK (knob->getDiameter() == mx::MxLayoutTokens::secondaryKnob);
    }
    auto* primeNumbers = findNamedComponent<mx::MxToggle> (*editor, "prime_numbers");
    REQUIRE (primeNumbers != nullptr);
    CHECK (primeNumbers->getParentComponent() == leftMainGroup);
    CHECK (primeNumbers->getBounds().getX() >=
           findNamedComponent<mx::MxKnob> (*editor, "high_cut_hz")->getX());
    for (int first = 0; first < leftMainGroup->getNumChildComponents(); ++first)
        for (int second = first + 1; second < leftMainGroup->getNumChildComponents(); ++second)
            CHECK_FALSE (leftMainGroup->getChildComponent (first)->getBounds().intersects (
                leftMainGroup->getChildComponent (second)->getBounds()));

    for (const auto* id : { "low_eq_gain", "low_eq_decay", "mid_eq_gain", "mid_eq_decay",
                            "high_eq_gain", "high_eq_decay", "diffusion_amount",
                            "diffusion_size_ms", "wobble_depth_ms", "wobble_rate_hz" })
    {
        auto* knob = findNamedComponent<mx::MxKnob> (*editor, id);
        REQUIRE (knob != nullptr);
        CHECK (knob->getDiameter() == mx::MxLayoutTokens::secondaryKnob);
    }
    auto* wobbleShape = findNamedComponent<mx::MxComboBox> (*editor, "wobble_shape");
    REQUIRE (wobbleShape != nullptr);
    auto* wobbleShapeLabel = findNamedComponent<juce::Label> (
        *editor, "wobble_shape_label");
    REQUIRE (wobbleShapeLabel != nullptr);
    CHECK (wobbleShapeLabel->getText() == "WOBBLE SHAPE");
    auto* stylePanel = findNamedComponent<juce::Component> (*editor, "style_edit_panel");
    REQUIRE (stylePanel != nullptr);
    for (int first = 0; first < stylePanel->getNumChildComponents(); ++first)
        for (int second = first + 1; second < stylePanel->getNumChildComponents(); ++second)
            CHECK_FALSE (stylePanel->getChildComponent (first)->getBounds().intersects (
                stylePanel->getChildComponent (second)->getBounds()));

    for (const auto* id : { "repeat_count", "pattern_length_beats", "warp" })
    {
        auto* knob = findNamedComponent<mx::MxKnob> (*editor, id);
        REQUIRE (knob != nullptr);
        CHECK (knob->getDiameter() == mx::MxLayoutTokens::secondaryKnob);
    }
    for (const auto* id : { "grid_beats", "rhythm_shape", "pan_shape", "rhythm_preset" })
        REQUIRE (findNamedComponent<mx::MxComboBox> (*editor, id) != nullptr);
    auto* savedPatternSelector = findNamedComponent<mx::MxComboBox> (
        *editor, "rhythm_preset");
    REQUIRE (savedPatternSelector != nullptr);
    CHECK (savedPatternSelector->getWidth()
           == mx::MxLayoutTokens::savedPatternSelectorWidth);
    CHECK (savedPatternSelector->getComboBox().getNumItems() == 1);
    auto* saveButton = findNamedComponent<mx::MxButton> (*editor, "save_pattern");
    REQUIRE (saveButton != nullptr);
    CHECK (saveButton->getWidth()
           >= mx::MxLayoutTokens::knobCellWidth);
    auto* bpmField = findNamedComponent<juce::Component> (*editor, "tempo_bpm_field");
    REQUIRE (bpmField != nullptr);
    auto* inputStereoMeter = findNamedComponent<StereoLevelMeter> (
        *editor, "input_level_meter_stereo");
    auto* outputStereoMeter = findNamedComponent<StereoLevelMeter> (
        *editor, "output_level_meter_stereo");
    REQUIRE (inputStereoMeter != nullptr);
    REQUIRE (outputStereoMeter != nullptr);
    CHECK (inputStereoMeter->getChannelCount() == 2);
    CHECK (outputStereoMeter->getChannelCount() == 2);
    CHECK (inputStereoMeter->getWidth() > 0);
    CHECK (outputStereoMeter->getWidth() > 0);
    auto* tapTempo = findNamedComponent<mx::MxButton> (*editor, "tap_tempo");
    auto* syncRow = findNamedComponent<juce::Component> (*editor, "sync_mode");
    auto* modeRow = findNamedComponent<juce::Component> (*editor, "mode");
    auto* styleSelector = findNamedComponent<juce::Component> (*editor, "style");
    REQUIRE (tapTempo != nullptr);
    REQUIRE (syncRow != nullptr);
    REQUIRE (modeRow != nullptr);
    REQUIRE (styleSelector != nullptr);
    CHECK (tapTempo->getHeight() == mx::MxLayoutTokens::controlHeight);
    CHECK (bpmField->getHeight() == mx::MxLayoutTokens::controlHeight);
    CHECK (syncRow->getHeight() == mx::MxLayoutTokens::controlHeight);
    CHECK (modeRow->getHeight() == mx::MxLayoutTokens::controlHeight);
    auto* tapTempoRow = findNamedComponent<juce::Component> (*editor, "tap_tempo");
    REQUIRE (tapTempoRow != nullptr);
    CHECK (tapTempoRow->getX() >= 8);
    CHECK (tapTempoRow->getRight() <= centerMainGroup->getWidth() - 8);
    CHECK (syncRow->getY() > tapTempoRow->getY());
    CHECK (syncRow->getX() >= 8);
    CHECK (syncRow->getRight() <= centerMainGroup->getWidth() - 8);
    CHECK (modeRow->getY() > syncRow->getY());
    CHECK (modeRow->getX() >= 8);
    CHECK (modeRow->getRight() <= centerMainGroup->getWidth() - 8);
    CHECK (modeRow->getBottom() >= centerMainGroup->getHeight() - 32);
    CHECK (timeMode->getWidth() >= mx::MxLayoutTokens::mainCenterComboWidth);
    CHECK (mode->getWidth() >= mx::MxLayoutTokens::mainCenterComboWidth);
    CHECK (styleSelector->getY()
           >= findNamedComponent<mx::MxKnob> (*editor, "input_gain_db")->getBottom());
    CHECK (saveButton->getHeight() == mx::MxLayoutTokens::controlHeight);
    for (int first = 0; first < rightMainGroup->getNumChildComponents(); ++first)
        for (int second = first + 1; second < rightMainGroup->getNumChildComponents(); ++second)
            CHECK_FALSE (rightMainGroup->getChildComponent (first)->getBounds().intersects (
                rightMainGroup->getChildComponent (second)->getBounds()));

    CHECK_FALSE (bpmField->isVisible());
    CHECK (tabs->getSelectedIndex() == 0);
    CHECK (findNamedComponent<juce::Component> (*editor, "tweak_panel")->isVisible());
    CHECK_FALSE (findNamedComponent<juce::Component> (
        *editor, "style_edit_panel")->isVisible());
    CHECK_FALSE (findNamedComponent<juce::Component> (*editor, "rhythm_panel")->isVisible());
    auto* rhythmPanel = findNamedComponent<juce::Component> (*editor, "rhythm_panel");
    auto* rhythmRow = findNamedComponent<juce::Component> (*editor, "rhythm_control_row");
    REQUIRE (rhythmPanel != nullptr);
    REQUIRE (rhythmRow != nullptr);
    CHECK (rhythmRow->getBottom() + mx::MxLayoutTokens::gap
           <= rhythmEditor->getY());
    for (int first = 0; first < rhythmRow->getNumChildComponents(); ++first)
        for (int second = first + 1; second < rhythmRow->getNumChildComponents(); ++second)
            CHECK_FALSE (rhythmRow->getChildComponent (first)->getBounds().intersects (
                rhythmRow->getChildComponent (second)->getBounds()));
    auto* tweakPanel = findNamedComponent<juce::Component> (*editor, "tweak_panel");
    REQUIRE (tweakPanel != nullptr);
    for (int first = 0; first < tweakPanel->getNumChildComponents(); ++first)
        for (int second = first + 1; second < tweakPanel->getNumChildComponents(); ++second)
            CHECK_FALSE (tweakPanel->getChildComponent (first)->getBounds().intersects (
                tweakPanel->getChildComponent (second)->getBounds()));

    tabs->setSelectedIndex (1);
    CHECK (findNamedComponent<juce::Component> (*editor, "style_edit_panel")->isVisible());
    CHECK_FALSE (findNamedComponent<juce::Component> (*editor, "tweak_panel")->isVisible());
    CHECK (mainArea->isVisible());
    mode->setSelectedId (1, juce::sendNotificationSync);
    mode->setSelectedId (4, juce::sendNotificationSync);
    CHECK (tabs->getSelectedIndex() == 2);
    CHECK (findNamedComponent<juce::Component> (*editor, "rhythm_panel")->isVisible());
    CHECK (rhythmEditor->isVisible());
    CHECK (mainArea->isVisible());

    timeMode->setSelectedId (2, juce::sendNotificationSync);
    CHECK (bpmField->isVisible());
    bpm->setText ("132", juce::sendNotificationSync);
    CHECK (processor.getParameters().getRawParameterValue ("tempo_bpm")->load() == 132.0f);
    auto* echoOne = findNamedComponent<mx::MxKnob> (*editor, "delay_ms");
    REQUIRE (echoOne != nullptr);
    CHECK (echoOne->getSlider().getMinimum() == 0.0);
    CHECK (echoOne->getSlider().getMaximum() == 12.0);
    auto* echoOneValue = findNamedComponent<juce::Label> (*echoOne, "delay_ms_value");
    REQUIRE (echoOneValue != nullptr);
    CHECK (echoOneValue->getText() == "1/8");
    echoOne->getSlider().setValue (3.0, juce::sendNotificationSync);
    CHECK (processor.getParameters().getRawParameterValue ("division_left")->load()
           == 3.0f);
    CHECK (echoOneValue->getText() == "1/4");
    timeMode->setSelectedId (3, juce::sendNotificationSync);
    CHECK_FALSE (bpmField->isVisible());
    CHECK (echoOne->getSlider().getMinimum() == 1.0);
    CHECK (echoOne->getSlider().getMaximum() == 3500.0);
    echoOne->getSlider().setValue (100.0, juce::sendNotificationSync);
    CHECK (std::abs (processor.getParameters().getRawParameterValue ("delay_ms")->load()
                     - 100.0f) < 0.02f);

    CHECK (inputStereoMeter->getParentComponent()->getX()
           < findNamedComponent<mx::MxKnob> (*editor, "input_gain_db")->getX());
    CHECK (outputStereoMeter->getParentComponent()->getX()
           > findNamedComponent<mx::MxKnob> (*editor, "output_gain_db")->getX());

    processor.prepareToPlay (1000.0, 64);
    juce::AudioBuffer<float> meterInput (2, 64);
    for (int sample = 0; sample < meterInput.getNumSamples(); ++sample)
    {
        meterInput.setSample (0, sample, 0.25f);
        meterInput.setSample (1, sample, -0.5f);
    }
    juce::MidiBuffer midi;
    processor.processBlock (meterInput, midi);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (80);
    CHECK (inputStereoMeter->getTargetLevelDb (0) > -60.0f);
    CHECK (inputStereoMeter->getTargetLevelDb (1) > -60.0f);
    CHECK (outputStereoMeter->getTargetLevelDb (0) > -60.0f);
    CHECK (outputStereoMeter->getTargetLevelDb (1) > -60.0f);

    const auto captureDirectory = juce::SystemStats::getEnvironmentVariable (
        "MAXXXTUDIO_ECHO_MASTER_SCREENSHOTS", {});
    if (captureDirectory.isNotEmpty())
    {
        const juce::File outputDirectory (captureDirectory);
        REQUIRE (outputDirectory.createDirectory());
        editor->addToDesktop (juce::ComponentPeer::windowIsTemporary);
        editor->setVisible (true);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        editor->repaint();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        const auto image = editor->createComponentSnapshot (
            editor->getLocalBounds(), {}, true);
        REQUIRE (image.isValid());
        const auto screenshot = outputDirectory.getChildFile ("Echo-Master-L.png");
        if (screenshot.existsAsFile())
            REQUIRE (screenshot.deleteFile());
        auto stream = screenshot.createOutputStream();
        REQUIRE (stream != nullptr);
        juce::PNGImageFormat png;
        REQUIRE (png.writeImageToStream (image, *stream));
    }
    savedPatternSelector->setSelectedId (1, juce::sendNotificationSync);
    CHECK (savedPatternSelector->getComboBox().getTooltip() == longPatternName);
    for (int id = 1; id <= preset->getNumItems(); ++id)
        preset->setSelectedId (id, juce::sendNotificationSync);
}
