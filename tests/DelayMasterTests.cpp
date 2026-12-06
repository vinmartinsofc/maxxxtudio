#include "DelayMasterProcessor.h"
#include "MxComboBox.h"
#include "MxKnob.h"
#include "MxMeter.h"
#include "MxPanel.h"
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
