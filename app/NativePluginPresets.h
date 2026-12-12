#pragma once

#include "MxPresetManager.h"

#include <cmath>
#include <initializer_list>
#include <utility>

namespace mx
{
using NativePresetChange = std::pair<juce::String, juce::String>;

inline MxFactoryPreset makeNativeFactoryPreset (
    juce::AudioProcessor& processor, const juce::String& name,
    std::initializer_list<NativePresetChange> changes = {})
{
    std::vector<MxPresetValue> values;
    for (auto* parameter : processor.getParameters())
        if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter))
            values.push_back ({ identified->paramID, parameter->getDefaultValue() });

    for (const auto& change : changes)
    {
        bool found = false;
        for (auto* parameter : processor.getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == change.first)
            {
                const auto* booleanParameter =
                    dynamic_cast<juce::AudioParameterBool*> (parameter);
                const auto normalizedValue = booleanParameter != nullptr
                    ? (change.second.equalsIgnoreCase ("On")
                       || change.second == "1" || change.second.equalsIgnoreCase ("true")
                        ? 1.0f : 0.0f)
                    : [&]
                    {
                        if (auto* floatParameter =
                                dynamic_cast<juce::AudioParameterFloat*> (parameter);
                            floatParameter != nullptr
                            && change.second.trim().endsWith ("%"))
                        {
                            const auto percentage = change.second.trim()
                                .dropLastCharacters (1).trim().getFloatValue();
                            const auto physicalValue = floatParameter->range.end <= 2.0f
                                ? percentage * 0.01f : percentage;
                            return floatParameter->range.convertTo0to1 (physicalValue);
                        }
                        return parameter->getValueForText (change.second);
                    }();
                jassert (std::isfinite (normalizedValue));
                for (auto& value : values)
                    if (value.parameterId == change.first)
                    {
                        value.normalizedValue = juce::jlimit (0.0f, 1.0f, normalizedValue);
                        found = true;
                        break;
                    }
                break;
            }
        jassert (found);
    }

    return { name, std::move (values) };
}
}
