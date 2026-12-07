#include "PanMasterProcessor.h"
#include "PanMasterEditor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace
{
constexpr double pi = 3.14159265358979323846;
constexpr std::array<double, 13> divisionBeats {
    4.0, 2.0, 3.0, 4.0 / 3.0, 1.0, 1.5, 2.0 / 3.0,
    0.5, 0.75, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125
};

juce::StringArray divisionNames()
{
    return { "1/1", "1/2", "1/2 dotted", "1/2 triplet", "1/4", "1/4 dotted",
             "1/4 triplet", "1/8", "1/8 dotted", "1/8 triplet", "1/16",
             "1/16 triplet", "1/32" };
}

void addFloatParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                        const juce::String& id, const juce::String& name,
                        float minimum, float maximum, float initial, const juce::String& unit = {})
{
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (id, 1), name,
        juce::NormalisableRange<float> (minimum, maximum, 0.01f, 0.35f),
        initial, juce::AudioParameterFloatAttributes().withLabel (unit)));
}

int selectedIndex (float value, int count)
{
    return std::clamp (static_cast<int> (std::round (value)), 0, count - 1);
}
}

PanMasterProcessor::PanMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PanMasterState", createParameterLayout())
{
    for (int step = 0; step < patternStepCount; ++step)
        stepParameters[static_cast<std::size_t> (step)] =
            parameters.getRawParameterValue ("step_" + juce::String (step + 1));
}

juce::AudioProcessorValueTreeState::ParameterLayout PanMasterProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("mode", 1), "Movement",
        juce::StringArray { "LFO", "Rhythm Step", "Rhythm Shape", "Random",
                            "Random Step", "Ping Pong" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("shape", 1), "LFO shape",
        juce::StringArray { "Sine", "Triangle", "Square", "Ramp Up", "Ramp Down" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("clock_mode", 1), "Clock",
        juce::StringArray { "Free", "Host" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("division", 1), "Rhythm",
        divisionNames(), 7));
    addFloatParameter (layout, "rate_hz", "Rate", 0.03f, 12.0f, 0.35f, "Hz");
    addFloatParameter (layout, "tempo_bpm", "Tempo", 40.0f, 300.0f, 120.0f, "BPM");
    addFloatParameter (layout, "offset_deg", "Offset", -105.0f, 105.0f, 0.0f, "deg");
    addFloatParameter (layout, "width_deg", "Width", 0.0f, 210.0f, 150.0f, "deg");
    addFloatParameter (layout, "smoothing_ms", "Smoothing", 0.0f, 500.0f, 35.0f, "ms");

    constexpr std::array<float, PanMasterProcessor::patternStepCount> initialSteps {
        -1.0f, -0.5f, 0.0f, 0.5f, 1.0f, 0.5f, 0.0f, -0.5f
    };
    for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
        addFloatParameter (layout, "step_" + juce::String (step + 1),
                           "Step " + juce::String (step + 1), -1.0f, 1.0f,
                           initialSteps[static_cast<std::size_t> (step)]);

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("dynamics_mode", 1), "Dynamics",
        juce::StringArray { "Off", "Envelope", "Gate" }, 1));
    addFloatParameter (layout, "threshold_db", "Threshold", -60.0f, 0.0f, -18.0f, "dB");
    addFloatParameter (layout, "attack_ms", "Attack", 0.1f, 1000.0f, 12.0f, "ms");
    addFloatParameter (layout, "release_ms", "Release", 10.0f, 5000.0f, 250.0f, "ms");
    addFloatParameter (layout, "rate_mod_octaves", "Rate modulation", -4.0f, 4.0f, 0.0f, "oct");
    addFloatParameter (layout, "width_mod_percent", "Width modulation", -100.0f, 100.0f, 0.0f, "%");
    addFloatParameter (layout, "offset_mod_deg", "Offset modulation", -105.0f, 105.0f, 0.0f, "deg");
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("filter_type", 1), "Detector filter",
        juce::StringArray { "Off", "High-pass", "Low-pass" }, 0));
    addFloatParameter (layout, "filter_cutoff_hz", "Detector cutoff",
                       100.0f, 15000.0f, 180.0f, "Hz");
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("trigger_divider", 1), "Trigger divider",
        juce::StringArray { "1", "2", "3", "4", "5", "6",
                            "7", "8", "9", "10", "11", "12" }, 0));
    return layout;
}

bool PanMasterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == output && (input == juce::AudioChannelSet::mono()
                               || input == juce::AudioChannelSet::stereo());
}

float PanMasterProcessor::getParameter (const char* id) const
{
    const auto* value = parameters.getRawParameterValue (id);
    return value != nullptr ? value->load (std::memory_order_relaxed) : 0.0f;
}

void PanMasterProcessor::setParameterValue (const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter (id))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

void PanMasterProcessor::resetParametersToDefaults()
{
    for (auto* parameter : juce::AudioProcessor::getParameters())
        if (parameter != nullptr)
            parameter->setValueNotifyingHost (parameter->getDefaultValue());
}

void PanMasterProcessor::triggerManual()
{
    manualTriggerRequested.store (true, std::memory_order_release);
}

void PanMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    phase = 0.0;
    smoothedPan = getParameter ("offset_deg");
    randomPan = 0.0f;
    envelope = 0.0f;
    detectorLowpass.fill (0.0f);
    randomState = 0x6d2b79f5u;
    triggerDividerCount = 0;
    pingPongRight = false;
    detectorWasAbove = false;
    manualTriggerRequested.store (false, std::memory_order_relaxed);
    currentPan.store (0.0f, std::memory_order_relaxed);
    currentPhase.store (0.0f, std::memory_order_relaxed);
    inputEnvelope.store (0.0f, std::memory_order_relaxed);
    triggerCount.store (0, std::memory_order_relaxed);
}

float PanMasterProcessor::nextRandomPosition()
{
    randomState ^= randomState << 13;
    randomState ^= randomState >> 17;
    randomState ^= randomState << 5;
    const auto normalized = static_cast<float> (randomState >> 8) / 16777215.0f;
    return normalized * 2.0f - 1.0f;
}

void PanMasterProcessor::registerTrigger()
{
    ++triggerDividerCount;
    const int divider = selectedIndex (getParameter ("trigger_divider"), 12) + 1;
    if (triggerDividerCount >= divider)
    {
        triggerDividerCount = 0;
        if (selectedIndex (getParameter ("mode"), 6) == 5)
        {
            pingPongRight = ! pingPongRight;
            randomPan = pingPongRight ? 1.0f : -1.0f;
        }
        else
            randomPan = nextRandomPosition();
    }
    triggerCount.fetch_add (1, std::memory_order_relaxed);
}

void PanMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = std::min (2, buffer.getNumChannels());
    const int samples = buffer.getNumSamples();
    if (channels == 0 || samples == 0)
        return;

    for (int channel = 2; channel < buffer.getNumChannels(); ++channel)
        buffer.clear (channel, 0, samples);

    const int mode = selectedIndex (getParameter ("mode"), 6);
    const int shape = selectedIndex (getParameter ("shape"), 5);
    const int clockMode = selectedIndex (getParameter ("clock_mode"), 2);
    const int division = selectedIndex (getParameter ("division"), 13);
    const int dynamicsMode = selectedIndex (getParameter ("dynamics_mode"), 3);
    const int filterType = selectedIndex (getParameter ("filter_type"), 3);
    const int activeFilter = mode == 4 ? filterType : 0;
    const double beatLength = divisionBeats[static_cast<std::size_t> (division)];
    double bpm = getParameter ("tempo_bpm");
    juce::Optional<double> hostPpq;
    if (clockMode == 1)
        if (auto* activePlayHead = getPlayHead())
            if (const auto position = activePlayHead->getPosition())
            {
                if (const auto hostBpm = position->getBpm())
                    bpm = *hostBpm;
                hostPpq = position->getPpqPosition();
            }
    bpm = juce::jlimit (40.0, 300.0, bpm);

    const double rateHz = clockMode == 0
        ? static_cast<double> (getParameter ("rate_hz"))
        : bpm / (60.0 * beatLength);
    if (clockMode == 1 && hostPpq.hasValue())
    {
        phase = std::fmod (*hostPpq / beatLength, 1.0);
        if (phase < 0.0)
            phase += 1.0;
    }

    const float baseOffset = getParameter ("offset_deg");
    const float baseWidth = getParameter ("width_deg");
    const float smoothingMs = getParameter ("smoothing_ms");
    const float thresholdDb = getParameter ("threshold_db");
    const float threshold = std::pow (10.0f, thresholdDb / 20.0f);
    const float attackCoefficient = std::exp (
        -1.0f / (static_cast<float> (sampleRate) * std::max (0.0001f, getParameter ("attack_ms") * 0.001f)));
    const float releaseCoefficient = std::exp (
        -1.0f / (static_cast<float> (sampleRate) * std::max (0.0001f, getParameter ("release_ms") * 0.001f)));
    const float cutoff = juce::jlimit (20.0f, static_cast<float> (sampleRate * 0.45),
                                       getParameter ("filter_cutoff_hz"));
    const float filterCoefficient = std::exp (
        -2.0f * static_cast<float> (pi) * cutoff / static_cast<float> (sampleRate));
    const float smoothingCoefficient = smoothingMs <= 0.0f ? 0.0f
        : std::exp (-1.0f / (static_cast<float> (sampleRate) * smoothingMs * 0.001f));
    const float rateMod = getParameter ("rate_mod_octaves");
    const float widthMod = getParameter ("width_mod_percent") * 0.01f;
    const float offsetMod = getParameter ("offset_mod_deg");
    const bool manualTrigger = manualTriggerRequested.exchange (false, std::memory_order_acq_rel);
    bool manualTriggerConsumed = false;

    auto* left = buffer.getWritePointer (0);
    auto* right = channels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int sample = 0; sample < samples; ++sample)
    {
        const float inputLeft = left[sample];
        const float inputRight = right != nullptr ? right[sample] : inputLeft;
        float detectorLevel = 0.0f;
        for (int channel = 0; channel < 2; ++channel)
        {
            const float input = channel == 0 ? inputLeft : inputRight;
            detectorLowpass[static_cast<std::size_t> (channel)] =
                input + filterCoefficient
                    * (detectorLowpass[static_cast<std::size_t> (channel)] - input);
            const float filtered = activeFilter == 1
                ? input - detectorLowpass[static_cast<std::size_t> (channel)]
                : activeFilter == 2 ? detectorLowpass[static_cast<std::size_t> (channel)] : input;
            detectorLevel = std::max (detectorLevel, std::abs (filtered));
        }

        const float envelopeCoefficient = detectorLevel > envelope
            ? attackCoefficient : releaseCoefficient;
        envelope = detectorLevel + envelopeCoefficient * (envelope - detectorLevel);
        const bool aboveThreshold = envelope >= threshold;
        bool trigger = aboveThreshold && ! detectorWasAbove;
        detectorWasAbove = aboveThreshold;
        if (manualTrigger && ! manualTriggerConsumed && ! aboveThreshold)
        {
            trigger = true;
            manualTriggerConsumed = true;
        }
        if ((mode == 4 || mode == 5) && trigger)
            registerTrigger();

        float response = 0.0f;
        if (dynamicsMode == 2)
            response = aboveThreshold ? 1.0f : 0.0f;
        else if (dynamicsMode == 1)
        {
            response = juce::jlimit (0.0f, 1.0f,
                (envelope - threshold) / std::max (1.0e-5f, 1.0f - threshold));
        }

        const float effectiveWidth = juce::jlimit (0.0f, 210.0f,
            baseWidth * (1.0f + widthMod * response));
        const float effectiveOffset = juce::jlimit (-105.0f, 105.0f,
            baseOffset + offsetMod * response);
        const double currentPhaseValue = phase;
        float modulation = 0.0f;

        if (mode == 0)
        {
            switch (shape)
            {
                case 0: modulation = static_cast<float> (std::sin (2.0 * pi * currentPhaseValue)); break;
                case 1: modulation = 1.0f - 4.0f
                    * std::abs (static_cast<float> (currentPhaseValue) - 0.5f); break;
                case 2: modulation = currentPhaseValue < 0.5 ? -1.0f : 1.0f; break;
                case 3: modulation = static_cast<float> (2.0 * currentPhaseValue - 1.0); break;
                default: modulation = static_cast<float> (1.0 - 2.0 * currentPhaseValue); break;
            }
        }
        else if (mode == 1 || mode == 2)
        {
            const float stepPosition = static_cast<float> (
                currentPhaseValue * patternStepCount + 0.00001);
            const int firstStep = std::clamp (static_cast<int> (stepPosition), 0,
                                              patternStepCount - 1);
            const int secondStep = (firstStep + 1) % patternStepCount;
            const float firstValue = stepParameters[static_cast<std::size_t> (firstStep)]
                                         ->load (std::memory_order_relaxed);
            const float secondValue = stepParameters[static_cast<std::size_t> (secondStep)]
                                          ->load (std::memory_order_relaxed);
            const float fraction = stepPosition - static_cast<float> (firstStep);
            modulation = mode == 1 ? firstValue
                : firstValue + (secondValue - firstValue) * fraction;
        }
        else if (mode == 3)
            modulation = randomPan;
        else
            modulation = randomPan;

        const double modulatedRate = rateHz * std::exp2 (rateMod * response);
        const double samplePhaseIncrement = juce::jlimit (0.001, 24.0, modulatedRate) / sampleRate;
        phase += samplePhaseIncrement;
        if (phase >= 1.0)
        {
            phase -= std::floor (phase);
            if (mode == 3)
                randomPan = nextRandomPosition();
        }

        const float targetPan = juce::jlimit (-105.0f, 105.0f,
            effectiveOffset + modulation * effectiveWidth * 0.5f);
        smoothedPan = smoothingCoefficient <= 0.0f
            ? targetPan : targetPan + smoothingCoefficient * (smoothedPan - targetPan);
        const float panProportion = (smoothedPan + 105.0f) / 210.0f;
        const float leftGain = std::cos (panProportion * static_cast<float> (pi * 0.5)) * 1.41421356f;
        const float rightGain = std::sin (panProportion * static_cast<float> (pi * 0.5)) * 1.41421356f;
        const float mid = (inputLeft + inputRight) * 0.5f;
        const float side = (inputLeft - inputRight) * 0.5f;
        left[sample] = (mid + side) * leftGain;
        if (right != nullptr)
            right[sample] = (mid - side) * rightGain;
    }

    currentPan.store (smoothedPan / 105.0f, std::memory_order_relaxed);
    currentPhase.store (static_cast<float> (phase), std::memory_order_relaxed);
    inputEnvelope.store (envelope, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* PanMasterProcessor::createEditor()
{
    return createPanMasterEditor (*this);
}

void PanMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void PanMasterProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
    {
        const auto restored = juce::ValueTree::fromXml (*xml);
        if (restored.isValid() && restored.getType() == parameters.state.getType())
            parameters.replaceState (restored);
    }
}
