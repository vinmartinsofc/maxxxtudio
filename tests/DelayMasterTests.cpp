#include "DelayMasterProcessor.h"
#include "MxComboBox.h"
#include "MxKnob.h"
#include "MxMeter.h"
#include <catch2/catch_test_macros.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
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
    mx::MxKnob* feedback = nullptr;
    juce::Label* feedbackValue = nullptr;
    mx::MxComboBox* timeMode = nullptr;
    mx::MxComboBox* rightGrid = nullptr;
    mx::MxMeter* leftOutputMeter = nullptr;
    mx::MxMeter* rightOutputMeter = nullptr;

    const auto valueLabelFor = [] (mx::MxKnob* knob) -> juce::Label*
    {
        for (int index = 0; index < knob->getNumChildComponents(); ++index)
        {
            auto* child = knob->getChildComponent (index);
            if (child->getName() == knob->getName() + "_value")
                return dynamic_cast<juce::Label*> (child);
        }
        return nullptr;
    };

    for (int index = 0; index < editor->getNumChildComponents(); ++index)
    {
        auto* child = editor->getChildComponent (index);
        if (child->getName() == "feedback")
            feedback = dynamic_cast<mx::MxKnob*> (child);
        else if (child->getName() == "sync_mode")
            timeMode = dynamic_cast<mx::MxComboBox*> (child);
        else if (child->getName() == "division_right")
            rightGrid = dynamic_cast<mx::MxComboBox*> (child);
        else if (child->getName() == "output_meter")
            leftOutputMeter = dynamic_cast<mx::MxMeter*> (child);
        else if (child->getName() == "output_meter_right")
            rightOutputMeter = dynamic_cast<mx::MxMeter*> (child);
    }

    REQUIRE (feedback != nullptr);
    REQUIRE (feedback->isVisible());
    REQUIRE (feedback->getWidth() > 0);
    REQUIRE (timeMode != nullptr);
    REQUIRE (timeMode->isVisible());
    REQUIRE (timeMode->getWidth() > 0);
    feedbackValue = valueLabelFor (feedback);
    REQUIRE (feedbackValue != nullptr);
    REQUIRE (feedbackValue->getText() == "38%");
    feedback->getSlider().setValue (75.0, juce::sendNotificationSync);
    REQUIRE (feedbackValue->getText() == "75%");
    for (int index = 0; index < editor->getNumChildComponents(); ++index)
    {
        auto* child = editor->getChildComponent (index);
        if (auto* knob = dynamic_cast<mx::MxKnob*> (child))
        {
            if (knob->getName() == "tempo_bpm")
            {
                const auto* valueLabel = valueLabelFor (knob);
                REQUIRE (valueLabel != nullptr);
                REQUIRE (valueLabel->getText() == "120 BPM");
            }
            else if (knob->getName() == "mod_rate")
            {
                const auto* valueLabel = valueLabelFor (knob);
                REQUIRE (valueLabel != nullptr);
                REQUIRE (valueLabel->getText() == "0.35 Hz");
            }
            else if (knob->getName() == "lp_hz")
            {
                const auto* valueLabel = valueLabelFor (knob);
                REQUIRE (valueLabel != nullptr);
                REQUIRE (valueLabel->getText() == "16.0 kHz");
            }
        }
    }
    REQUIRE (rightGrid != nullptr);
    rightGrid->setSelectedId (5, juce::sendNotificationSync);
    REQUIRE (processor.getParameters().getRawParameterValue ("dual")->load() >= 0.5f);
    REQUIRE (leftOutputMeter != nullptr);
    REQUIRE (leftOutputMeter->isVisible());
    REQUIRE (leftOutputMeter->getWidth() > 0);
    REQUIRE (rightOutputMeter != nullptr);
    REQUIRE (rightOutputMeter->isVisible());
    REQUIRE (rightOutputMeter->getWidth() > 0);
}
