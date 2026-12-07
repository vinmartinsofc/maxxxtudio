#include "HarmonicMasterProcessor.h"
#include "HarmonicMasterEditor.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace
{
void addFloatParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                        const juce::String& id, const juce::String& name,
                        float minimum, float maximum, float initial, const juce::String& unit = {})
{
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (id, 1), name,
        juce::NormalisableRange<float> (minimum, maximum, 0.01f),
        initial, juce::AudioParameterFloatAttributes().withLabel (unit)));
}

void addBoolParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                       const juce::String& id, const juce::String& name, bool initial)
{
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID (id, 1), name, initial));
}

float fastTanh (float value)
{
    return juce::dsp::FastMathApproximations::tanh (juce::jlimit (-5.0f, 5.0f, value));
}
}

HarmonicMasterProcessor::HarmonicMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "HarmonicMasterState", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout
HarmonicMasterProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    addFloatParameter (layout, "input_db", "Input", -24.0f, 24.0f, 0.0f, "dB");
    addFloatParameter (layout, "effect", "Effect", 0.0f, 100.0f, 0.0f, "%");
    addFloatParameter (layout, "curve", "Curve", -50.0f, 50.0f, 0.0f);
    addFloatParameter (layout, "output_db", "Output", -24.0f, 12.0f, 0.0f, "dB");
    addBoolParameter (layout, "clip_0db", "Clip at 0 dB", true);
    addBoolParameter (layout, "band_split", "Three-band processing", false);
    addBoolParameter (layout, "enabled", "Effect in", true);
    return layout;
}

bool HarmonicMasterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == output && (input == juce::AudioChannelSet::mono()
                               || input == juce::AudioChannelSet::stereo());
}

float HarmonicMasterProcessor::getParameter (const char* id) const
{
    const auto* value = parameters.getRawParameterValue (id);
    return value != nullptr ? value->load (std::memory_order_relaxed) : 0.0f;
}

void HarmonicMasterProcessor::setParameterValue (const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter (id))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

void HarmonicMasterProcessor::resetParametersToDefaults()
{
    for (auto* parameter : juce::AudioProcessor::getParameters())
        if (parameter != nullptr)
            parameter->setValueNotifyingHost (parameter->getDefaultValue());
}

void HarmonicMasterProcessor::prepareToPlay (double newSampleRate, int maximumBlockSize)
{
    const double sampleRate = std::max (newSampleRate, 1.0);
    const juce::dsp::ProcessSpec spec {
        sampleRate, static_cast<juce::uint32> (std::max (1, maximumBlockSize)), 2
    };

    for (int channel = 0; channel < 2; ++channel)
    {
        auto& lowBand = lowBandFilters[static_cast<std::size_t> (channel)];
        lowBand.prepare (spec);
        lowBand.setCutoffFrequency (200.0f);
        lowBand.reset();

        auto& upperBand = upperBandFilters[static_cast<std::size_t> (channel)];
        upperBand.prepare (spec);
        upperBand.setCutoffFrequency (2000.0f);
        upperBand.reset();

        auto& lowBandAlignment = lowBandPhaseAlignmentFilters[static_cast<std::size_t> (channel)];
        lowBandAlignment.prepare (spec);
        lowBandAlignment.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
        lowBandAlignment.setCutoffFrequency (2000.0f);
        lowBandAlignment.reset();
    }

    for (auto& peak : inputPeaks)
        peak.store (0.0f, std::memory_order_relaxed);
    for (auto& peak : outputPeaks)
        peak.store (0.0f, std::memory_order_relaxed);
    effectActivity.store (0.0f, std::memory_order_relaxed);
    inputClip.store (false, std::memory_order_relaxed);
    outputClip.store (false, std::memory_order_relaxed);
}

float HarmonicMasterProcessor::shapeSample (float input, float curve)
{
    const float normalizedCurve = juce::jlimit (-1.0f, 1.0f, curve / 50.0f);
    const float drive = std::exp2 (1.0f + normalizedCurve * 2.0f);
    const float normalization = std::tanh (drive);
    return std::tanh (input * drive) / normalization;
}

float HarmonicMasterProcessor::processEffect (float sample, float drive, float normalization) const
{
    return fastTanh (sample * drive) / normalization;
}

float HarmonicMasterProcessor::getInputPeak (int channel) const
{
    return inputPeaks[static_cast<std::size_t> (std::clamp (channel, 0, 1))]
        .load (std::memory_order_relaxed);
}

float HarmonicMasterProcessor::getOutputPeak (int channel) const
{
    return outputPeaks[static_cast<std::size_t> (std::clamp (channel, 0, 1))]
        .load (std::memory_order_relaxed);
}

void HarmonicMasterProcessor::clearInputMeterPeaks() noexcept
{
    for (auto& peak : inputPeaks)
        peak.store (0.0f, std::memory_order_relaxed);
    inputClip.store (false, std::memory_order_relaxed);
}

void HarmonicMasterProcessor::clearOutputMeterPeaks() noexcept
{
    for (auto& peak : outputPeaks)
        peak.store (0.0f, std::memory_order_relaxed);
    effectActivity.store (0.0f, std::memory_order_relaxed);
    outputClip.store (false, std::memory_order_relaxed);
}

void HarmonicMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channelCount = std::min (2, buffer.getNumChannels());
    const int sampleCount = buffer.getNumSamples();
    if (channelCount == 0 || sampleCount == 0)
        return;

    const float inputGain = juce::Decibels::decibelsToGain (getParameter ("input_db"));
    const float outputGain = juce::Decibels::decibelsToGain (getParameter ("output_db"));
    const float amount = getParameter ("effect") * 0.01f;
    const float curve = getParameter ("curve");
    const float curveDrive = std::exp2 (1.0f + juce::jlimit (-1.0f, 1.0f, curve / 50.0f) * 2.0f);
    const float curveNormalization = fastTanh (curveDrive);
    const bool effectEnabled = getParameter ("enabled") >= 0.5f;
    const bool inputLimitEnabled = getParameter ("clip_0db") >= 0.5f;
    const bool bandSplit = getParameter ("band_split") >= 0.5f;
    std::array<float, 2> blockInputPeaks {}, blockOutputPeaks {};
    float activitySum = 0.0f;
    bool inputOver = false;
    bool outputOver = false;

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        for (int channel = 0; channel < channelCount; ++channel)
        {
            const auto channelIndex = static_cast<std::size_t> (channel);
            const float original = buffer.getSample (channel, sample);
            const float gainedInput = original * inputGain;
            blockInputPeaks[channelIndex] = std::max (
                blockInputPeaks[channelIndex], std::abs (gainedInput));
            inputOver = inputOver || std::abs (gainedInput) > 1.0f;

            float wet = gainedInput;
            if (bandSplit)
            {
                const float processInput = inputLimitEnabled
                    ? juce::jlimit (-1.0f, 1.0f, gainedInput)
                    : juce::jlimit (-2.0f, 2.0f, gainedInput);
                float low = 0.0f, upper = 0.0f, mid = 0.0f, high = 0.0f;
                lowBandFilters[channelIndex].processSample (channel, processInput, low, upper);
                upperBandFilters[channelIndex].processSample (channel, upper, mid, high);
                low = lowBandPhaseAlignmentFilters[channelIndex].processSample (channel, low);
                if (effectEnabled && amount > 0.0f)
                    wet = processEffect (low, curveDrive, curveNormalization)
                        + processEffect (mid, curveDrive, curveNormalization)
                        + processEffect (high, curveDrive, curveNormalization);
            }
            else if (effectEnabled && amount > 0.0f)
                wet = processEffect (inputLimitEnabled
                    ? juce::jlimit (-1.0f, 1.0f, gainedInput)
                    : juce::jlimit (-2.0f, 2.0f, gainedInput),
                    curveDrive, curveNormalization);

            activitySum += std::abs (wet - gainedInput) * amount;
            const float processed = (gainedInput + (wet - gainedInput) * amount) * outputGain;
            outputOver = outputOver || std::abs (processed) > 1.0f;
            blockOutputPeaks[channelIndex] = std::max (
                blockOutputPeaks[channelIndex], std::abs (processed));
            buffer.setSample (channel, sample, processed);
        }
    }

    for (int channel = 0; channel < 2; ++channel)
    {
        const auto channelIndex = static_cast<std::size_t> (channel);
        const float inputPeak = channel < channelCount ? blockInputPeaks[channelIndex] : 0.0f;
        const float outputPeak = channel < channelCount ? blockOutputPeaks[channelIndex] : 0.0f;
        inputPeaks[channelIndex].store (
            std::max (inputPeak, inputPeaks[channelIndex].load (std::memory_order_relaxed) * 0.88f),
            std::memory_order_relaxed);
        outputPeaks[channelIndex].store (
            std::max (outputPeak, outputPeaks[channelIndex].load (std::memory_order_relaxed) * 0.88f),
            std::memory_order_relaxed);
    }
    effectActivity.store (activitySum / static_cast<float> (sampleCount * channelCount),
                          std::memory_order_relaxed);
    inputClip.store (inputOver, std::memory_order_relaxed);
    outputClip.store (outputOver, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* HarmonicMasterProcessor::createEditor()
{
    return createHarmonicMasterEditor (*this);
}

void HarmonicMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void HarmonicMasterProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
    {
        const auto restored = juce::ValueTree::fromXml (*xml);
        if (restored.isValid() && restored.getType() == parameters.state.getType())
            parameters.replaceState (restored);
    }
}
