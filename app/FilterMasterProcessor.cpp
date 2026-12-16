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
        case 0:
            b0 = (1.0f - cosine) * 0.5f;
            b1 = 1.0f - cosine;
            b2 = b0;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosine;
            a2 = 1.0f - alpha;
            break;
        case 1:
            b0 = (1.0f + cosine) * 0.5f;
            b1 = -(1.0f + cosine);
            b2 = b0;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosine;
            a2 = 1.0f - alpha;
            break;
        case 2:
            b0 = alpha;
            b1 = 0.0f;
            b2 = -alpha;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosine;
            a2 = 1.0f - alpha;
            break;
        case 3:
            b0 = 1.0f;
            b1 = -2.0f * cosine;
            b2 = 1.0f;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosine;
            a2 = 1.0f - alpha;
            break;
        case 4:
        case 5:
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
            b0 = b1 = b2 = a1 = a2 = 0.0f;
            b0 = 1.0f;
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
    const juce::StringArray types { "Low Pass", "High Pass", "Band Pass",
                                    "Notch", "Low Shelf", "High Shelf" };
    for (int index = 0; index < filterCount; ++index)
    {
        const auto prefix = "filter_" + juce::String (index + 1) + "_";
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID (prefix + "enabled", 1), "Filter " + juce::String (index + 1),
            index == 0));
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID (prefix + "type", 1), "Filter type", types, 0));
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID (prefix + "slope", 1), "Filter slope",
            juce::StringArray { "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 1));
        addFloat (layout, prefix + "cutoff", "Cutoff",
                  minimumFrequency, maximumFrequency,
                  std::array<float, 4> { 12000.0f, 900.0f, 3600.0f, 9000.0f }[
                      static_cast<std::size_t> (index)], "Hz", 0.25f);
        addFloat (layout, prefix + "q", "Resonance", 0.3f, 20.0f, 0.707f, "Q", 0.35f);
        addFloat (layout, prefix + "drive", "Drive", 0.0f, 24.0f, 0.0f, "dB");
        addFloat (layout, prefix + "gain", "Shelf gain", -18.0f, 18.0f, 0.0f, "dB");
        addFloat (layout, prefix + "lfo_cutoff_amount", "LFO cutoff amount",
                  -4.0f, 4.0f, 0.0f, "oct");
        addFloat (layout, prefix + "env_cutoff_amount", "Envelope cutoff amount",
                  -4.0f, 4.0f, 0.0f, "oct");
        addFloat (layout, prefix + "lfo_q_amount", "LFO resonance amount",
                  -1.0f, 1.0f, 0.0f, "Q");
        addFloat (layout, prefix + "env_q_amount", "Envelope resonance amount",
                  -1.0f, 1.0f, 0.0f, "Q");
    }
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("routing", 1), "Routing",
        juce::StringArray { "Serial", "Parallel" }, 0));
    addFloat (layout, "mix", "Mix", 0.0f, 100.0f, 100.0f, "%");
    addFloat (layout, "output_gain_db", "Output gain", -24.0f, 18.0f, 0.0f, "dB");
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("lfo_sync", 1), "LFO tempo sync", false));
    addFloat (layout, "lfo_rate_hz", "LFO rate", 0.02f, 20.0f, 0.5f, "Hz", 0.5f);
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("lfo_division", 1), "LFO division",
        juce::StringArray { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" }, 2));
    addFloat (layout, "env_attack_ms", "Envelope attack", 1.0f, 500.0f, 10.0f, "ms", 0.4f);
    addFloat (layout, "env_release_ms", "Envelope release", 10.0f, 2000.0f, 180.0f, "ms", 0.4f);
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
    lfoPhase = 0.0;
    envelope = 0.0f;
    spectrumWritePosition.store (0, std::memory_order_relaxed);
    for (auto& filter : filters)
        for (auto& channel : filter.sections)
            for (auto& section : channel)
                section.reset();
}

void FilterMasterProcessor::updateFilterCoefficients (
    int filter, float cutoff, float q, float gainDb, int type, int slope) noexcept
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
    auto& state = filters[static_cast<std::size_t> (filter)];
    for (auto& channel : state.sections)
        for (auto& section : channel)
            section.setCoefficients (b0, b1, b2, a1, a2);
}

float FilterMasterProcessor::processFilter (int filter, int channel, float sample,
                                             float driveGain, int sectionCount) noexcept
{
    auto& sections = filters[static_cast<std::size_t> (filter)]
                         .sections[static_cast<std::size_t> (channel)];
    float output = sample;
    if (driveGain > 1.0001f)
        output = std::tanh (sample * driveGain) / std::tanh (driveGain);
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

    const auto routing = static_cast<int> (getParameterValue ("routing"));
    const auto mix = getParameterValue ("mix") * 0.01f;
    const auto outputGain = juce::Decibels::decibelsToGain (
        getParameterValue ("output_gain_db"));
    const auto synced = getParameterValue ("lfo_sync") >= 0.5f;
    const auto division = juce::jlimit (0, 5,
        static_cast<int> (std::round (getParameterValue ("lfo_division"))));
    constexpr std::array<float, 6> divisionBeats { 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f };
    auto bpm = 120.0;
    if (auto* currentPlayHead = getPlayHead())
        if (const auto position = currentPlayHead->getPosition())
            if (const auto hostBpm = position->getBpm())
                bpm = juce::jlimit (20.0, 300.0, *hostBpm);
    const auto lfoRate = synced
        ? bpm / (60.0 * static_cast<double> (divisionBeats[static_cast<std::size_t> (division)]))
        : static_cast<double> (getParameterValue ("lfo_rate_hz"));
    const auto lfoIncrement = lfoRate / sampleRate;
    const auto attackCoefficient = std::exp (-1.0f / (static_cast<float> (sampleRate)
        * getParameterValue ("env_attack_ms") * 0.001f));
    const auto releaseCoefficient = std::exp (-1.0f / (static_cast<float> (sampleRate)
        * getParameterValue ("env_release_ms") * 0.001f));

    std::array<float, filterCount> baseCutoffs {}, baseQs {}, gains {}, drives {};
    std::array<float, filterCount> lfoCutoffAmounts {}, envCutoffAmounts {};
    std::array<float, filterCount> lfoQAmounts {}, envQAmounts {};
    std::array<int, filterCount> types {}, slopes {}, sectionCounts {};
    std::array<bool, filterCount> enabled {};
    int activeFilters = 0;
    for (int index = 0; index < filterCount; ++index)
    {
        const auto prefix = "filter_" + juce::String (index + 1) + "_";
        enabled[static_cast<std::size_t> (index)] = getParameterValue (prefix + "enabled") >= 0.5f;
        types[static_cast<std::size_t> (index)] = juce::jlimit (0, 5,
            static_cast<int> (std::round (getParameterValue (prefix + "type"))));
        baseCutoffs[static_cast<std::size_t> (index)] = getParameterValue (prefix + "cutoff");
        baseQs[static_cast<std::size_t> (index)] = getParameterValue (prefix + "q");
        gains[static_cast<std::size_t> (index)] = getParameterValue (prefix + "gain");
        lfoCutoffAmounts[static_cast<std::size_t> (index)] =
            getParameterValue (prefix + "lfo_cutoff_amount");
        envCutoffAmounts[static_cast<std::size_t> (index)] =
            getParameterValue (prefix + "env_cutoff_amount");
        lfoQAmounts[static_cast<std::size_t> (index)] =
            getParameterValue (prefix + "lfo_q_amount");
        envQAmounts[static_cast<std::size_t> (index)] =
            getParameterValue (prefix + "env_q_amount");
        int slope = juce::jlimit (0, 3,
            static_cast<int> (std::round (getParameterValue (prefix + "slope"))));
        if ((types[static_cast<std::size_t> (index)] == 2
             || types[static_cast<std::size_t> (index)] == 3) && slope == 0)
            slope = 1;
        slopes[static_cast<std::size_t> (index)] = slope;
        constexpr std::array<int, 4> sectionsForSlope { 1, 1, 2, 4 };
        sectionCounts[static_cast<std::size_t> (index)] =
            types[static_cast<std::size_t> (index)] >= 4 ? 1
                : sectionsForSlope[static_cast<std::size_t> (slope)];
        drives[static_cast<std::size_t> (index)] = juce::Decibels::decibelsToGain (
            getParameterValue (prefix + "drive"));
        activeFilters += enabled[static_cast<std::size_t> (index)] ? 1 : 0;
    }

    float blockPeakLeft = 0.0f;
    float blockPeakRight = 0.0f;
    for (int sampleIndex = 0; sampleIndex < buffer.getNumSamples(); ++sampleIndex)
    {
        const float inputLeft = buffer.getSample (0, sampleIndex);
        const float inputRight = channelCount > 1 ? buffer.getSample (1, sampleIndex) : inputLeft;
        const float detector = std::max (std::abs (inputLeft), std::abs (inputRight));
        const auto coefficient = detector > envelope ? attackCoefficient : releaseCoefficient;
        envelope = coefficient * envelope + (1.0f - coefficient) * detector;
        const auto lfoValue = static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi
                                                             * lfoPhase));
        lfoPhase += lfoIncrement;
        lfoPhase -= std::floor (lfoPhase);

        if ((sampleIndex & 7) == 0)
        {
            for (int index = 0; index < filterCount; ++index)
            {
                const auto filterIndex = static_cast<std::size_t> (index);
                const auto modulation = lfoValue * lfoCutoffAmounts[filterIndex]
                                      + envelope * envCutoffAmounts[filterIndex];
                const auto cutoff = std::clamp (
                    baseCutoffs[filterIndex] * std::exp2 (modulation),
                    minimumFrequency, static_cast<float> (sampleRate * 0.45));
                const auto q = std::clamp (
                    baseQs[filterIndex] + lfoValue * lfoQAmounts[filterIndex] * 10.0f
                        + envelope * envQAmounts[filterIndex] * 10.0f,
                    0.3f, 20.0f);
                updateFilterCoefficients (index, cutoff, q, gains[filterIndex],
                    types[filterIndex], slopes[filterIndex]);
            }
        }

        const auto processChannel = [&] (int channel, float input)
        {
            float wet = input;
            if (activeFilters > 0 && routing == 0)
            {
                for (int index = 0; index < filterCount; ++index)
                    if (enabled[static_cast<std::size_t> (index)])
                        wet = processFilter (index, channel, wet,
                            drives[static_cast<std::size_t> (index)],
                            sectionCounts[static_cast<std::size_t> (index)]);
            }
            else if (activeFilters > 0)
            {
                wet = 0.0f;
                for (int index = 0; index < filterCount; ++index)
                    if (enabled[static_cast<std::size_t> (index)])
                        wet += processFilter (index, channel, input,
                            drives[static_cast<std::size_t> (index)],
                            sectionCounts[static_cast<std::size_t> (index)]);
                wet /= static_cast<float> (activeFilters);
            }
            return (input + (wet - input) * mix) * outputGain;
        };

        const auto outputLeft = processChannel (0, inputLeft);
        const auto outputRight = channelCount > 1
            ? processChannel (1, inputRight) : outputLeft;
        buffer.setSample (0, sampleIndex, outputLeft);
        if (channelCount > 1)
            buffer.setSample (1, sampleIndex, outputRight);
        blockPeakLeft = std::max (blockPeakLeft, std::abs (outputLeft));
        blockPeakRight = std::max (blockPeakRight, std::abs (outputRight));
        for (int channel = 2; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample (channel, sampleIndex, 0.0f);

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
