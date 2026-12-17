#include "FilterMasterProcessor.h"

#include "FilterMasterEditor.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace
{
constexpr float pi = 3.14159265358979323846f;
constexpr float minimumFrequency = 20.0f;
constexpr float maximumFrequency = 20000.0f;

void addFloat (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
               const juce::String& id, const juce::String& name, float minimum,
               float maximum, float initial, const juce::String& label = {},
               float skew = 1.0f)
{
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (id, 1), name,
        juce::NormalisableRange<float> (minimum, maximum, 0.01f, skew),
        initial, juce::AudioParameterFloatAttributes().withLabel (label)));
}

void calculateBiquad (int type, float frequency, float q, float gainDb,
                      float rate, int slope, float& b0, float& b1, float& b2,
                      float& a1, float& a2) noexcept
{
    const float w0 = 2.0f * pi * std::clamp (frequency, 5.0f, rate * 0.45f) / rate;
    const float cosine = std::cos (w0);
    const float sine = std::sin (w0);
    const float alpha = sine / (2.0f * std::clamp (q, 0.1f, 30.0f));
    float a0 = 1.0f;

    switch (type)
    {
        case 0: // Low Pass
            b0 = (1.0f - cosine) * 0.5f;
            b1 = 1.0f - cosine;
            b2 = b0;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosine;
            a2 = 1.0f - alpha;
            break;
        case 1: // High Pass
            b0 = (1.0f + cosine) * 0.5f;
            b1 = -(1.0f + cosine);
            b2 = b0;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosine;
            a2 = 1.0f - alpha;
            break;
        case 2: // Band Pass
            b0 = alpha;
            b1 = 0.0f;
            b2 = -alpha;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosine;
            a2 = 1.0f - alpha;
            break;
        case 3: // Notch
            b0 = 1.0f;
            b1 = -2.0f * cosine;
            b2 = 1.0f;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosine;
            a2 = 1.0f - alpha;
            break;
        case 4: // Low Shelf
        case 5: // High Shelf
        {
            const float amplitude = std::pow (10.0f, gainDb / 40.0f);
            constexpr std::array<float, 4> shelfSlopes { 1.0f, 0.7f, 0.4f, 0.25f };
            const auto shelfSlope = std::clamp (
                shelfSlopes[static_cast<std::size_t> (juce::jlimit (0, 3, slope))]
                    / std::sqrt (std::clamp (q / 0.707f, 0.25f, 16.0f)),
                0.1f, 1.0f);
            const float shelfAlpha = sine * 0.5f * std::sqrt (
                (amplitude + 1.0f / amplitude) * (1.0f / shelfSlope - 1.0f) + 2.0f);
            const float twoRootAAlpha = 2.0f * std::sqrt (amplitude) * shelfAlpha;
            if (type == 4)
            {
                b0 = amplitude * ((amplitude + 1.0f) - (amplitude - 1.0f) * cosine
                                  + twoRootAAlpha);
                b1 = 2.0f * amplitude * ((amplitude - 1.0f) - (amplitude + 1.0f) * cosine);
                b2 = amplitude * ((amplitude + 1.0f) - (amplitude - 1.0f) * cosine
                                  - twoRootAAlpha);
                a0 = (amplitude + 1.0f) + (amplitude - 1.0f) * cosine + twoRootAAlpha;
                a1 = -2.0f * ((amplitude - 1.0f) + (amplitude + 1.0f) * cosine);
                a2 = (amplitude + 1.0f) + (amplitude - 1.0f) * cosine - twoRootAAlpha;
            }
            else
            {
                b0 = amplitude * ((amplitude + 1.0f) + (amplitude - 1.0f) * cosine
                                  + twoRootAAlpha);
                b1 = -2.0f * amplitude * ((amplitude - 1.0f) + (amplitude + 1.0f) * cosine);
                b2 = amplitude * ((amplitude + 1.0f) + (amplitude - 1.0f) * cosine
                                  - twoRootAAlpha);
                a0 = (amplitude + 1.0f) - (amplitude - 1.0f) * cosine + twoRootAAlpha;
                a1 = 2.0f * ((amplitude - 1.0f) - (amplitude + 1.0f) * cosine);
                a2 = (amplitude + 1.0f) - (amplitude - 1.0f) * cosine - twoRootAAlpha;
            }
            break;
        }
        default:
            b0 = 1.0f;
            b1 = b2 = a1 = a2 = 0.0f;
            return;
    }

    const float inverseA0 = 1.0f / a0;
    b0 *= inverseA0;
    b1 *= inverseA0;
    b2 *= inverseA0;
    a1 *= inverseA0;
    a2 *= inverseA0;
}
}

FilterMasterProcessor::FilterMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "FilterMasterState", createParameterLayout())
{
    for (auto& sample : spectrumSamples)
        sample.store (0.0f, std::memory_order_relaxed);
}

juce::AudioProcessorValueTreeState::ParameterLayout
FilterMasterProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const juce::StringArray types {
        "Low Pass", "High Pass", "Band Pass", "Notch", "Low Shelf", "High Shelf"
    };
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("type", 1), "Type", types, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("slope", 1), "Slope",
        juce::StringArray { "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 1));
    addFloat (layout, "cutoff", "Cutoff",
              minimumFrequency, maximumFrequency, 12000.0f, "Hz", 0.25f);
    addFloat (layout, "q", "Resonance", 0.3f, 20.0f, 0.707f, "Q", 0.35f);
    addFloat (layout, "gain", "Shelf Gain", -18.0f, 18.0f, 0.0f, "dB");
    addFloat (layout, "mix", "Mix", 0.0f, 100.0f, 100.0f, "%");
    addFloat (layout, "output_gain_db", "Output", -24.0f, 18.0f, 0.0f, "dB");
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("bypass", 1), "Bypass", false));
    return layout;
}

void FilterMasterProcessor::Biquad::setCoefficients (
    float newB0, float newB1, float newB2, float newA1, float newA2) noexcept
{
    b0 = newB0;
    b1 = newB1;
    b2 = newB2;
    a1 = newA1;
    a2 = newA2;
}

float FilterMasterProcessor::Biquad::process (float input) noexcept
{
    const auto output = b0 * input + z1;
    z1 = b1 * input - a1 * output + z2;
    z2 = b2 * input - a2 * output;
    return output;
}

void FilterMasterProcessor::setParameterValue (const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter (id))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

float FilterMasterProcessor::getParameterValue (const juce::String& id) const noexcept
{
    const auto* value = parameters.getRawParameterValue (id);
    return value != nullptr ? value->load (std::memory_order_relaxed) : 0.0f;
}

void FilterMasterProcessor::prepareToPlay (double rate, int)
{
    sampleRate = std::max (1.0, rate);
    spectrumWritePosition.store (0, std::memory_order_relaxed);
    for (auto& channel : filterSections)
        for (auto& section : channel)
            section.reset();
}

void FilterMasterProcessor::updateFilterCoefficients (
    float cutoff, float q, float gainDb, int type, int slope) noexcept
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    if (slope == 0 && (type == 0 || type == 1))
    {
        const auto tangent = std::tan (pi * std::clamp (
            cutoff, 5.0f, static_cast<float> (sampleRate * 0.45)) / static_cast<float> (sampleRate));
        const auto normalisation = 1.0f / (1.0f + tangent);
        b0 = type == 0 ? tangent * normalisation : normalisation;
        b1 = type == 0 ? b0 : -normalisation;
        b2 = 0.0f;
        a1 = (tangent - 1.0f) * normalisation;
        a2 = 0.0f;
    }
    else
    {
        calculateBiquad (type, cutoff, q, gainDb, static_cast<float> (sampleRate), slope,
                         b0, b1, b2, a1, a2);
    }

    for (auto& channel : filterSections)
        for (auto& section : channel)
            section.setCoefficients (b0, b1, b2, a1, a2);
}

float FilterMasterProcessor::processChannelFilter (int channel, float sample, int sectionCount) noexcept
{
    auto& sections = filterSections[static_cast<std::size_t> (channel)];
    float output = sample;
    for (int section = 0; section < sectionCount; ++section)
        output = sections[static_cast<std::size_t> (section)].process (output);
    return output;
}

void FilterMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channelCount = std::min (2, buffer.getNumChannels());
    if (channelCount == 0)
        return;

    const bool bypassed = getParameterValue ("bypass") >= 0.5f;
    const int type = juce::jlimit (0, 5, static_cast<int> (std::round (getParameterValue ("type"))));
    int slope = juce::jlimit (0, 3, static_cast<int> (std::round (getParameterValue ("slope"))));
    if ((type == 2 || type == 3) && slope == 0)
        slope = 1;

    constexpr std::array<int, 4> sectionsForSlope { 1, 1, 2, 4 };
    const int sectionCount = type >= 4 ? 1 : sectionsForSlope[static_cast<std::size_t> (slope)];

    const float cutoff = std::clamp (
        getParameterValue ("cutoff"), minimumFrequency, static_cast<float> (sampleRate * 0.45));
    const float q = std::clamp (getParameterValue ("q"), 0.3f, 20.0f);
    const float gainDb = getParameterValue ("gain");
    const float mix = std::clamp (getParameterValue ("mix") * 0.01f, 0.0f, 1.0f);
    const float outputGain = juce::Decibels::decibelsToGain (getParameterValue ("output_gain_db"));

    if (! bypassed)
        updateFilterCoefficients (cutoff, q, gainDb, type, slope);

    float blockPeakLeft = 0.0f;
    float blockPeakRight = 0.0f;
    const int sampleCount = buffer.getNumSamples();

    for (int sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex)
    {
        const float inputLeft = buffer.getSample (0, sampleIndex);
        const float inputRight = channelCount > 1 ? buffer.getSample (1, sampleIndex) : inputLeft;

        float outputLeft = inputLeft;
        float outputRight = inputRight;
        if (! bypassed)
        {
            const float wetLeft = processChannelFilter (0, inputLeft, sectionCount);
            const float wetRight = channelCount > 1
                ? processChannelFilter (1, inputRight, sectionCount)
                : wetLeft;
            outputLeft = (inputLeft + (wetLeft - inputLeft) * mix) * outputGain;
            outputRight = (inputRight + (wetRight - inputRight) * mix) * outputGain;
        }

        buffer.setSample (0, sampleIndex, outputLeft);
        if (channelCount > 1)
            buffer.setSample (1, sampleIndex, outputRight);
        for (int channel = 2; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample (channel, sampleIndex, 0.0f);

        blockPeakLeft = std::max (blockPeakLeft, std::abs (outputLeft));
        blockPeakRight = std::max (blockPeakRight, std::abs (outputRight));

        const auto position = spectrumWritePosition.load (std::memory_order_relaxed);
        spectrumSamples[static_cast<std::size_t> (position)].store (
            0.5f * (inputLeft + inputRight), std::memory_order_relaxed);
        spectrumWritePosition.store ((position + 1) % spectrumBufferSize,
                                     std::memory_order_release);
    }

    outputPeaks[0].store (std::max (blockPeakLeft,
        outputPeaks[0].load (std::memory_order_relaxed) * 0.88f), std::memory_order_relaxed);
    outputPeaks[1].store (std::max (blockPeakRight,
        outputPeaks[1].load (std::memory_order_relaxed) * 0.88f), std::memory_order_relaxed);
}

bool FilterMasterProcessor::copySpectrumSnapshot (float* destination, int capacity) const noexcept
{
    if (destination == nullptr || capacity < spectrumBufferSize)
        return false;
    const auto end = spectrumWritePosition.load (std::memory_order_acquire);
    const auto start = (end - spectrumBufferSize + spectrumBufferSize) % spectrumBufferSize;
    for (int index = 0; index < spectrumBufferSize; ++index)
    {
        const auto position = (start + index) % spectrumBufferSize;
        destination[index] = spectrumSamples[static_cast<std::size_t> (position)]
                                 .load (std::memory_order_relaxed);
    }
    return true;
}

juce::AudioProcessorEditor* FilterMasterProcessor::createEditor()
{
    return createFilterMasterEditor (*this);
}

void FilterMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void FilterMasterProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
    {
        const auto restored = juce::ValueTree::fromXml (*xml);
        if (restored.isValid() && restored.getType() == parameters.state.getType())
            parameters.replaceState (restored);
    }
}
