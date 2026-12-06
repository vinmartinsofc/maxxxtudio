#include "DelayMasterProcessor.h"
#include "MxCheckBox.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxMeter.h"
#include "MxPanel.h"
#include "MxSkin.h"
#include "MxToggle.h"
#include <catch2/catch_test_macros.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include <memory>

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

TEST_CASE ("Delay Master editor lays out its audio controls", "[delay-master]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DelayMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    mx::MxKnob* feedbackKnob = nullptr;
    juce::Label* feedbackValue = nullptr;
    mx::MxComboBox* timeMode = nullptr;
    mx::MxComboBox* rightGrid = nullptr;
    mx::MxMeter* outputMeter = nullptr;
    int visiblePanels = 0;

    for (int index = 0; index < editor->getNumChildComponents(); ++index)
    {
        auto* child = editor->getChildComponent (index);
        if (child->getName() == "feedback")
            feedbackKnob = dynamic_cast<mx::MxKnob*> (child);
        else if (child->getName() == "sync_mode")
            timeMode = dynamic_cast<mx::MxComboBox*> (child);
        else if (child->getName() == "division_right")
            rightGrid = dynamic_cast<mx::MxComboBox*> (child);
        else if (child->getName() == "output_meter_left")
            outputMeter = dynamic_cast<mx::MxMeter*> (child);
        else if (dynamic_cast<mx::MxPanel*> (child) != nullptr)
        {
            REQUIRE (child->isVisible());
            REQUIRE (child->getWidth() > 0);
            REQUIRE (child->getHeight() > 0);
            ++visiblePanels;
        }
    }

    REQUIRE (visiblePanels == 5);
    REQUIRE (feedbackKnob != nullptr);
    REQUIRE (feedbackKnob->isVisible());
    REQUIRE (feedbackKnob->getWidth() > 0);
    REQUIRE (timeMode != nullptr);
    REQUIRE (timeMode->isVisible());
    REQUIRE (timeMode->getWidth() > 0);
    for (int index = 0; index < feedbackKnob->getNumChildComponents(); ++index)
        if (feedbackKnob->getChildComponent (index)->getName() == "feedback_value")
            feedbackValue = dynamic_cast<juce::Label*> (feedbackKnob->getChildComponent (index));
    REQUIRE (feedbackValue != nullptr);
    REQUIRE (feedbackValue->getText() == "38%");
    feedbackKnob->getSlider().setValue (75.0, juce::sendNotificationSync);
    REQUIRE (feedbackValue->getText() == "75%");
    REQUIRE (rightGrid != nullptr);
    rightGrid->setSelectedId (5, juce::sendNotificationSync);
    REQUIRE (processor.getParameters().getRawParameterValue ("dual")->load() >= 0.5f);
    REQUIRE (outputMeter != nullptr);
    REQUIRE (outputMeter->isVisible());
    REQUIRE (outputMeter->getWidth() > 0);
}

TEST_CASE ("Delay Master editor uses below-knob labels and LED checkboxes", "[delay-master]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DelayMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    const auto skin = mx::MxSkin::current();
    constexpr std::array<const char*, 6> checkboxNames {
        "invert_left", "invert_right", "hp_enabled", "lp_enabled", "lofi", "filter_link"
    };
    std::array<bool, checkboxNames.size()> foundCheckboxes {};
    int toggleCount = 0;
    int knobsWithBelowLabels = 0;
    int echoDisplays = 0;

    for (int index = 0; index < editor->getNumChildComponents(); ++index)
    {
        auto* child = editor->getChildComponent (index);
        if (dynamic_cast<mx::MxCheckBox*> (child) != nullptr)
        {
            for (std::size_t checkboxIndex = 0; checkboxIndex < checkboxNames.size();
                 ++checkboxIndex)
                if (child->getName() == checkboxNames[checkboxIndex])
                {
                    foundCheckboxes[checkboxIndex] = child->isVisible()
                                                   && child->getWidth() > 0;
                    break;
                }
        }
        if (dynamic_cast<mx::MxToggle*> (child) != nullptr)
            ++toggleCount;
        if (dynamic_cast<mx::MxGlassDisplay*> (child) != nullptr)
            ++echoDisplays;

        auto* knob = dynamic_cast<mx::MxKnob*> (child);
        if (knob == nullptr)
            continue;

        juce::Label* nameLabel = nullptr;
        juce::Label* valueLabel = nullptr;
        for (int labelIndex = 0; labelIndex < knob->getNumChildComponents(); ++labelIndex)
        {
            auto* label = dynamic_cast<juce::Label*> (knob->getChildComponent (labelIndex));
            if (label == nullptr)
                continue;
            if (label->getName().isEmpty())
                nameLabel = label;
            else if (label->getName() == knob->getName() + "_value")
                valueLabel = label;
        }
        REQUIRE (nameLabel != nullptr);
        REQUIRE (valueLabel != nullptr);
        CHECK (nameLabel->getY() >= knob->getSlider().getBottom());
        CHECK (nameLabel->findColour (juce::Label::textColourId)
               == skin.textPrimary);
        CHECK (valueLabel->findColour (juce::Label::textColourId)
               == skin.textSecondary);
        ++knobsWithBelowLabels;
    }

    for (const auto found : foundCheckboxes)
        CHECK (found);
    CHECK (toggleCount == 2);
    CHECK (knobsWithBelowLabels == 10);
    CHECK (echoDisplays == 0);
}
