#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <vector>

class MxAudioProcessorABState final
{
public:
    void initialise (juce::AudioProcessor& processor)
    {
        capture (processor, slots[0]);
        slots[1] = slots[0];
        activeSlot = 0;
    }

    bool isStateB() const noexcept { return activeSlot == 1; }

    void swapTo (juce::AudioProcessor& processor, bool toB)
    {
        const int targetSlot = toB ? 1 : 0;
        if (targetSlot == activeSlot)
            return;

        capture (processor, slots[static_cast<std::size_t> (activeSlot)]);
        activeSlot = targetSlot;
        apply (processor, slots[static_cast<std::size_t> (activeSlot)]);
    }

private:
    static void capture (juce::AudioProcessor& processor, std::vector<float>& target)
    {
        const auto& parameters = processor.getParameters();
        target.resize (static_cast<std::size_t> (parameters.size()));
        for (int i = 0; i < parameters.size(); ++i)
            if (auto* param = parameters[i])
                target[static_cast<std::size_t> (i)] = param->getValue();
    }

    static void apply (juce::AudioProcessor& processor, const std::vector<float>& source)
    {
        const auto& parameters = processor.getParameters();
        const int count = std::min (parameters.size(), static_cast<int> (source.size()));
        for (int i = 0; i < count; ++i)
            if (auto* param = parameters[i])
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (source[static_cast<std::size_t> (i)]);
                param->endChangeGesture();
            }
    }

    std::vector<float> slots[2];
    int activeSlot = 0;
};
