#include "NativeEffectProcessors.h"
#include "ChainMasterEditor.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
constexpr float triggerOnThreshold = 0.015f;   // ~ -36.5 dBFS
constexpr float triggerOffThreshold = 0.007f;  // ~ -43.0 dBFS
}

void ChainMasterProcessor::Biquad::setLowpass (double sampleRateHz, double cutoffHz, double q) noexcept
{
    const double sr = std::max (sampleRateHz, 1000.0);
    const double fc = std::clamp (cutoffHz, 15.0, sr * 0.45);
    const double w0 = juce::MathConstants<double>::twoPi * fc / sr;
    const double cosW = std::cos (w0);
    const double alpha = std::sin (w0) / (2.0 * std::max (q, 0.1));
    const double a0 = 1.0 + alpha;
    b0 = static_cast<float> (((1.0 - cosW) * 0.5) / a0);
    b1 = static_cast<float> ((1.0 - cosW) / a0);
    b2 = b0;
    a1 = static_cast<float> ((-2.0 * cosW) / a0);
    a2 = static_cast<float> ((1.0 - alpha) / a0);
}

void ChainMasterProcessor::Biquad::setHighpass (double sampleRateHz, double cutoffHz, double q) noexcept
{
    const double sr = std::max (sampleRateHz, 1000.0);
    const double fc = std::clamp (cutoffHz, 15.0, sr * 0.45);
    const double w0 = juce::MathConstants<double>::twoPi * fc / sr;
    const double cosW = std::cos (w0);
    const double alpha = std::sin (w0) / (2.0 * std::max (q, 0.1));
    const double a0 = 1.0 + alpha;
    b0 = static_cast<float> (((1.0 + cosW) * 0.5) / a0);
    b1 = static_cast<float> (-(1.0 + cosW) / a0);
    b2 = b0;
    a1 = static_cast<float> ((-2.0 * cosW) / a0);
    a2 = static_cast<float> ((1.0 - alpha) / a0);
}

void ChainMasterProcessor::LinkwitzRiley4Channel::setCutoff (double sampleRateHz, double cutoffHz) noexcept
{
    constexpr double butterworthQ = 0.7071067811865476;
    lp1.setLowpass (sampleRateHz, cutoffHz, butterworthQ);
    lp2.setLowpass (sampleRateHz, cutoffHz, butterworthQ);
    hp1.setHighpass (sampleRateHz, cutoffHz, butterworthQ);
    hp2.setHighpass (sampleRateHz, cutoffHz, butterworthQ);
}

juce::AudioProcessorValueTreeState::ParameterLayout
ChainMasterProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "attack", 1 }, "Attack",
        juce::NormalisableRange<float> (0.5f, 150.0f, 0.1f, 0.40f), 2.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "sustain", 1 }, "Sustain",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 0.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "decay", 1 }, "Decay",
        juce::NormalisableRange<float> (5.0f, 800.0f, 0.5f, 0.45f), 160.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "release", 1 }, "Release",
        juce::NormalisableRange<float> (5.0f, 1000.0f, 0.5f, 0.45f), 140.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 100.0f));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "band_enabled", 1 }, "Band Split", false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "low_freq", 1 }, "Low Freq",
        juce::NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.25f), 20.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "high_freq", 1 }, "High Freq",
        juce::NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.25f), 250.0f));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return layout;
}

ChainMasterProcessor::ChainMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "CHAIN_MASTER", createParameterLayout())
{
}

void ChainMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    stage = Stage::Idle;
    envGain = 1.0f;
    stageStartGain = 1.0f;
    stageSamples = 0;
    sidechainEnvelope = 0.0f;
    gateActive = false;
    lastSyncBeat = -1;
    cachedRate = 0.0;
    for (auto& split : lowSplits)
        split.reset();
    for (auto& split : highSplits)
        split.reset();
    displayPhase.store (0.0f, std::memory_order_relaxed);
    displayGainReduction.store (0.0f, std::memory_order_relaxed);
}

void ChainMasterProcessor::updateCrossoverFilters (
    double sampleRateHz, float lowHz, float highHz) noexcept
{
    if (std::abs (sampleRateHz - cachedRate) < 0.5
        && std::abs (lowHz - cachedLowHz) < 0.25f
        && std::abs (highHz - cachedHighHz) < 0.25f)
        return;

    cachedRate = sampleRateHz;
    cachedLowHz = lowHz;
    cachedHighHz = highHz;
    for (auto& split : lowSplits)
        split.setCutoff (sampleRateHz, lowHz);
    for (auto& split : highSplits)
        split.setCutoff (sampleRateHz, highHz);
}

float ChainMasterProcessor::envelopeValueAt (float normalizedTime) const noexcept
{
    const auto load = [this] (const char* id, float fallback)
    {
        auto* raw = parameters.getRawParameterValue (id);
        return raw != nullptr ? raw->load (std::memory_order_relaxed) : fallback;
    };
    const float attackMs = std::max (0.5f, load ("attack", 2.0f));
    const float decayMs = std::max (5.0f, load ("decay", 160.0f));
    const float sustain = std::clamp (load ("sustain", 0.0f) * 0.01f, 0.0f, 1.0f);
    const float releaseMs = std::max (5.0f, load ("release", 140.0f));
    const float holdMs = 35.0f;
    const float totalMs = std::max (1.0f, attackMs + decayMs + holdMs + releaseMs);
    const float tMs = std::clamp (normalizedTime, 0.0f, 1.0f) * totalMs;

    if (tMs < attackMs)
    {
        const float u = tMs / attackMs;
        return 1.0f - u;
    }
    if (tMs < attackMs + decayMs)
    {
        const float u = (tMs - attackMs) / decayMs;
        return sustain * (u * (2.0f - u));
    }
    if (tMs < attackMs + decayMs + holdMs)
        return sustain;

    const float u = std::clamp ((tMs - attackMs - decayMs - holdMs) / releaseMs, 0.0f, 1.0f);
    const float smooth = u * (2.0f - u);
    return sustain + (1.0f - sustain) * smooth;
}

void ChainMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    auto input = getBusBuffer (buffer, true, 0);
    auto output = getBusBuffer (buffer, false, 0);
    auto sidechain = getBusBuffer (buffer, true, 1);
    if (input.getNumChannels() == 0 || output.getNumChannels() == 0)
        return;

    const auto load = [this] (const char* id, float fallback)
    {
        auto* raw = parameters.getRawParameterValue (id);
        return raw != nullptr ? raw->load (std::memory_order_relaxed) : fallback;
    };

    const float attackMs = std::max (0.5f, load ("attack", 2.0f));
    const float sustainLevel = std::clamp (load ("sustain", 0.0f) * 0.01f, 0.0f, 1.0f);
    const float decayMs = std::max (5.0f, load ("decay", 160.0f));
    const float releaseMs = std::max (5.0f, load ("release", 140.0f));
    const float mix = std::clamp (load ("mix", 100.0f) * 0.01f, 0.0f, 1.0f);
    const bool bandEnabled = load ("band_enabled", 0.0f) >= 0.5f;
    const float rawLowHz = std::clamp (load ("low_freq", 20.0f), 20.0f, 19500.0f);
    const float rawHighHz = std::clamp (load ("high_freq", 250.0f), rawLowHz * 1.05f, 20000.0f);
    const bool bypass = load ("bypass", 0.0f) >= 0.5f;

    if (bandEnabled)
        updateCrossoverFilters (sampleRate, rawLowHz, rawHighHz);

    const int attackTotal = std::max (1, static_cast<int> (std::lround (attackMs * 0.001 * sampleRate)));
    const int decayTotal = std::max (1, static_cast<int> (std::lround (decayMs * 0.001 * sampleRate)));
    const int releaseTotal = std::max (1, static_cast<int> (std::lround (releaseMs * 0.001 * sampleRate)));

    const float sideDecayCoeff = std::exp (-1.0f / std::max (1.0f, static_cast<float> (sampleRate) * 0.012f));
    const int sourceTrack = sidechainSourceTrackId.load (std::memory_order_relaxed);

    double bpm = 120.0;
    bool transportPlaying = false;
    juce::Optional<double> ppqStart;
    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            if (auto v = pos->getBpm(); v.hasValue() && *v > 0.0)
                bpm = *v;
            ppqStart = pos->getPpqPosition();
            transportPlaying = pos->getIsPlaying();
        }
    }
    const double beatsPerSample = bpm / (60.0 * sampleRate);

    const int samples = input.getNumSamples();
    const float* inL = input.getReadPointer (0);
    const float* inR = input.getNumChannels() > 1 ? input.getReadPointer (1) : inL;
    const float* scL = sidechain.getNumChannels() > 0 ? sidechain.getReadPointer (0) : nullptr;
    const float* scR = sidechain.getNumChannels() > 1 ? sidechain.getReadPointer (1) : scL;
    float* outL = output.getWritePointer (0);
    float* outR = output.getNumChannels() > 1 ? output.getWritePointer (1) : outL;

    float blockInputPeak = 0.0f, blockOutputPeak = 0.0f, blockSidechainPeak = 0.0f;
    float blockMaxReduction = 0.0f;
    auto midiIt = midi.begin();
    const auto midiEnd = midi.end();

    const bool useLowSplit = bandEnabled && rawLowHz > 24.0f;
    const bool useHighSplit = bandEnabled && rawHighHz < 19200.0f;

    for (int i = 0; i < samples; ++i)
    {
        const float dryL = inL[i];
        const float dryR = inR[i];
        const float sideSample = scL != nullptr
            ? std::max (std::abs (scL[i]), std::abs (scR[i])) : 0.0f;

        if (sideSample > sidechainEnvelope)
            sidechainEnvelope = sideSample;
        else
            sidechainEnvelope *= sideDecayCoeff;

        blockInputPeak = std::max (blockInputPeak, std::max (std::abs (dryL), std::abs (dryR)));
        blockSidechainPeak = std::max (blockSidechainPeak, sidechainEnvelope);

        bool midiTrigger = false;
        while (midiIt != midiEnd && (*midiIt).samplePosition <= i)
        {
            midiTrigger = midiTrigger || (*midiIt).getMessage().isNoteOn();
            ++midiIt;
        }

        const bool audioRising = sideSample >= triggerOnThreshold
            && (! gateActive || (sideSample > sidechainEnvelope * 1.8f && stage != Stage::Attack));
        if (sideSample >= triggerOnThreshold)
            gateActive = true;
        else if (sidechainEnvelope < triggerOffThreshold)
            gateActive = false;

        bool syncTrigger = false;
        if (sourceTrack == 0 && ! gateActive && transportPlaying && ppqStart.hasValue())
        {
            const auto beatIndex = static_cast<std::int64_t> (std::floor (*ppqStart + i * beatsPerSample));
            if (beatIndex != lastSyncBeat)
            {
                lastSyncBeat = beatIndex;
                syncTrigger = true;
            }
        }
        else if (! transportPlaying)
        {
            lastSyncBeat = -1;
        }

        if (audioRising || midiTrigger || syncTrigger)
        {
            stage = Stage::Attack;
            stageStartGain = envGain;
            stageSamples = 0;
        }

        switch (stage)
        {
            case Stage::Idle:
                envGain = 1.0f;
                break;

            case Stage::Attack:
            {
                ++stageSamples;
                const float t = std::clamp (static_cast<float> (stageSamples) / static_cast<float> (attackTotal), 0.0f, 1.0f);
                envGain = stageStartGain * (1.0f - t);
                if (stageSamples >= attackTotal)
                {
                    envGain = 0.0f;
                    stage = Stage::Decay;
                    stageStartGain = 0.0f;
                    stageSamples = 0;
                }
                break;
            }

            case Stage::Decay:
            {
                ++stageSamples;
                const float t = std::clamp (static_cast<float> (stageSamples) / static_cast<float> (decayTotal), 0.0f, 1.0f);
                const float curved = t * (2.0f - t);
                envGain = sustainLevel * curved;
                if (stageSamples >= decayTotal)
                {
                    envGain = sustainLevel;
                    stage = gateActive ? Stage::Sustain : Stage::Release;
                    stageStartGain = sustainLevel;
                    stageSamples = 0;
                }
                break;
            }

            case Stage::Sustain:
                envGain = sustainLevel;
                if (! gateActive)
                {
                    stage = Stage::Release;
                    stageStartGain = envGain;
                    stageSamples = 0;
                }
                break;

            case Stage::Release:
            {
                ++stageSamples;
                const float t = std::clamp (static_cast<float> (stageSamples) / static_cast<float> (releaseTotal), 0.0f, 1.0f);
                const float curved = t * (2.0f - t);
                envGain = stageStartGain + (1.0f - stageStartGain) * curved;
                if (stageSamples >= releaseTotal)
                {
                    envGain = 1.0f;
                    stage = Stage::Idle;
                    stageSamples = 0;
                }
                break;
            }
        }

        const float activeGain = bypass ? 1.0f : envGain;
        blockMaxReduction = std::max (blockMaxReduction, (1.0f - activeGain) * mix);

        float wetL = dryL, wetR = dryR;
        if (! bandEnabled || (! useLowSplit && ! useHighSplit))
        {
            wetL = dryL * activeGain;
            wetR = dryR * activeGain;
        }
        else
        {
            const std::array<float, 2> dryChannels { dryL, dryR };
            std::array<float, 2> wetChannels {};
            for (int ch = 0; ch < 2; ++ch)
            {
                float subLow = 0.0f, aboveLow = dryChannels[static_cast<std::size_t> (ch)];
                if (useLowSplit)
                    lowSplits[static_cast<std::size_t> (ch)].split (aboveLow, subLow, aboveLow);

                float midBand = aboveLow, topHigh = 0.0f;
                if (useHighSplit)
                    highSplits[static_cast<std::size_t> (ch)].split (aboveLow, midBand, topHigh);

                wetChannels[static_cast<std::size_t> (ch)] = subLow + midBand * activeGain + topHigh;
            }
            wetL = wetChannels[0];
            wetR = wetChannels[1];
        }

        outL[i] = dryL + (wetL - dryL) * mix;
        if (output.getNumChannels() > 1)
            outR[i] = dryR + (wetR - dryR) * mix;

        blockOutputPeak = std::max (blockOutputPeak,
            std::max (std::abs (outL[i]), std::abs (outR[i])));
    }

    float normalizedProgress = 0.0f;
    if (stage != Stage::Idle)
    {
        const float totalMs = std::max (1.0f, attackMs + decayMs + 35.0f + releaseMs);
        float elapsedMs = 0.0f;
        if (stage == Stage::Attack)
            elapsedMs = (static_cast<float> (stageSamples) / static_cast<float> (attackTotal)) * attackMs;
        else if (stage == Stage::Decay)
            elapsedMs = attackMs + (static_cast<float> (stageSamples) / static_cast<float> (decayTotal)) * decayMs;
        else if (stage == Stage::Sustain)
            elapsedMs = attackMs + decayMs + 17.5f;
        else if (stage == Stage::Release)
            elapsedMs = attackMs + decayMs + 35.0f
                      + (static_cast<float> (stageSamples) / static_cast<float> (releaseTotal)) * releaseMs;
        normalizedProgress = std::clamp (elapsedMs / totalMs, 0.0f, 1.0f);
    }

    displayPhase.store (normalizedProgress, std::memory_order_relaxed);
    displayGainReduction.store (blockMaxReduction, std::memory_order_relaxed);
    inputPeak.store (blockInputPeak, std::memory_order_relaxed);
    outputPeak.store (blockOutputPeak, std::memory_order_relaxed);
    sidechainPeak.store (blockSidechainPeak, std::memory_order_relaxed);
}

void ChainMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = parameters.copyState();
    auto xml = state.createXml();
    if (xml != nullptr)
    {
        xml->setAttribute ("sidechainTrackId", getSidechainSourceTrackId());
        copyXmlToBinary (*xml, destination);
    }
}

void ChainMasterProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
    {
        setSidechainSourceTrackId (xml->getIntAttribute ("sidechainTrackId", 0));
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
    }
}

juce::AudioProcessorEditor* ChainMasterProcessor::createEditor()
{
    return createChainMasterEditor (*this);
}
