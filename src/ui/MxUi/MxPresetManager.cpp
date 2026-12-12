#include "MxPresetManager.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace mx
{
namespace
{
bool namesEqual (const juce::String& left, const juce::String& right)
{
    return left.equalsIgnoreCase (right);
}

bool validPresetNameCharacters (const juce::String& name)
{
    if (name.isEmpty() || name.length() > 64
        || name.endsWithChar ('.') || name.endsWithChar (' '))
        return false;

    for (auto character : name)
        if (character < 32 || juce::String ("<>:\"/\\|?*").containsChar (character))
            return false;

    const auto baseName = name.upToFirstOccurrenceOf (".", false, false).toUpperCase();
    static const juce::StringArray reservedNames {
        "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5",
        "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4",
        "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    };
    return ! reservedNames.contains (baseName);
}
}

MxPresetManager::MxPresetManager (
    juce::AudioProcessor& targetProcessor, juce::String targetPluginName,
    std::vector<MxFactoryPreset> presets, juce::String initialPresetName,
    std::function<void (const juce::String&)> updateProjectPresetName)
    : processor (targetProcessor),
      pluginName (std::move (targetPluginName)),
      factoryPresets (std::move (presets)),
      presetDirectory (juce::File::getSpecialLocation (
          juce::File::userApplicationDataDirectory)
          .getChildFile ("MaXXXtudio")
          .getChildFile ("Presets")
          .getChildFile (pluginName)),
      currentPresetName (std::move (initialPresetName)),
      setProjectPresetName (std::move (updateProjectPresetName))
{
    juce::String error;
    if (! reloadUserPresets (error))
    {
        storageError = error;
        juce::Logger::writeToLog (error);
    }

    if (currentPresetName.isEmpty() && ! factoryPresets.empty())
    {
        currentPresetName = factoryPresets.front().name;
        if (setProjectPresetName)
            setProjectPresetName (currentPresetName);
    }

    const auto index = findPresetIndex (currentPresetName);
    if (index >= 0)
    {
        const auto presetValues = index < static_cast<int> (factoryPresets.size())
            ? factoryPresets[static_cast<std::size_t> (index)].values
            : userPresets[static_cast<std::size_t> (
                index - static_cast<int> (factoryPresets.size()))].values;
        baselineValues = completeValues (presetValues);
    }
    else
    {
        baselineValues = captureValues();
    }
    baselineValid = ! baselineValues.empty();
}

juce::StringArray MxPresetManager::getPresetNames() const
{
    juce::StringArray names;
    for (const auto& preset : factoryPresets)
        names.add (preset.name);
    for (const auto& preset : userPresets)
        names.add (preset.name);
    return names;
}

int MxPresetManager::getCurrentPresetIndex() const
{
    return findPresetIndex (currentPresetName);
}

bool MxPresetManager::isCurrentUserPreset() const
{
    return getCurrentPresetIndex() >= static_cast<int> (factoryPresets.size());
}

bool MxPresetManager::isModified() const
{
    if (! baselineValid)
        return false;

    const auto current = captureValues();
    if (current.size() != baselineValues.size())
        return true;
    for (std::size_t index = 0; index < current.size(); ++index)
        if (current[index].parameterId != baselineValues[index].parameterId
            || std::abs (current[index].normalizedValue
                         - baselineValues[index].normalizedValue) > 0.00001f)
            return true;
    return false;
}

bool MxPresetManager::loadPreset (int index, juce::String& error)
{
    const auto factoryCount = static_cast<int> (factoryPresets.size());
    if (index < 0 || index >= factoryCount + static_cast<int> (userPresets.size()))
    {
        error = "The selected preset no longer exists.";
        return false;
    }

    const auto& presetName = index < factoryCount
        ? factoryPresets[static_cast<std::size_t> (index)].name
        : userPresets[static_cast<std::size_t> (index - factoryCount)].name;
    const auto& values = index < factoryCount
        ? factoryPresets[static_cast<std::size_t> (index)].values
        : userPresets[static_cast<std::size_t> (index - factoryCount)].values;
    if (! applyValues (values, error))
        return false;

    setCurrentPresetName (presetName);
    baselineValues = completeValues (values);
    baselineValid = ! baselineValues.empty();
    return true;
}

bool MxPresetManager::saveCurrentPreset (juce::String& error)
{
    const auto index = getCurrentPresetIndex();
    if (index < static_cast<int> (factoryPresets.size()))
    {
        error = "Factory presets are read-only. Use Save As to create a user preset.";
        return false;
    }

    const auto userIndex = index - static_cast<int> (factoryPresets.size());
    if (userIndex < 0 || userIndex >= static_cast<int> (userPresets.size()))
    {
        error = "The selected user preset no longer exists.";
        return false;
    }

    const auto values = captureValues();
    if (! writeUserPreset (currentPresetName, values,
                           userPresets[static_cast<std::size_t> (userIndex)].file, error))
        return false;
    userPresets[static_cast<std::size_t> (userIndex)].values = values;
    baselineValues = values;
    baselineValid = ! values.empty();
    return true;
}

bool MxPresetManager::saveAs (const juce::String& name, juce::String& error)
{
    const auto normalizedName = name.trim();
    if (! validateName (normalizedName, {}, error))
        return false;
    const auto file = presetDirectory.getChildFile (normalizedName + ".xml");
    const auto values = captureValues();
    if (! writeUserPreset (normalizedName, values, file, error))
        return false;
    if (! reloadUserPresets (error))
        return false;
    setCurrentPresetName (normalizedName);
    baselineValues = values;
    baselineValid = ! values.empty();
    return true;
}

bool MxPresetManager::renameCurrentPreset (const juce::String& name, juce::String& error)
{
    const auto index = getCurrentPresetIndex();
    if (index < static_cast<int> (factoryPresets.size()))
    {
        error = "Factory presets cannot be renamed.";
        return false;
    }
    const auto userIndex = index - static_cast<int> (factoryPresets.size());
    if (userIndex < 0 || userIndex >= static_cast<int> (userPresets.size()))
    {
        error = "The selected user preset no longer exists.";
        return false;
    }

    const auto normalizedName = name.trim();
    if (! validateName (normalizedName, currentPresetName, error))
        return false;
    const auto oldFile = userPresets[static_cast<std::size_t> (userIndex)].file;
    const auto newFile = presetDirectory.getChildFile (normalizedName + ".xml");
    const auto values = userPresets[static_cast<std::size_t> (userIndex)].values;
    if (! writeUserPreset (normalizedName, values, newFile, error))
        return false;
    if (! oldFile.deleteFile())
    {
        newFile.deleteFile();
        error = "Could not remove the previous preset file.";
        return false;
    }
    if (! reloadUserPresets (error))
        return false;
    setCurrentPresetName (normalizedName);
    baselineValues = completeValues (values);
    baselineValid = ! baselineValues.empty();
    return true;
}

bool MxPresetManager::deleteCurrentPreset (juce::String& error)
{
    const auto index = getCurrentPresetIndex();
    if (index < static_cast<int> (factoryPresets.size()))
    {
        error = "Factory presets cannot be deleted.";
        return false;
    }
    const auto userIndex = index - static_cast<int> (factoryPresets.size());
    if (userIndex < 0 || userIndex >= static_cast<int> (userPresets.size()))
    {
        error = "The selected user preset no longer exists.";
        return false;
    }
    if (! userPresets[static_cast<std::size_t> (userIndex)].file.deleteFile())
    {
        error = "Could not delete the selected preset file.";
        return false;
    }
    if (! reloadUserPresets (error))
        return false;
    return loadPreset (0, error);
}

bool MxPresetManager::reloadUserPresets (juce::String& error)
{
    userPresets.clear();
    if (! presetDirectory.createDirectory())
    {
        error = "Could not create preset folder: " + presetDirectory.getFullPathName();
        return false;
    }

    juce::Array<juce::File> files;
    presetDirectory.findChildFiles (files, juce::File::findFiles, false, "*.xml");
    for (const auto& file : files)
    {
        UserPreset preset;
        juce::String parseError;
        if (! parseUserPreset (file, preset, parseError))
        {
            juce::Logger::writeToLog (parseError);
            continue;
        }

        auto duplicate = false;
        for (const auto& factory : factoryPresets)
            duplicate = duplicate || namesEqual (factory.name, preset.name);
        for (const auto& existing : userPresets)
            duplicate = duplicate || namesEqual (existing.name, preset.name);
        if (duplicate)
        {
            juce::Logger::writeToLog (
                "Duplicate preset name ignored: " + preset.name);
            continue;
        }
        userPresets.push_back (std::move (preset));
    }

    std::sort (userPresets.begin(), userPresets.end(), [] (const auto& left, const auto& right)
    {
        return left.name.compareIgnoreCase (right.name) < 0;
    });
    return true;
}

bool MxPresetManager::parseUserPreset (const juce::File& file, UserPreset& result,
                                      juce::String& error) const
{
    const auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("MaXXXtudioPreset")
        || xml->getStringAttribute ("plugin") != pluginName)
    {
        error = "Invalid preset XML: " + file.getFullPathName();
        return false;
    }

    const auto name = xml->getStringAttribute ("name").trim();
    if (! validPresetNameCharacters (name))
    {
        error = "Invalid preset name in file: " + file.getFullPathName();
        return false;
    }

    std::unordered_set<std::string> seenIds;
    for (auto* node = xml->getFirstChildElement(); node != nullptr; node = node->getNextElement())
    {
        if (! node->hasTagName ("Parameter") || ! node->hasAttribute ("id")
            || ! node->hasAttribute ("value"))
        {
            error = "Invalid parameter entry in preset file: " + file.getFullPathName();
            return false;
        }
        const auto id = node->getStringAttribute ("id");
        const auto numericValue = node->getDoubleAttribute ("value");
        if (id.isEmpty() || ! std::isfinite (numericValue)
            || findParameter (id) == nullptr
            || ! seenIds.insert (id.toStdString()).second)
        {
            error = "Invalid or duplicate parameter in preset file: "
                  + file.getFullPathName();
            return false;
        }
        result.values.push_back ({ id, juce::jlimit (
            0.0f, 1.0f, static_cast<float> (numericValue)) });
    }
    if (result.values.empty())
    {
        error = "Preset contains no parameters: " + file.getFullPathName();
        return false;
    }
    result.name = name;
    result.file = file;
    return true;
}

bool MxPresetManager::writeUserPreset (
    const juce::String& name, const std::vector<MxPresetValue>& values,
    const juce::File& file, juce::String& error) const
{
    if (values.empty())
    {
        error = "There are no identified parameters to save.";
        return false;
    }
    juce::XmlElement xml ("MaXXXtudioPreset");
    xml.setAttribute ("plugin", pluginName);
    xml.setAttribute ("name", name);
    xml.setAttribute ("format", 1);
    for (const auto& value : values)
    {
        auto* parameter = xml.createNewChildElement ("Parameter");
        parameter->setAttribute ("id", value.parameterId);
        parameter->setAttribute ("value", static_cast<double> (
            juce::jlimit (0.0f, 1.0f, value.normalizedValue)));
    }
    if (! file.replaceWithText (xml.toString()))
    {
        error = "Could not write preset file: " + file.getFullPathName();
        return false;
    }
    return true;
}

bool MxPresetManager::validateName (const juce::String& name,
                                   const juce::String& exceptName,
                                   juce::String& error) const
{
    if (! validPresetNameCharacters (name))
    {
        error = "Preset names must be 1-64 characters and cannot contain "
                "control characters or <>:\"/\\|?*.";
        return false;
    }
    for (const auto& factory : factoryPresets)
        if (! namesEqual (factory.name, exceptName)
            && namesEqual (factory.name, name))
        {
            error = "A factory preset already uses that name.";
            return false;
        }
    for (const auto& preset : userPresets)
        if (! namesEqual (preset.name, exceptName)
            && namesEqual (preset.name, name))
        {
            error = "A user preset already uses that name.";
            return false;
        }
    return true;
}

bool MxPresetManager::applyValues (const std::vector<MxPresetValue>& values,
                                   juce::String& error)
{
    if (values.empty())
    {
        error = "The selected preset contains no parameter values.";
        return false;
    }

    std::vector<std::pair<juce::AudioProcessorParameter*, float>> changes;
    changes.reserve (values.size());
    for (const auto& value : values)
    {
        auto* parameter = findParameter (value.parameterId);
        if (parameter == nullptr || ! std::isfinite (value.normalizedValue))
        {
            error = "The selected preset contains an invalid parameter value.";
            return false;
        }
        changes.emplace_back (parameter, juce::jlimit (
            0.0f, 1.0f, value.normalizedValue));
    }
    for (auto& change : changes)
        change.first->beginChangeGesture();
    for (auto& change : changes)
        change.first->setValueNotifyingHost (change.second);
    for (auto& change : changes)
        change.first->endChangeGesture();
    return true;
}

std::vector<MxPresetValue> MxPresetManager::captureValues() const
{
    std::vector<MxPresetValue> values;
    const auto parameters = processor.getParameters();
    values.reserve (parameters.size());
    for (auto* parameter : parameters)
        if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter))
            values.push_back ({ identified->paramID,
                                juce::jlimit (0.0f, 1.0f, parameter->getValue()) });
    return values;
}

std::vector<MxPresetValue> MxPresetManager::completeValues (
    const std::vector<MxPresetValue>& values) const
{
    auto complete = captureValues();
    for (const auto& value : values)
    {
        const auto found = std::find_if (complete.begin(), complete.end(),
            [&] (const auto& current) { return current.parameterId == value.parameterId; });
        if (found != complete.end())
            found->normalizedValue = juce::jlimit (0.0f, 1.0f, value.normalizedValue);
    }
    return complete;
}

int MxPresetManager::findPresetIndex (const juce::String& name) const
{
    for (std::size_t index = 0; index < factoryPresets.size(); ++index)
        if (namesEqual (factoryPresets[index].name, name))
            return static_cast<int> (index);
    for (std::size_t index = 0; index < userPresets.size(); ++index)
        if (namesEqual (userPresets[index].name, name))
            return static_cast<int> (factoryPresets.size() + index);
    return -1;
}

juce::AudioProcessorParameter* MxPresetManager::findParameter (
    const juce::String& parameterId) const
{
    for (auto* parameter : processor.getParameters())
        if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
            identified != nullptr && identified->paramID == parameterId)
            return parameter;
    return nullptr;
}

void MxPresetManager::setCurrentPresetName (const juce::String& name)
{
    currentPresetName = name;
    if (setProjectPresetName)
        setProjectPresetName (currentPresetName);
}
}
