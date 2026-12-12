#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <vector>

namespace mx
{
struct MxPresetValue
{
    juce::String parameterId;
    float normalizedValue = 0.0f;
};

struct MxFactoryPreset
{
    juce::String name;
    std::vector<MxPresetValue> values;
    juce::String category;
};

class MxPresetManager final
{
public:
    MxPresetManager (juce::AudioProcessor&, juce::String pluginName,
                     std::vector<MxFactoryPreset>, juce::String currentPresetName,
                     std::function<void (const juce::String&)> setProjectPresetName);

    juce::StringArray getPresetNames() const;
    int getCurrentPresetIndex() const;
    const juce::String& getCurrentPresetName() const noexcept { return currentPresetName; }
    bool isCurrentUserPreset() const;
    bool isModified() const;
    const juce::String& getStorageError() const noexcept { return storageError; }

    bool loadPreset (int index, juce::String& error);
    bool saveCurrentPreset (juce::String& error);
    bool saveAs (const juce::String& name, juce::String& error);
    bool renameCurrentPreset (const juce::String& name, juce::String& error);
    bool deleteCurrentPreset (juce::String& error);

private:
    struct UserPreset
    {
        juce::String name;
        juce::File file;
        std::vector<MxPresetValue> values;
    };

    bool reloadUserPresets (juce::String& error);
    bool parseUserPreset (const juce::File&, UserPreset&, juce::String& error) const;
    bool writeUserPreset (const juce::String&, const std::vector<MxPresetValue>&,
                          const juce::File&, juce::String& error) const;
    bool validateName (const juce::String&, const juce::String& exceptName,
                       juce::String& error) const;
    bool applyValues (const std::vector<MxPresetValue>&, juce::String& error);
    std::vector<MxPresetValue> captureValues() const;
    std::vector<MxPresetValue> completeValues (
        const std::vector<MxPresetValue>&) const;
    int findPresetIndex (const juce::String&) const;
    juce::AudioProcessorParameter* findParameter (const juce::String&) const;
    void setCurrentPresetName (const juce::String&);

    juce::AudioProcessor& processor;
    juce::String pluginName;
    std::vector<MxFactoryPreset> factoryPresets;
    std::vector<UserPreset> userPresets;
    juce::File presetDirectory;
    juce::String currentPresetName;
    std::vector<MxPresetValue> baselineValues;
    std::function<void (const juce::String&)> setProjectPresetName;
    juce::String storageError;
    bool baselineValid = false;
};
}
