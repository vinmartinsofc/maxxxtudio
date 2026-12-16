#include "ChorusMasterProcessor.h"

#include "ChorusMasterEditor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace
{
constexpr float pi = 3.14159265358979323846f;
constexpr float maximumDelayMilliseconds = 40.0f;
constexpr std::array<float, 7> divisionBeats {
    2.0f, 1.0f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f
};

juce::StringArray rateModeNames()
{
    return { "Free", "Sync" };
}

juce::StringArray divisionNames()
{
    return { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
}

juce::StringArray modeNames()
{
    return { "Classic", "Ensemble", "Vibrato" };
}

void addFloatParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                        const juce::String& id, const juce::String& name,
                        float minimum, float maximum, float initial,
                        const juce::String& label, float skew = 1.0f)
{
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (id, 1), name,
        juce::NormalisableRange<float> (minimum, maximum, 0.0f, skew),
        initial, juce::AudioParameterFloatAttributes().withLabel (label)));
}

void addChoiceParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                         const juce::String& id, const juce::String& name,
                         juce::StringArray choices, int initial)
{
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID (id, 1), name, std::move (choices), initial));
}
}

juce::AudioProcessorValueTreeState::ParameterLayout
ChorusMasterProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    addFloatParameter (layout, "rate", "Rate", 0.05f, 8.0f, 0.8f, "Hz", 0.35f);
    addFloatParameter (layout, "depth", "Depth", 0.0f, 1.0f, 0.55f, "%");
    addFloatParameter (layout, "delay", "Delay", 4.0f, 30.0f, 16.0f, "ms", 0.6f);
    addFloatParameter (layout, "width", "Width", 0.0f, 1.0f, 0.75f, "%");
    addFloatParameter (layout, "feedback", "Feedback", 0.0f, 0.6f, 0.12f, "%");
    addFloatParameter (layout, "mix", "Mix", 0.0f, 1.0f, 0.35f, "%");
    addChoiceParameter (layout, "rate_mode", "Rate Mode", rateModeNames(), 0);
    addChoiceParameter (layout, "division", "Rate Division", divisionNames(), 2);
    addChoiceParameter (layout, "mode", "Mode", modeNames(), 0);
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("bypass", 1), "Bypass", false));
    return layout;
}

ChorusMasterProcessor::ChorusMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "CHORUS_MASTER", createParameterLayout())
{
    rateParameter = parameters.getRawParameterValue ("rate");
    depthParameter = parameters.getRawParameterValue ("depth");
    delayParameter = parameters.getRawParameterValue ("delay");
    widthParameter = parameters.getRawParameterValue ("width");
    feedbackParameter = parameters.getRawParameterValue ("feedback");
    mixParameter = parameters.getRawParameterValue ("mix");
    rateModeParameter = parameters.getRawParameterValue ("rate_mode");
    divisionParameter = parameters.getRawParameterValue ("division");
    modeParameter = parameters.getRawParameterValue ("mode");
    bypassParameter = parameters.getRawParameterValue ("bypass");
}

bool ChorusMasterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == output
        && (input == juce::AudioChannelSet::mono()
            || input == juce::AudioChannelSet::stereo());
}

void ChorusMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (1.0, newSampleRate);
    const auto lineSize = static_cast<std::size_t> (
        std::ceil (sampleRate * maximumDelayMilliseconds / 1000.0)) + 4;
    for (auto& line : delayLines)
        line.assign (lineSize, 0.0f);
    writeIndex = 0;
    lfoPhase = 0.0;

    for (auto* smoother : { &rate, &depth, &delay, &width, &feedback, &mix, &active })
        smoother->reset (sampleRate, 0.02);
    rate.setCurrentAndTargetValue (rateParameter->load());
    depth.setCurrentAndTargetValue (depthParameter->load());
    delay.setCurrentAndTargetValue (delayParameter->load());
    width.setCurrentAndTargetValue (widthParameter->load());
    feedback.setCurrentAndTargetValue (feedbackParameter->load());
    mix.setCurrentAndTargetValue (mixParameter->load());
    active.setCurrentAndTargetValue (bypassParameter->load() >= 0.5f ? 0.0f : 1.0f);
}

void ChorusMasterProcessor::releaseResources()
{
    for (auto& line : delayLines)
        line.clear();
}

float ChorusMasterProcessor::readDelay (int channel, double delaySamples) const noexcept
{
    const auto& line = delayLines[static_cast<std::size_t> (channel)];
    if (line.empty())
        return 0.0f;

    auto position = static_cast<double> (writeIndex) - delaySamples;
    while (position < 0.0)
        position += static_cast<double> (line.size());
    const auto index0 = static_cast<std::size_t> (position) % line.size();
    const auto index1 = (index0 + 1) % line.size();
    const auto fraction = static_cast<float> (position - std::floor (position));
    return line[index0] + (line[index1] - line[index0]) * fraction;
}

void ChorusMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto rateMode = static_cast<int> (rateModeParameter->load (std::memory_order_relaxed));
    const auto division = juce::jlimit (0, static_cast<int> (divisionBeats.size()) - 1,
        static_cast<int> (divisionParameter->load (std::memory_order_relaxed)));
    const auto mode = juce::jlimit (0, 2,
        static_cast<int> (modeParameter->load (std::memory_order_relaxed)));

    float targetRate = rateParameter->load (std::memory_order_relaxed);
    if (rateMode != 0)
    {
        double bpm = 120.0;
        if (auto* hostPlayHead = getPlayHead())
            if (const auto position = hostPlayHead->getPosition())
                if (const auto tempo = position->getBpm())
                    bpm = *tempo;
        targetRate = static_cast<float> (bpm / (60.0 * divisionBeats[static_cast<std::size_t> (division)]));
    }

    rate.setTargetValue (targetRate);
    depth.setTargetValue (depthParameter->load (std::memory_order_relaxed));
    delay.setTargetValue (delayParameter->load (std::memory_order_relaxed));
    width.setTargetValue (widthParameter->load (std::memory_order_relaxed));
    feedback.setTargetValue (feedbackParameter->load (std::memory_order_relaxed));
    mix.setTargetValue (mixParameter->load (std::memory_order_relaxed));
    active.setTargetValue (bypassParameter->load (std::memory_order_relaxed) >= 0.5f
                               ? 0.0f : 1.0f);

    const int channels = std::min (2, buffer.getNumChannels());
    const int sampleCount = buffer.getNumSamples();
    const auto lineSize = delayLines[0].size();
    if (lineSize == 0)
        return;

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto currentRate = juce::jlimit (0.01f, 20.0f, rate.getNextValue());
        const auto baseDelay = delay.getNextValue();
        const auto modulationDepth = depth.getNextValue()
            * std::max (0.0f, std::min (baseDelay - 1.5f,
                                       maximumDelayMilliseconds - 1.5f - baseDelay));
        const auto stereoWidth = width.getNextValue();
        const auto feedbackAmount = feedback.getNextValue();
        const auto wetMix = mix.getNextValue();
        const auto enabled = active.getNextValue();
        const auto dryGain = std::cos (wetMix * (pi * 0.5f) * enabled);
        const auto wetGain = std::sin (wetMix * (pi * 0.5f)) * enabled;
        const int voiceCount = mode == 1 ? 4 : mode == 2 ? 1 : 2;
        std::array<float, 2> input {};
        std::array<float, 2> wet {};

        for (int channel = 0; channel < channels; ++channel)
        {
            input[static_cast<std::size_t> (channel)] = buffer.getSample (channel, sample);
            const auto channelPhase = static_cast<float> (lfoPhase)
                + (channel == 1 ? stereoWidth * pi * 0.375f : 0.0f);
            float voiceSum = 0.0f;
            for (int voice = 0; voice < voiceCount; ++voice)
            {
                const auto voicePhase = channelPhase
                    + 2.0f * pi * static_cast<float> (voice) / static_cast<float> (voiceCount);
                const auto delayMilliseconds = baseDelay + modulationDepth * std::sin (voicePhase);
                voiceSum += readDelay (channel,
                    static_cast<double> (delayMilliseconds) * sampleRate / 1000.0);
            }
            wet[static_cast<std::size_t> (channel)] =
                voiceSum / static_cast<float> (voiceCount);
        }

        for (int channel = 0; channel < channels; ++channel)
        {
            const auto index = static_cast<std::size_t> (channel);
            const float outSample = input[index] * dryGain + wet[index] * wetGain;
            buffer.setSample (channel, sample, outSample);
            delayLines[index][writeIndex] = input[index] + wet[index] * feedbackAmount;
        }

        if (++writeIndex >= lineSize)
            writeIndex = 0;
        lfoPhase += currentRate / sampleRate;
        if (lfoPhase >= 1.0)
            lfoPhase -= std::floor (lfoPhase);
    }
    for (int ch = 0; ch < 2; ++ch)
    {
        float peak = 0.0f;
        if (ch < channels)
        {
            const float* data = buffer.getReadPointer (ch);
            for (int i = 0; i < sampleCount; ++i)
                peak = std::max (peak, std::abs (data[i]));
        }
        outputPeaks[static_cast<std::size_t> (ch)].store (
            std::max (peak, outputPeaks[static_cast<std::size_t> (ch)].load (std::memory_order_relaxed) * 0.88f),
            std::memory_order_relaxed);
    }
    displayPhase.store (static_cast<float> (lfoPhase), std::memory_order_relaxed);
}

void ChorusMasterProcessor::setParameterValue (const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter (id))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

void ChorusMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void ChorusMasterProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ChorusMasterProcessor::createEditor()
{
    return new ChorusMasterEditor (*this);
}
