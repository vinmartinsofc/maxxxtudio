#include <catch2/catch_test_macros.hpp>
#include "AudioEngine.h"
#include "NativeEffectProcessors.h"
#include "MxComboBox.h"
#include "MxPluginShell.h"
#include "StereoLevelMeter.h"
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace
{
void setNormalizedParameter (ChainMasterProcessor& processor, const juce::String& id, float value)
{
    if (auto* parameter = processor.parameters.getParameter (id))
        parameter->setValueNotifyingHost (value);
}
}

TEST_CASE ("Chain Master applies its editable envelope and persists its shape")
{
    ChainMasterProcessor processor;
    processor.prepareToPlay (48000.0, 512);
    processor.setShape ({ { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } });
    setNormalizedParameter (processor, "depth", 1.0f);
    setNormalizedParameter (processor, "mix", 1.0f);
    setNormalizedParameter (processor, "smoothing", 0.0f);
    setNormalizedParameter (processor, "time_mode", 1.0f);

    juce::AudioBuffer<float> buffer (4, 256);
    buffer.clear();
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 1.0f);
        buffer.setSample (1, sample, 1.0f);
    }
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
    CHECK (std::abs (buffer.getSample (0, 200)) < 0.02f);

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    ChainMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (restored.getShape().size() == 2);
    CHECK (std::abs (restored.shapeValueAt (0.5f)) < 0.001f);
}

TEST_CASE ("Chain Master exposes factory patterns and routes track sidechains")
{
    const auto names = ChainMasterProcessor::factoryPresetNames();
    REQUIRE (names.size() >= 16);
    CHECK (names.contains ("Kick Gap 1/16"));
    CHECK (names.contains ("Sine"));
    CHECK (names.contains ("Square"));

    ChainMasterProcessor presets;
    REQUIRE (presets.shapeValueAt (0.5f) > 0.9f);
    const auto risingSaw = names.indexOf ("Rising Saw");
    REQUIRE (risingSaw >= 0);
    presets.loadFactoryPreset (risingSaw);
    CHECK (std::abs (presets.shapeValueAt (0.25f) - 0.25f) < 0.01f);
    presets.loadFactoryPreset (names.indexOf ("Square"));
    CHECK (presets.shapeValueAt (0.25f) > 0.9f);
    CHECK (presets.shapeValueAt (0.75f) < 0.1f);

    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    engine.addTrack (2, roll::TrackType::Audio);
    const int deviceId = engine.addNativeEffect (1, AudioEngine::chainMasterPluginIdentifier);
    REQUIRE (deviceId > 0);
    CHECK (AudioEngine::isNativeEffectIdentifier (AudioEngine::chainMasterPluginIdentifier));

    int sidechainConnections = 0;
    for (const auto& node : engine.graph().getNodes())
        if (node->getProcessor()->getName() == "Chain Master")
            for (const auto& connection : engine.graph().getConnections())
                if (connection.destination.nodeID == node->nodeID
                    && (connection.destination.channelIndex == 2
                        || connection.destination.channelIndex == 3))
                    ++sidechainConnections;
    CHECK (sidechainConnections == 2);
}

TEST_CASE ("Chain Master editor is hosted by the shared Mx UI shell")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    ChainMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);
    CHECK (editor->getWidth() == mx::MxLayoutTokens::chainSizeMWidth);
    CHECK (editor->getHeight() == mx::MxLayoutTokens::chainSizeMHeight);
    mx::MxPluginShell* shell = nullptr;
    mx::MxComboBox* preset = nullptr;
    mx::MxComboBox* shapePreset = nullptr;
    std::function<void (juce::Component&)> visit = [&] (juce::Component& parent)
    {
        if (auto* candidate = dynamic_cast<mx::MxPluginShell*> (&parent))
            shell = candidate;
        if (auto* combo = dynamic_cast<mx::MxComboBox*> (&parent))
        {
            if (combo->getName() == "preset")
                preset = combo;
            else if (combo->getName() == "chain_shape_preset")
                shapePreset = combo;
        }
        for (int index = 0; index < parent.getNumChildComponents(); ++index)
            visit (*parent.getChildComponent (index));
    };
    visit (*editor);
    REQUIRE (shell != nullptr);
    REQUIRE (preset != nullptr);
    REQUIRE (shapePreset != nullptr);
    CHECK (shell->arePresetControlsVisible());
    CHECK (shapePreset->isVisible());
    CHECK (preset->getComboBox().getNumItems() >= 5);
    CHECK (shapePreset->getComboBox().getNumItems()
           == ChainMasterProcessor::factoryPresetNames().size());
    const auto shapePresetNames = ChainMasterProcessor::factoryPresetNames();
    CHECK (shapePreset->getWidth()
           == mx::MxPresetBar::selectorWidthForNames (shapePresetNames));
    CHECK (shapePreset->getComboBox().getTooltip() == shapePresetNames[0]);
    const auto longShapeNameIndex = shapePresetNames.indexOf ("Kick Gap 1 Bar Triplet");
    REQUIRE (longShapeNameIndex >= 0);
    shapePreset->setSelectedId (longShapeNameIndex + 1);
    CHECK (shapePreset->getComboBox().getTooltip()
           == shapePresetNames[longShapeNameIndex]);
    CHECK (preset->getComboBox().getItemText (1).startsWith ("Soft Pump"));
    CHECK (preset->getSelectedId() == 1);
    preset->getComboBox().setSelectedId (2, juce::sendNotificationSync);
    CHECK (preset->getSelectedId() == 2);
    CHECK (std::abs (processor.parameters.getRawParameterValue ("depth")->load()
                     - 0.4f) < 0.001f);

    const auto captureDirectory = juce::SystemStats::getEnvironmentVariable (
        "MAXXXTUDIO_CHAIN_MASTER_SCREENSHOTS", {});
    if (captureDirectory.isNotEmpty())
    {
        const juce::File outputDirectory (captureDirectory);
        REQUIRE (outputDirectory.createDirectory().wasOk());
        editor->addToDesktop (juce::ComponentPeer::windowIsTemporary);
        editor->setVisible (true);
        mx::MxPluginShell* captureShell = nullptr;
        for (int index = 0; index < editor->getNumChildComponents(); ++index)
            if (auto* candidate = dynamic_cast<mx::MxPluginShell*> (
                    editor->getChildComponent (index)))
                captureShell = candidate;
        REQUIRE (captureShell != nullptr);
        processor.prepareToPlay (48000.0, 256);
        juce::AudioBuffer<float> buffer (4, 256);
        buffer.clear();
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            buffer.setSample (0, sample, 0.25f);
            buffer.setSample (1, sample, 0.25f);
            buffer.setSample (2, sample, 0.125f);
            buffer.setSample (3, sample, 0.125f);
        }
        juce::MidiBuffer midi;
        processor.processBlock (buffer, midi);
        REQUIRE (processor.inputLevel() > 0.0f);
        REQUIRE (processor.outputLevel() > 0.0f);
        REQUIRE (processor.sidechainLevel() > 0.0f);
        std::vector<StereoLevelMeter*> meters;
        const std::function<void (juce::Component&)> collectMeters =
            [&] (juce::Component& component)
        {
            if (auto* meter = dynamic_cast<StereoLevelMeter*> (&component))
                meters.push_back (meter);
            for (auto* child : component.getChildren())
                collectMeters (*child);
        };
        collectMeters (*editor);
        REQUIRE (meters.size() == 3);
        for (auto* meter : meters)
            CHECK (meter->getChannelCount() == 1);

        juce::PNGImageFormat png;
        const auto capture = [&] (int width, int height, const juce::String& filename)
        {
            editor->setSize (width, height);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
            for (auto* meter : meters)
            {
                if (meter->getName() == "input_level_meter")
                    meter->setLevels (processor.inputLevel(), 0.0f);
                else if (meter->getName() == "output_level_meter")
                    meter->setLevels (processor.outputLevel(), 0.0f);
                else if (meter->getName() == "sidechain_level_meter")
                    meter->setLevels (processor.sidechainLevel(), 0.0f);
            }
            editor->repaint();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
            auto image = editor->createComponentSnapshot (
                editor->getLocalBounds(), {}, true);
            REQUIRE (image.isValid());
            auto* displayPanel = meters.front()->getParentComponent();
            REQUIRE (displayPanel != nullptr);
            const auto displayImage = displayPanel->createComponentSnapshot (
                displayPanel->getLocalBounds(), {}, true);
            REQUIRE (displayImage.isValid());
            juce::Graphics imageGraphics (image);
            const auto displayBounds = shell->getDisplayBounds();
            imageGraphics.drawImageAt (displayImage,
                                       shell->getX() + displayBounds.getX(),
                                       shell->getY() + displayBounds.getY());
            const auto screenshotFile = outputDirectory.getChildFile (filename);
            if (screenshotFile.existsAsFile())
                REQUIRE (screenshotFile.deleteFile());
            auto output = screenshotFile.createOutputStream();
            REQUIRE (output != nullptr);
            REQUIRE (png.writeImageToStream (image, *output));
        };
        capture (mx::MxLayoutTokens::chainSizeSWidth,
                 mx::MxLayoutTokens::chainSizeSHeight, "Chain-Master-S.png");
        capture (mx::MxLayoutTokens::chainSizeMWidth,
                 mx::MxLayoutTokens::chainSizeMHeight, "Chain-Master-M.png");
        capture (mx::MxLayoutTokens::chainSizeLWidth,
                 mx::MxLayoutTokens::chainSizeLHeight, "Chain-Master-L.png");
    }
}
