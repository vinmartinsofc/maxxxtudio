#include "ReverbMasterProcessor.h"
#include "ReverbMasterEditor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace
{
constexpr float pi = 3.14159265358979323846f;
constexpr std::array<float, 4> combDelaySeconds { 0.0297f, 0.0371f, 0.0411f, 0.0437f };
constexpr std::array<float, 2> allpassDelaySeconds { 0.0051f, 0.0017f };
constexpr std::array<float, 3> modeDelayScales { 0.72f, 0.95f, 1.23f };
constexpr std::array<float, 3> modeDiffusionGains { 0.53f, 0.64f, 0.62f };
}

void ReverbMasterProcessor::DelayLine::prepare (std::size_t capacity)
{
    samples.assign (std::max<std::size_t> (capacity, 2), 0.0f);
    writeIndex = 0;
}

void ReverbMasterProcessor::DelayLine::reset()
{
    std::fill (samples.begin(), samples.end(), 0.0f);
    writeIndex = 0;
}

float ReverbMasterProcessor::DelayLine::read (std::size_t delaySamples) const
{
    if (samples.size() < 2)
        return 0.0f;

    const auto delay = std::clamp<std::size_t> (delaySamples, 1, samples.size() - 1);
    const auto readIndex = (writeIndex + samples.size() - delay) % samples.size();
    return samples[readIndex];
}

void ReverbMasterProcessor::DelayLine::write (float sample)
{
    if (samples.empty())
        return;

    samples[writeIndex] = sample;
    writeIndex = (writeIndex + 1) % samples.size();
}

void ReverbMasterProcessor::CombLine::prepare (std::size_t capacity)
{
    line.prepare (capacity);
    filterState = 0.0f;
}

void ReverbMasterProcessor::CombLine::reset()
{
    line.reset();
    filterState = 0.0f;
}

float ReverbMasterProcessor::CombLine::process (float input, std::size_t delaySamples,
                                                float feedback, float dampingCoefficient)
{
    const auto delayed = line.read (delaySamples);
    filterState = delayed * (1.0f - dampingCoefficient)
                + filterState * dampingCoefficient;
    line.write (input + feedback * filterState);
    return delayed;
}

void ReverbMasterProcessor::AllpassLine::prepare (std::size_t capacity)
{
    line.prepare (capacity);
}

void ReverbMasterProcessor::AllpassLine::reset()
{
    line.reset();
}

float ReverbMasterProcessor::AllpassLine::process (float input, std::size_t delaySamples,
                                                   float gain)
{
    const auto delayed = line.read (delaySamples);
    const auto output = delayed - gain * input;
    line.write (input + gain * output);
    return output;
}

ReverbMasterProcessor::ReverbMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "ReverbMasterState", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout
ReverbMasterProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("mode", 1), "Type",
        juce::StringArray { "Room", "Plate", "Hall" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("predelay_ms", 1), "Pre-delay",
        juce::NormalisableRange<float> (0.0f, 250.0f, 0.1f), 25.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("decay_s", 1), "Decay",
        juce::NormalisableRange<float> (0.3f, 20.0f, 0.01f, 0.35f), 2.5f,
        juce::AudioParameterFloatAttributes().withLabel ("s")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("size", 1), "Size",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 55.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("damping", 1), "Damping",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("width", 1), "Width",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("mix", 1), "Wet / dry",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    return layout;
}

float ReverbMasterProcessor::getParameter (const char* id) const
{
    const auto* value = parameters.getRawParameterValue (id);
    return value != nullptr ? value->load (std::memory_order_relaxed) : 0.0f;
}

void ReverbMasterProcessor::setParameterValue (const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter (id))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

void ReverbMasterProcessor::resetParametersToDefaults()
{
    for (auto* parameter : juce::AudioProcessor::getParameters())
        if (parameter != nullptr)
            parameter->setValueNotifyingHost (parameter->getDefaultValue());
}

void ReverbMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    const auto combCapacity = static_cast<std::size_t> (std::ceil (sampleRate * 0.2)) + 2;
    const auto allpassCapacity = static_cast<std::size_t> (std::ceil (sampleRate * 0.04)) + 2;
    const auto predelayCapacity = static_cast<std::size_t> (std::ceil (sampleRate * 0.25)) + 2;

    for (auto& channel : combLines)
        for (auto& line : channel)
            line.prepare (combCapacity);
    for (auto& channel : allpassLines)
        for (auto& line : channel)
            line.prepare (allpassCapacity);
    for (auto& buffer : predelayBuffers)
        buffer.assign (predelayCapacity, 0.0f);

    predelayWriteIndex = 0;
    outputPeaks[0].store (0.0f, std::memory_order_relaxed);
    outputPeaks[1].store (0.0f, std::memory_order_relaxed);
    inputPeaks[0].store (0.0f, std::memory_order_relaxed);
    inputPeaks[1].store (0.0f, std::memory_order_relaxed);
    wetPeaks[0].store (0.0f, std::memory_order_relaxed);
    wetPeaks[1].store (0.0f, std::memory_order_relaxed);
}

void ReverbMasterProcessor::releaseResources()
{
    for (auto& channel : combLines)
        for (auto& line : channel)
            line.line.samples.clear();
    for (auto& channel : allpassLines)
        for (auto& line : channel)
            line.line.samples.clear();
    for (auto& buffer : predelayBuffers)
        buffer.clear();
}

void ReverbMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto channels = std::min (2, buffer.getNumChannels());
    if (channels == 0 || combLines[0][0].line.samples.empty())
        return;

    for (int channel = 2; channel < buffer.getNumChannels(); ++channel)
        buffer.clear (channel, 0, buffer.getNumSamples());

    const auto mode = juce::jlimit (0, 2, juce::roundToInt (getParameter ("mode")));
    const auto size = 0.65f + 0.7f * getParameter ("size") * 0.01f;
    const auto decay = std::max (getParameter ("decay_s"), 0.3f);
    const auto damping = juce::jlimit (0.0f, 1.0f, getParameter ("damping") * 0.01f);
    const auto width = juce::jlimit (0.0f, 1.0f, getParameter ("width") * 0.01f);
    const auto mix = juce::jlimit (0.0f, 1.0f, getParameter ("mix") * 0.01f);
    const auto dryGain = 1.0f - mix;
    const auto wetGain = mix;
    const auto predelaySamples = std::min (
        static_cast<std::size_t> (std::round (
            getParameter ("predelay_ms") * 0.001 * sampleRate)),
        predelayBuffers[0].size() - 1);
    const auto maximumCutoff = static_cast<float> (std::min (20000.0, sampleRate * 0.45));
    const auto minimumCutoff = std::min (700.0f, maximumCutoff);
    const auto cutoff = maximumCutoff
                      * std::pow (minimumCutoff / maximumCutoff, damping);
    const auto dampingCoefficient = std::exp (-2.0f * pi * cutoff
                                               / static_cast<float> (sampleRate));

    std::array<std::array<std::size_t, 4>, 2> combDelays {};
    std::array<std::array<float, 4>, 2> combFeedback {};
    std::array<std::array<std::size_t, 2>, 2> allpassDelays {};
    for (std::size_t channel = 0; channel < 2; ++channel)
    {
        for (std::size_t index = 0; index < combDelaySeconds.size(); ++index)
        {
            const auto channelOffset = channel == 0 ? 1.0f : 1.0f + 0.011f * (index + 1);
            const auto delay = combDelaySeconds[index] * static_cast<float> (sampleRate)
                             * modeDelayScales[static_cast<std::size_t> (mode)]
                             * size * channelOffset;
            combDelays[channel][index] = static_cast<std::size_t> (std::max (1.0f, std::round (delay)));
            combFeedback[channel][index] = std::pow (
                0.001f, static_cast<float> (combDelays[channel][index])
                           / (static_cast<float> (sampleRate) * decay));
        }

        for (std::size_t index = 0; index < allpassDelaySeconds.size(); ++index)
        {
            const auto channelOffset = channel == 0 ? 1.0f : 1.035f;
            const auto delay = allpassDelaySeconds[index] * static_cast<float> (sampleRate)
                             * modeDelayScales[static_cast<std::size_t> (mode)]
                             * size * channelOffset;
            allpassDelays[channel][index] =
                static_cast<std::size_t> (std::max (1.0f, std::round (delay)));
        }
    }

    const auto diffusionGain = modeDiffusionGains[static_cast<std::size_t> (mode)];
    std::array<float, 2> peaks {}, blockInputPeaks {}, blockWetPeaks {};
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto dryLeft = buffer.getSample (0, sample);
        const auto dryRight = channels > 1 ? buffer.getSample (1, sample) : dryLeft;
        blockInputPeaks[0] = std::max (blockInputPeaks[0], std::abs (dryLeft));
        blockInputPeaks[1] = std::max (blockInputPeaks[1], std::abs (dryRight));
        const std::array<float, 2> dry { dryLeft, dryRight };
        std::array<float, 2> delayedInput {};
        for (std::size_t channel = 0; channel < 2; ++channel)
        {
            delayedInput[channel] = predelaySamples == 0
                ? dry[channel]
                : predelayBuffers[channel][(predelayWriteIndex
                    + predelayBuffers[channel].size() - predelaySamples)
                    % predelayBuffers[channel].size()];
            predelayBuffers[channel][predelayWriteIndex] = dry[channel];
        }
        predelayWriteIndex = (predelayWriteIndex + 1) % predelayBuffers[0].size();

        std::array<float, 2> wet {};
        for (std::size_t channel = 0; channel < 2; ++channel)
        {
            auto value = 0.0f;
            for (std::size_t index = 0; index < combDelaySeconds.size(); ++index)
                value += combLines[channel][index].process (
                    delayedInput[channel] * 0.25f, combDelays[channel][index],
                    combFeedback[channel][index], dampingCoefficient);
            for (std::size_t index = 0; index < allpassDelaySeconds.size(); ++index)
                value = allpassLines[channel][index].process (
                    value, allpassDelays[channel][index], diffusionGain);
            wet[channel] = value;
        }

        const auto wetMid = 0.5f * (wet[0] + wet[1]);
        const auto wetSide = 0.5f * (wet[0] - wet[1]) * width;
        wet[0] = wetMid + wetSide;
        wet[1] = wetMid - wetSide;
        blockWetPeaks[0] = std::max (blockWetPeaks[0], std::abs (wet[0]));
        blockWetPeaks[1] = std::max (blockWetPeaks[1], std::abs (wet[1]));

        const auto outputLeft = dryLeft * dryGain + wet[0] * wetGain;
        const auto outputRight = dryRight * dryGain + wet[1] * wetGain;
        buffer.setSample (0, sample, outputLeft);
        if (channels > 1)
            buffer.setSample (1, sample, outputRight);
        peaks[0] = std::max (peaks[0], std::abs (outputLeft));
        peaks[1] = std::max (peaks[1], std::abs (outputRight));
    }

    outputPeaks[0].store (peaks[0], std::memory_order_relaxed);
    outputPeaks[1].store (peaks[1], std::memory_order_relaxed);
    inputPeaks[0].store (blockInputPeaks[0], std::memory_order_relaxed);
    inputPeaks[1].store (blockInputPeaks[1], std::memory_order_relaxed);
    wetPeaks[0].store (blockWetPeaks[0], std::memory_order_relaxed);
    wetPeaks[1].store (blockWetPeaks[1], std::memory_order_relaxed);
}

double ReverbMasterProcessor::getTailLengthSeconds() const
{
    return static_cast<double> (getParameter ("decay_s"))
         + static_cast<double> (getParameter ("predelay_ms")) / 1000.0;
}

juce::AudioProcessorEditor* ReverbMasterProcessor::createEditor()
{
    return createReverbMasterEditor (*this);
}

void ReverbMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = parameters.copyState().createXml())
    {
        xml->setAttribute ("presetName", presetName);
        copyXmlToBinary (*xml, destination);
    }
}

void ReverbMasterProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
    {
        const auto restored = juce::ValueTree::fromXml (*xml);
        if (restored.isValid() && restored.getType() == parameters.state.getType())
        {
            parameters.replaceState (restored);
            presetName = xml->getStringAttribute ("presetName");
        }
    }
}
