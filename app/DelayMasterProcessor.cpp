#include "DelayMasterProcessor.h"
#include "DelayMasterEditor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace
{
constexpr float pi = 3.14159265358979323846f;
constexpr std::array<const char*, 13> divisions {
    "1/1", "1/2", "1/2 dotted", "1/2 triplet", "1/4", "1/4 dotted",
    "1/4 triplet", "1/8", "1/8 dotted", "1/8 triplet", "1/16", "1/16 triplet", "1/32"
};
constexpr std::array<double, divisions.size()> divisionBeats {
    4.0, 2.0, 3.0, 4.0 / 3.0, 1.0, 1.5, 2.0 / 3.0,
    0.5, 0.75, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125
};

int selectedIndex (float value, int count)
{
    return std::clamp (static_cast<int> (std::round (value)), 0, count - 1);
}

void addFloatParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                        const juce::String& id, const juce::String& name,
                        float minimum, float maximum, float initial,
                        juce::String label = {})
{
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (id, 1), name,
        juce::NormalisableRange<float> (minimum, maximum, 0.01f, 0.35f),
        initial, juce::AudioParameterFloatAttributes().withLabel (label)));
}

void addBoolParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                       const juce::String& id, const juce::String& name, bool initial = false)
{
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID (id, 1), name, initial));
}

juce::StringArray divisionNames()
{
    juce::StringArray result;
    for (const auto* name : divisions)
        result.add (name);
    return result;
}
}

DelayMasterProcessor::DelayMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "DelayMasterState", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout DelayMasterProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    addFloatParameter (layout, "delay_ms", "Left time", 1.0f, 3500.0f, 375.0f, "ms");
    addFloatParameter (layout, "delay_right_ms", "Right time", 1.0f, 3500.0f, 500.0f, "ms");
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("sync_mode", 1), "Time mode",
        juce::StringArray { "Host", "BPM", "Milliseconds" }, 0));
    addFloatParameter (layout, "tempo_bpm", "Tempo", 40.0f, 300.0f, 120.0f, "BPM");
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("division_left", 1), "Left grid", divisionNames(), 7));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("division_right", 1), "Right grid", divisionNames(), 10));
    addBoolParameter (layout, "dual", "Dual time");
    addBoolParameter (layout, "ping_pong", "Cross feedback");
    addFloatParameter (layout, "feedback", "Feedback", 0.0f, 200.0f, 38.0f, "%");
    addFloatParameter (layout, "mod_depth", "Modulation depth", 0.0f, 25.0f, 0.0f, "ms");
    addFloatParameter (layout, "mod_rate", "Modulation rate", 0.05f, 8.0f, 0.35f, "Hz");
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("mod_shape", 1), "LFO shape",
        juce::StringArray { "Sine", "Triangle", "Square" }, 1));
    addBoolParameter (layout, "hp_enabled", "High-pass enabled");
    addFloatParameter (layout, "hp_hz", "High-pass", 20.0f, 20000.0f, 80.0f, "Hz");
    addBoolParameter (layout, "lp_enabled", "Low-pass enabled");
    addFloatParameter (layout, "lp_hz", "Low-pass", 20.0f, 20000.0f, 16000.0f, "Hz");
    addBoolParameter (layout, "filter_link", "Link filters");
    addBoolParameter (layout, "lofi", "Lo-fi");
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("analog_mode", 1), "Analog color",
        juce::StringArray { "Clean", "Warm", "Tape", "Valve", "Dust" }, 0));
    addBoolParameter (layout, "invert_left", "Invert left");
    addBoolParameter (layout, "invert_right", "Invert right");
    addFloatParameter (layout, "mix", "Wet / dry", 0.0f, 100.0f, 35.0f, "%");
    addFloatParameter (layout, "output_db", "Output", -18.0f, 18.0f, 0.0f, "dB");
    return layout;
}

float DelayMasterProcessor::getParameter (const char* id) const
{
    const auto* value = parameters.getRawParameterValue (id);
    return value != nullptr ? value->load (std::memory_order_relaxed) : 0.0f;
}

void DelayMasterProcessor::setParameterValue (const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter (id))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

void DelayMasterProcessor::resetParametersToDefaults()
{
    for (auto* parameter : juce::AudioProcessor::getParameters())
        if (parameter != nullptr)
            parameter->setValueNotifyingHost (parameter->getDefaultValue());
}

void DelayMasterProcessor::applyTap (double intervalMilliseconds)
{
    if (! std::isfinite (intervalMilliseconds) || intervalMilliseconds < 200.0
        || intervalMilliseconds > 2000.0)
        return;

    const auto mode = selectedIndex (getParameter ("sync_mode"), 3);
    if (mode == 2)
    {
        setParameterValue ("delay_ms", static_cast<float> (intervalMilliseconds));
        setParameterValue ("delay_right_ms", static_cast<float> (intervalMilliseconds));
        return;
    }

    const auto bpm = juce::jlimit (40.0, 300.0, 60000.0 / intervalMilliseconds);
    setParameterValue ("tempo_bpm", static_cast<float> (bpm));
    if (mode == 0)
    {
        const auto hostTempo = std::max (getTempoForBlock(), 1.0);
        const auto targetBeats = intervalMilliseconds * hostTempo / 60000.0;
        const auto closest = std::min_element (divisionBeats.begin(), divisionBeats.end(),
            [targetBeats] (double first, double second)
            {
                return std::abs (first - targetBeats) < std::abs (second - targetBeats);
            });
        setParameterValue ("division_left",
                           static_cast<float> (std::distance (divisionBeats.begin(), closest)));
    }
}

double DelayMasterProcessor::getTempoForBlock() const
{
    if (getParameter ("sync_mode") != 0.0f)
        return getParameter ("tempo_bpm");

    if (auto* currentPlayHead = getPlayHead())
        if (const auto position = currentPlayHead->getPosition())
            if (const auto bpm = position->getBpm())
                return juce::jlimit (40.0, 300.0, *bpm);

    return getParameter ("tempo_bpm");
}

double DelayMasterProcessor::getTailLengthSeconds() const
{
    double delaySeconds = 0.0;
    if (getParameter ("sync_mode") == 2.0f)
    {
        delaySeconds = std::max (getParameter ("delay_ms"), getParameter ("delay_right_ms")) / 1000.0;
    }
    else
    {
        const auto bpm = std::max (getTempoForBlock(), 1.0);
        const auto left = selectedIndex (getParameter ("division_left"),
                                         static_cast<int> (divisionBeats.size()));
        const auto right = selectedIndex (getParameter ("division_right"),
                                          static_cast<int> (divisionBeats.size()));
        delaySeconds = 60.0 / bpm
                     * std::max (divisionBeats[static_cast<std::size_t> (left)],
                                 divisionBeats[static_cast<std::size_t> (right)]);
    }

    const auto feedback = juce::jlimit (0.0f, 2.0f, getParameter ("feedback") / 100.0f);
    if (feedback <= 0.0f)
        return delaySeconds;
    if (feedback >= 1.0f)
        return 60.0;

    const auto repeats = std::ceil (std::log (0.001) / std::log (feedback));
    return std::min (60.0, delaySeconds * repeats);
}

void DelayMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    const auto capacity = static_cast<std::size_t> (std::ceil (sampleRate * 4.0)) + 2;
    for (auto& line : delayLines)
        line.assign (capacity, 0.0f);
    writeIndex = 0;
    modulationPhase = 0.0;
    lofiPhase = 0.0;
    silentInputSamples = 0;
    lowPassState.fill (0.0f);
    highPassInput.fill (0.0f);
    highPassState.fill (0.0f);
    lofiHeld.fill (0.0f);
    const auto delay = static_cast<double> (getParameter ("delay_ms")) * sampleRate / 1000.0;
    currentDelaySamples.fill (std::max (delay, 1.0));
}

void DelayMasterProcessor::releaseResources()
{
    for (auto& line : delayLines)
        line.clear();
}

void DelayMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto channels = std::min (2, buffer.getNumChannels());
    if (channels == 0 || delayLines[0].empty())
        return;
    for (int channel = 2; channel < buffer.getNumChannels(); ++channel)
        buffer.clear (channel, 0, buffer.getNumSamples());

    const auto syncMode = selectedIndex (getParameter ("sync_mode"), 3);
    const auto bpm = getTempoForBlock();
    const auto leftDivision = selectedIndex (getParameter ("division_left"),
                                              static_cast<int> (divisionBeats.size()));
    const auto rightDivision = selectedIndex (getParameter ("division_right"),
                                               static_cast<int> (divisionBeats.size()));
    auto leftDelayMs = static_cast<double> (getParameter ("delay_ms"));
    auto rightDelayMs = static_cast<double> (getParameter ("delay_right_ms"));
    if (syncMode != 2)
    {
        const auto beatMilliseconds = 60000.0 / std::max (bpm, 1.0);
        leftDelayMs = beatMilliseconds * divisionBeats[static_cast<std::size_t> (leftDivision)];
        rightDelayMs = beatMilliseconds * divisionBeats[static_cast<std::size_t> (rightDivision)];
    }
    if (getParameter ("dual") < 0.5f || getParameter ("ping_pong") >= 0.5f)
        rightDelayMs = leftDelayMs;

    const std::array<double, 2> targetDelaySamples {
        juce::jlimit (1.0, sampleRate * 3.8, leftDelayMs * sampleRate / 1000.0),
        juce::jlimit (1.0, sampleRate * 3.8, rightDelayMs * sampleRate / 1000.0)
    };
    const auto feedback = juce::jlimit (0.0f, 2.0f, getParameter ("feedback") / 100.0f);
    const auto depthSamples = getParameter ("mod_depth") * static_cast<float> (sampleRate / 1000.0);
    const auto rate = getParameter ("mod_rate");
    const auto modShape = selectedIndex (getParameter ("mod_shape"), 3);
    const auto pingPong = getParameter ("ping_pong") >= 0.5f;
    const auto invertLeft = getParameter ("invert_left") >= 0.5f ? -1.0f : 1.0f;
    const auto invertRight = getParameter ("invert_right") >= 0.5f ? -1.0f : 1.0f;
    const auto highPassEnabled = getParameter ("hp_enabled") >= 0.5f;
    const auto lowPassEnabled = getParameter ("lp_enabled") >= 0.5f;
    const auto hpCutoff = juce::jlimit (20.0, sampleRate * 0.49,
                                         static_cast<double> (getParameter ("hp_hz")));
    const auto lpCutoff = juce::jlimit (20.0, sampleRate * 0.49,
                                         static_cast<double> (getParameter ("lp_hz")));
    const auto hpCoefficient = static_cast<float> (std::exp (-2.0 * juce::MathConstants<double>::pi
                                                              * hpCutoff / sampleRate));
    const auto lpCoefficient = static_cast<float> (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                                                   * lpCutoff / sampleRate));
    const auto loFiEnabled = getParameter ("lofi") >= 0.5f;
    const auto analogMode = selectedIndex (getParameter ("analog_mode"), 5);
    const auto mix = getParameter ("mix") / 100.0f;
    const auto outputGain = juce::Decibels::decibelsToGain (getParameter ("output_db"));
    const auto smoothing = 1.0 - std::exp (-1.0 / (0.02 * sampleRate));
    const auto lofiStep = sampleRate / 12000.0;
    const auto feedbackReleaseSamples = static_cast<std::uint64_t> (sampleRate * 0.25);
    std::array<float, 2> peaks {};

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto phase = static_cast<float> (modulationPhase);
        const auto triangle = 1.0f - 4.0f * std::abs (phase - std::floor (phase + 0.5f));
        const auto modulation = modShape == 0 ? std::sin (2.0f * pi * phase)
                             : modShape == 1 ? triangle
                                             : (phase < 0.5f ? 1.0f : -1.0f);
        modulationPhase += static_cast<double> (rate) / sampleRate;
        modulationPhase -= std::floor (modulationPhase);

        std::array<float, 2> dry {};
        std::array<float, 2> delayed {};
        for (int channel = 0; channel < 2; ++channel)
        {
            dry[static_cast<std::size_t> (channel)] =
                channel < channels ? buffer.getSample (channel, sample) : 0.0f;
            const auto modulationOffset = static_cast<double> (depthSamples * modulation)
                                         * (channel == 0 ? 1.0 : -1.0);
            currentDelaySamples[static_cast<std::size_t> (channel)] +=
                (targetDelaySamples[static_cast<std::size_t> (channel)]
                 - currentDelaySamples[static_cast<std::size_t> (channel)]) * smoothing;
            const auto delaySamples = juce::jlimit (
                1.0, static_cast<double> (delayLines[static_cast<std::size_t> (channel)].size() - 2),
                currentDelaySamples[static_cast<std::size_t> (channel)] + modulationOffset);
            const auto size = static_cast<double> (delayLines[static_cast<std::size_t> (channel)].size());
            auto readPosition = static_cast<double> (writeIndex) - delaySamples;
            if (readPosition < 0.0)
                readPosition += size;
            const auto index0 = static_cast<std::size_t> (readPosition);
            const auto index1 = (index0 + 1) % delayLines[static_cast<std::size_t> (channel)].size();
            const auto fraction = static_cast<float> (readPosition - static_cast<double> (index0));
            const auto& line = delayLines[static_cast<std::size_t> (channel)];
            delayed[static_cast<std::size_t> (channel)] =
                line[index0] + (line[index1] - line[index0]) * fraction;
        }

        if (std::max (std::abs (dry[0]), std::abs (dry[1])) > 0.0001f)
            silentInputSamples = 0;
        else if (silentInputSamples < feedbackReleaseSamples)
            ++silentInputSamples;
        const auto feedbackForSample = feedback > 1.0f
                                    && silentInputSamples >= feedbackReleaseSamples
            ? 0.65f : feedback;

        if (loFiEnabled)
        {
            lofiPhase += 1.0;
            if (lofiPhase >= lofiStep)
            {
                lofiPhase = std::fmod (lofiPhase, lofiStep);
                for (int channel = 0; channel < 2; ++channel)
                {
                    const auto value = delayed[static_cast<std::size_t> (channel)];
                    lofiHeld[static_cast<std::size_t> (channel)] =
                        std::round (value * 511.0f) / 511.0f;
                }
            }
            delayed = lofiHeld;
        }
        else
        {
            lofiPhase = 0.0;
        }

        const auto drive = 1.0f + static_cast<float> (analogMode) * 0.55f;
        if (analogMode > 0)
        {
            const auto normalization = std::tanh (drive);
            for (auto& value : delayed)
                value = std::tanh (value * drive) / normalization;
        }

        std::array<float, 2> feedbackSignal {
            pingPong ? delayed[1] : delayed[0],
            pingPong ? delayed[0] : delayed[1]
        };
        for (int channel = 0; channel < 2; ++channel)
        {
            auto& filtered = feedbackSignal[static_cast<std::size_t> (channel)];
            if (highPassEnabled)
            {
                const auto output = hpCoefficient
                    * (highPassState[static_cast<std::size_t> (channel)] + filtered
                       - highPassInput[static_cast<std::size_t> (channel)]);
                highPassInput[static_cast<std::size_t> (channel)] = filtered;
                highPassState[static_cast<std::size_t> (channel)] = output;
                filtered = output;
            }
            if (lowPassEnabled)
            {
                auto& state = lowPassState[static_cast<std::size_t> (channel)];
                state += lpCoefficient * (filtered - state);
                filtered = state;
            }
        }

        const auto feedbackSignLeft = feedbackSignal[0] * invertLeft;
        const auto feedbackSignRight = feedbackSignal[1] * invertRight;
        auto writeLeft = dry[0] + feedbackSignLeft * feedbackForSample;
        auto writeRight = dry[1] + feedbackSignRight * feedbackForSample;
        if (feedbackForSample > 1.0f)
        {
            writeLeft = std::tanh (writeLeft * 1.5f) / std::tanh (1.5f);
            writeRight = std::tanh (writeRight * 1.5f) / std::tanh (1.5f);
        }
        delayLines[0][writeIndex] = writeLeft;
        delayLines[1][writeIndex] = writeRight;

        for (int channel = 0; channel < channels; ++channel)
        {
            const auto sign = channel == 0 ? invertLeft : invertRight;
            const auto output = (dry[static_cast<std::size_t> (channel)] * (1.0f - mix)
                               + delayed[static_cast<std::size_t> (channel)] * sign * mix) * outputGain;
            buffer.setSample (channel, sample, output);
            peaks[static_cast<std::size_t> (channel)] =
                std::max (peaks[static_cast<std::size_t> (channel)], std::abs (output));
        }
        writeIndex = (writeIndex + 1) % delayLines[0].size();
    }

    for (std::size_t channel = 0; channel < peaks.size(); ++channel)
        outputPeaks[channel].store (peaks[channel], std::memory_order_relaxed);
}

juce::AudioProcessorEditor* DelayMasterProcessor::createEditor()
{
    return createDelayMasterEditor (*this).release();
}

void DelayMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void DelayMasterProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
    {
        const auto restored = juce::ValueTree::fromXml (*xml);
        if (restored.isValid() && restored.getType() == parameters.state.getType())
            parameters.replaceState (restored);
    }
}
