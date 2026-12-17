#include "DelayMasterProcessor.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxKnobRow.h"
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
#include <functional>
#include <memory>

namespace
{
void visitComponents (juce::Component& component,
                      const std::function<void (juce::Component&)>& visitor)
{
    visitor (component);
    for (int index = 0; index < component.getNumChildComponents(); ++index)
        visitComponents (*component.getChildComponent (index), visitor);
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

TEST_CASE ("Delay Master produces stereo repeats and cross-feedback", "[delay-master]")
{
    DelayMasterProcessor processor;
    processor.setParameterValue ("sync_mode", 2.0f);
    processor.setParameterValue ("delay_ms", 10.0f);
    processor.setParameterValue ("delay_right_ms", 10.0f);
    processor.setParameterValue ("feedback", 50.0f);
    processor.setParameterValue ("mix", 100.0f);
    processor.setParameterValue ("ping_pong", 1.0f);
    processor.prepareToPlay (1000.0, 32);

    juce::AudioBuffer<float> buffer (2, 32);
    juce::MidiBuffer midi;
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);
    processor.processBlock (buffer, midi);

    REQUIRE (std::abs (buffer.getSample (0, 10) - 1.0f) < 0.001f);
    REQUIRE (std::abs (buffer.getSample (1, 10)) < 0.001f);
    REQUIRE (std::abs (buffer.getSample (1, 20) - 0.5f) < 0.001f);
}

TEST_CASE ("Delay Master tap tempo updates the selected time mode", "[delay-master]")
{
    DelayMasterProcessor processor;
    processor.setParameterValue ("sync_mode", 1.0f);
    processor.applyTap (500.0);

    REQUIRE (std::abs (processor.getParameters().getRawParameterValue ("tempo_bpm")->load()
                       - 120.0f) < 0.001f);
}

TEST_CASE ("Delay Master linked filters stay paired at their range limits",
           "[delay-master]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DelayMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* highPass = findNamedComponent<mx::MxKnob> (*editor, "hp_hz");
    auto* lowPass = findNamedComponent<mx::MxKnob> (*editor, "lp_hz");
    REQUIRE (highPass != nullptr);
    REQUIRE (lowPass != nullptr);

    processor.setParameterValue ("filter_link", 1.0f);
    highPass->getSlider().setValue (1000.0, juce::sendNotificationSync);
    CHECK (std::abs (highPass->getSlider().getValue() - 100.0) < 0.02);
    CHECK (std::abs (lowPass->getSlider().getValue() - 20000.0) < 0.02);

    lowPass->getSlider().setValue (20.0, juce::sendNotificationSync);
    CHECK (std::abs (highPass->getSlider().getValue() - 20.0) < 0.02);
    CHECK (std::abs (lowPass->getSlider().getValue() - 4000.0) < 0.02);
    CHECK (lowPass->getSlider().getValue() > highPass->getSlider().getValue());
}

TEST_CASE ("Delay Master publishes independent stereo output peaks", "[delay-master]")
{
    DelayMasterProcessor processor;
    processor.setParameterValue ("mix", 0.0f);
    processor.prepareToPlay (44100.0, 1);

    juce::AudioBuffer<float> buffer (2, 1);
    juce::MidiBuffer midi;
    buffer.setSample (0, 0, 0.25f);
    buffer.setSample (1, 0, -0.75f);
    processor.processBlock (buffer, midi);

    REQUIRE (std::abs (processor.getOutputPeakLeft() - 0.25f) < 0.001f);
    REQUIRE (std::abs (processor.getOutputPeakRight() - 0.75f) < 0.001f);
    REQUIRE (std::abs (processor.getOutputPeak() - 0.75f) < 0.001f);
}

TEST_CASE ("Delay Master reports feedback-dependent effect tails", "[delay-master]")
{
    DelayMasterProcessor processor;
    processor.setParameterValue ("sync_mode", 2.0f);
    processor.setParameterValue ("delay_ms", 10.0f);
    processor.setParameterValue ("delay_right_ms", 10.0f);
    processor.setParameterValue ("feedback", 0.0f);

    REQUIRE (std::abs (processor.getTailLengthSeconds() - 0.01) < 0.0001);
    processor.setParameterValue ("feedback", 50.0f);
    REQUIRE (std::abs (processor.getTailLengthSeconds() - 0.1) < 0.0001);
}

TEST_CASE ("Delay Master releases over-unity feedback after input stops", "[delay-master]")
{
    DelayMasterProcessor processor;
    processor.setParameterValue ("sync_mode", 2.0f);
    processor.setParameterValue ("delay_ms", 10.0f);
    processor.setParameterValue ("feedback", 150.0f);
    processor.setParameterValue ("mix", 100.0f);
    processor.prepareToPlay (1000.0, 1024);

    juce::AudioBuffer<float> buffer (2, 1024);
    juce::MidiBuffer midi;
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);
    processor.processBlock (buffer, midi);

    REQUIRE (std::abs (buffer.getSample (0, 1023)) < 0.00001f);
}

TEST_CASE ("Delay Master editor puts all controls on a single L-size screen",
           "[delay-master]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DelayMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor->getWidth() == 760);
    REQUIRE (editor->getHeight() == 440);

    auto* shell = findNamedComponent<mx::MxPluginShell> (*editor, {});
    REQUIRE (shell != nullptr);
    CHECK (shell->getSizeClass() == mx::MxSizeClass::L);
    CHECK_FALSE (shell->isFooterVisible());
    CHECK (shell->getDisplayBounds().getHeight() > 0);
    CHECK (shell->getDisplayBounds().getBottom() < shell->getBodyBounds().getY());
    CHECK (findNamedComponent<mx::MxTabBar> (*editor, {}) == nullptr);
    CHECK (shell->getSelectedPresetId() == 1);

    constexpr std::array<const char*, 5> mainKnobIds {
        "delay_ms", "delay_right_ms", "feedback", "mix", "output_db"
    };
    for (const auto* id : mainKnobIds)
    {
        auto* knob = findNamedComponent<mx::MxKnob> (*editor, id);
        REQUIRE (knob != nullptr);
        CHECK (knob->getDiameter() == mx::MxLayoutTokens::mainKnob);
        CHECK (knob->isVisible());
    }

    constexpr std::array<const char*, 4> secondaryKnobIds {
        "mod_depth", "mod_rate", "hp_hz", "lp_hz"
    };
    for (const auto* id : secondaryKnobIds)
    {
        auto* knob = findNamedComponent<mx::MxKnob> (*editor, id);
        REQUIRE (knob != nullptr);
        CHECK (knob->getDiameter() == mx::MxLayoutTokens::secondaryKnob);
        CHECK (knob->isVisible());
        CHECK (knob->getHeight() == knob->getPreferredHeight());
    }

    auto* timeLeft = findNamedComponent<mx::MxKnob> (*editor, "delay_ms");
    auto* timeRight = findNamedComponent<mx::MxKnob> (*editor, "delay_right_ms");
    REQUIRE (timeLeft != nullptr);
    REQUIRE (timeRight != nullptr);
    CHECK (timeLeft->getSlider().getMinimum() == 0.0);
    CHECK (timeLeft->getSlider().getMaximum() == 12.0);
    auto* timeLeftValue = findNamedComponent<juce::Label> (*timeLeft, "delay_ms_value");
    REQUIRE (timeLeftValue != nullptr);
    CHECK (timeLeftValue->getText() == "1/8");
    auto* timeRightValue = findNamedComponent<juce::Label> (
        *timeRight, "delay_right_ms_value");
    REQUIRE (timeRightValue != nullptr);
    CHECK (timeRightValue->getText() == "1/16");

    auto* timeMode = findNamedComponent<mx::MxComboBox> (*editor, "sync_mode");
    auto* bpmField = findNamedComponent<juce::Component> (*editor, "tempo_bpm_field");
    auto* bpmValue = findNamedComponent<mx::MxValueField> (*editor, "tempo_bpm_value");
    REQUIRE (timeMode != nullptr);
    REQUIRE (bpmField != nullptr);
    REQUIRE (bpmValue != nullptr);
    CHECK_FALSE (bpmField->isVisible());
    CHECK (timeMode->getComboBox().getItemText (2) == "MS");

    timeLeft->getSlider().setValue (6.0, juce::sendNotificationSync);
    CHECK (processor.getParameters().getRawParameterValue ("division_left")->load()
           == 6.0f);
    CHECK (timeLeftValue->getText() == "1/4 triplet");
    timeRight->getSlider().setValue (5.0, juce::sendNotificationSync);
    CHECK (processor.getParameters().getRawParameterValue ("division_right")->load()
           == 5.0f);
    CHECK (timeRightValue->getText() == "1/4 dotted");
    CHECK (processor.getParameters().getRawParameterValue ("dual")->load() >= 0.5f);

    timeMode->getComboBox().setSelectedId (2, juce::sendNotificationSync);
    CHECK (bpmField->isVisible());
    CHECK (timeLeft->getSlider().getMinimum() == 0.0);
    CHECK (timeLeft->getSlider().getMaximum() == 12.0);
    bpmValue->setText ("999", juce::sendNotificationSync);
    CHECK (processor.getParameters().getRawParameterValue ("tempo_bpm")->load() == 300.0f);
    CHECK (bpmValue->getText() == "300");
    bpmValue->setText ("0", juce::sendNotificationSync);
    CHECK (processor.getParameters().getRawParameterValue ("tempo_bpm")->load() == 40.0f);
    CHECK (bpmValue->getText() == "40");
    bpmValue->setText ("144.25", juce::sendNotificationSync);
    CHECK (std::abs (processor.getParameters().getRawParameterValue ("tempo_bpm")->load()
                     - 144.25f) < 0.001f);
    CHECK (bpmValue->getText() == "144.25");
    bpmValue->showEditor();
    REQUIRE (bpmValue->isBeingEdited());
    REQUIRE (bpmValue->getCurrentTextEditor() != nullptr);
    bpmValue->hideEditor (true);

    processor.applyTap (500.0);
    CHECK (std::abs (processor.getParameters().getRawParameterValue ("tempo_bpm")->load()
                     - 120.0f) < 0.001f);
    std::unique_ptr<juce::AudioProcessorEditor> updatedEditor (processor.createEditor());
    auto* updatedBpmValue = findNamedComponent<mx::MxValueField> (
        *updatedEditor, "tempo_bpm_value");
    REQUIRE (updatedBpmValue != nullptr);
    CHECK (updatedBpmValue->getText() == "120");

    timeMode->getComboBox().setSelectedId (3, juce::sendNotificationSync);
    CHECK (processor.getParameters().getRawParameterValue ("sync_mode")->load() == 2.0f);
    CHECK_FALSE (bpmField->isVisible());
    CHECK (timeLeft->getSlider().getMinimum() == 1.0);
    CHECK (timeLeft->getSlider().getMaximum() == 3500.0);
    timeLeft->getSlider().setValue (275.0, juce::sendNotificationSync);
    CHECK (std::abs (processor.getParameters().getRawParameterValue ("delay_ms")->load()
                     - 275.0f) < 0.01f);
    timeMode->getComboBox().setSelectedId (1, juce::sendNotificationSync);
    CHECK (timeLeft->getSlider().getMaximum() == 12.0);

    CHECK (findNamedComponent<mx::MxGlassDisplay> (*editor, "tap_visualizer") != nullptr);
    auto* displayRow = findNamedComponent<juce::Component> (*editor, "delay_display_row");
    auto* visualizer = findNamedComponent<mx::MxGlassDisplay> (*editor, "tap_visualizer");
    auto* displayControls = findNamedComponent<juce::Component> (*editor, "display_controls");
    REQUIRE (displayRow != nullptr);
    REQUIRE (visualizer != nullptr);
    REQUIRE (displayControls != nullptr);
    CHECK (visualizer->getRight() + mx::MxLayoutTokens::groupGap
           <= displayControls->getX());
    CHECK (visualizer->getWidth() > displayControls->getWidth());
    for (const auto* id : { "dual", "ping_pong", "invert_left", "invert_right" })
    {
        auto* toggle = findNamedComponent<mx::MxToggle> (*editor, id);
        REQUIRE (toggle != nullptr);
        CHECK (toggle->isVisible());
        CHECK (toggle->isPairLeftAligned());
    }
    auto* timeModeControl = findNamedComponent<juce::Component> (*editor, "sync_mode");
    REQUIRE (timeModeControl != nullptr);
    CHECK (timeModeControl->getRight() <= bpmField->getX());

    auto* modShape = findNamedComponent<mx::MxComboBox> (*editor, "mod_shape");
    auto* modShapeControl = findNamedComponent<juce::Component> (*editor, "mod_shape");
    auto* modShapeLabel = findNamedComponent<juce::Label> (
        *editor, "mod_shape_label");
    auto* modulationKnobs = findNamedComponent<juce::Component> (
        *editor, "modulation_knobs");
    auto* movementKnob = findNamedComponent<mx::MxKnob> (*editor, "mod_depth");
    REQUIRE (modShape != nullptr);
    REQUIRE (modShapeControl != nullptr);
    REQUIRE (modShapeLabel != nullptr);
    REQUIRE (modulationKnobs != nullptr);
    REQUIRE (movementKnob != nullptr);
    CHECK (modShape->getComboBox().getItemText (1) == "TRI");
    juce::Label* movementLabel = nullptr;
    for (int index = 0; index < movementKnob->getNumChildComponents(); ++index)
        if (auto* label = dynamic_cast<juce::Label*> (
                movementKnob->getChildComponent (index));
            label != nullptr && label->getName().isEmpty())
            movementLabel = label;
    REQUIRE (movementLabel != nullptr);
    CHECK (modShapeLabel->getY() + modShapeControl->getY()
           == movementLabel->getY() + movementKnob->getY()
              + modulationKnobs->getY());

    for (const auto* id : { "analog_mode" })
        CHECK (findNamedComponent<mx::MxComboBox> (*editor, id) != nullptr);
    for (const auto* id : { "hp_enabled", "lp_enabled", "filter_link", "lofi" })
    {
        auto* toggle = findNamedComponent<mx::MxToggle> (*editor, id);
        REQUIRE (toggle != nullptr);
        CHECK (toggle->isVisible());
    }

    auto* mainRow = findNamedComponent<juce::Component> (*editor, "main_controls_row");
    auto* secondaryRow = findNamedComponent<juce::Component> (
        *editor, "secondary_controls_row");
    auto* bottomRow = findNamedComponent<juce::Component> (*editor, "bottom_controls_row");
    REQUIRE (mainRow != nullptr);
    REQUIRE (secondaryRow != nullptr);
    REQUIRE (bottomRow != nullptr);
    CHECK (mainRow->getBottom() + mx::MxLayoutTokens::gap <= secondaryRow->getY());
    CHECK (secondaryRow->getBottom() + mx::MxLayoutTokens::gap <= bottomRow->getY());

    auto* modulationGroup = findNamedComponent<juce::Component> (
        *editor, "modulation_group");
    auto* filtersGroup = findNamedComponent<juce::Component> (*editor, "filters_group");
    auto* modulationTitle = findNamedComponent<mx::MxValueField> (
        *editor, "modulation_group_label");
    auto* filtersTitle = findNamedComponent<mx::MxValueField> (
        *editor, "filters_group_label");
    REQUIRE (modulationGroup != nullptr);
    REQUIRE (filtersGroup != nullptr);
    REQUIRE (modulationTitle != nullptr);
    REQUIRE (filtersTitle != nullptr);
    CHECK (modulationTitle->getX() >= 6);
    CHECK (modulationTitle->getY() >= 6);
    CHECK (filtersTitle->getX() >= 6);
    CHECK (filtersTitle->getY() >= 6);
    CHECK (modulationGroup->getRight() + mx::MxLayoutTokens::groupGap
           <= filtersGroup->getX());

    auto* filterControls = findNamedComponent<juce::Component> (
        *editor, "filter_controls_row");
    auto* highPass = findNamedComponent<mx::MxKnob> (*editor, "hp_hz");
    auto* highPassToggle = findNamedComponent<mx::MxToggle> (*editor, "hp_enabled");
    auto* linkToggle = findNamedComponent<mx::MxToggle> (*editor, "filter_link");
    auto* lowPass = findNamedComponent<mx::MxKnob> (*editor, "lp_hz");
    auto* lowPassToggle = findNamedComponent<mx::MxToggle> (*editor, "lp_enabled");
    REQUIRE (filterControls != nullptr);
    REQUIRE (highPass != nullptr);
    REQUIRE (highPassToggle != nullptr);
    REQUIRE (linkToggle != nullptr);
    REQUIRE (lowPass != nullptr);
    REQUIRE (lowPassToggle != nullptr);
    CHECK (highPass->getRight() <= highPassToggle->getX());
    CHECK (highPassToggle->getRight() <= linkToggle->getX());
    CHECK (linkToggle->getRight() <= lowPass->getX());
    CHECK (lowPass->getRight() <= lowPassToggle->getX());

    auto* stereoMeter = findNamedComponent<StereoLevelMeter> (
        *editor, "output_level_meter");
    REQUIRE (stereoMeter != nullptr);
    CHECK (stereoMeter->getChannelCount() == 2);
    CHECK (stereoMeter->getWidth() > 0);
    CHECK (stereoMeter->getHeight() > 0);
    processor.setParameterValue ("mix", 0.0f);
    processor.prepareToPlay (44100.0, 64);
    juce::AudioBuffer<float> signal (2, 64);
    juce::MidiBuffer midi;
    signal.clear();
    signal.setSample (0, 0, 0.75f);
    signal.setSample (1, 0, 0.5f);
    processor.processBlock (signal, midi);
    REQUIRE (processor.getOutputPeakLeft() > 0.0f);
    REQUIRE (processor.getOutputPeakRight() > 0.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    CHECK (stereoMeter->getTargetLevelDb (0) > -60.0f);
    CHECK (stereoMeter->getTargetLevelDb (1) > -60.0f);

    bool hasTapAction = false;
    mx::MxButton* resetButton = nullptr;
    visitComponents (*editor, [&] (juce::Component& component)
    {
        if (auto* button = dynamic_cast<mx::MxButton*> (&component))
        {
            hasTapAction = hasTapAction || button->getButtonText() == "TAP";
            if (button->getButtonText() == "RESET")
                resetButton = button;
        }
    });
    CHECK (hasTapAction);
    REQUIRE (resetButton != nullptr);
    auto* presetSelector = findNamedComponent<mx::MxComboBox> (*editor, "preset");
    REQUIRE (presetSelector != nullptr);
    CHECK (presetSelector->getComboBox().getNumItems() >= 16);
    for (int id = 1; id <= presetSelector->getComboBox().getNumItems(); ++id)
        presetSelector->setSelectedId (id, juce::sendNotificationSync);
    presetSelector->setSelectedId (2, juce::sendNotificationSync);
    CHECK (std::abs (processor.getParameters().getRawParameterValue ("delay_ms")->load()
                     - 95.0f) < 0.01f);
    resetButton->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
    CHECK (std::abs (processor.getParameters().getRawParameterValue ("delay_ms")->load()
                     - 375.0f) < 0.01f);
}
