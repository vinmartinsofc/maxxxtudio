#include "NativeEffectProcessors.h"
#include "ChainMasterEditor.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
constexpr std::array<double, 17> divisionBeats {
    0.125, 1.0 / 6.0, 0.25, 0.375,
    1.0 / 3.0, 0.5, 0.75,
    2.0 / 3.0, 1.0, 1.5,
    4.0 / 3.0, 2.0, 3.0,
    4.0, 8.0, 16.0, 32.0
};

const juce::StringArray& divisionChoices()
{
    static const juce::StringArray choices {
        "1/32", "1/16T", "1/16", "1/16D",
        "1/8T", "1/8", "1/8D",
        "1/4T", "1/4", "1/4D",
        "1/2T", "1/2", "1/2D",
        "1 Bar", "2 Bars", "4 Bars", "8 Bars"
    };
    return choices;
}

const juce::StringArray& lfoModeChoices()
{
    static const juce::StringArray choices { "Sync", "Hertz" };
    return choices;
}

const juce::StringArray& triggerModeChoices()
{
    static const juce::StringArray choices { "Sync", "MIDI", "Audio" };
    return choices;
}

const juce::StringArray& audioAlgoChoices()
{
    static const juce::StringArray choices { "Drums", "General", "Complex" };
    return choices;
}

std::vector<ChainMasterProcessor::ShapeNode> makeDefaultShape()
{
    return {
        { 0.0f, 0.06f, 0.0f, ChainMasterProcessor::PointWeight::Hard },
        { 0.06f, 0.06f, 0.35f, ChainMasterProcessor::PointWeight::Soft },
        { 0.36f, 1.0f, 0.0f, ChainMasterProcessor::PointWeight::Soft },
        { 1.0f, 1.0f, 0.0f, ChainMasterProcessor::PointWeight::Soft }
    };
}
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
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "lfo_mode", 1 }, "LFO Mode", lfoModeChoices(), 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "division", 1 }, "Sync", divisionChoices(), 8));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "free_rate_hz", 1 }, "Rate",
        juce::NormalisableRange<float> (0.05f, 50.0f, 0.01f, 0.35f), 2.0f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "trigger_mode", 1 }, "Trigger", triggerModeChoices(), 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "looping", 1 }, "Loop", true));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "end_marker", 1 }, "End Marker",
        juce::NormalisableRange<float> (0.05f, 1.0f, 0.001f), 1.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "smooth", 1 }, "Smooth",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 12.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "trim_db", 1 }, "Trim",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 100.0f));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "show_sidechain", 1 }, "Show Sidechain", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "sc_listen", 1 }, "Listen SC", false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "audio_thresh_db", 1 }, "Trigger Threshold",
        juce::NormalisableRange<float> (-60.0f, 0.0f, 0.5f), -24.0f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "audio_algo", 1 }, "Trigger Algorithm", audioAlgoChoices(), 1));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "audio_detail", 1 }, "Trigger Detail",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 50.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "audio_shift_ms", 1 }, "Trigger Shift",
        juce::NormalisableRange<float> (-4.0f, 4.0f, 0.05f), 0.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "audio_low_hz", 1 }, "Trigger Low Hz",
        juce::NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.25f), 20.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "audio_high_hz", 1 }, "Trigger High Hz",
        juce::NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.25f), 20000.0f));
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
    setShape (makeDefaultShape());
    audioShapeNodes = shapeNodes;
    audioShapeNodeCount = shapeNodeCount;
}

void ChainMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    localPhase = 0.0f;
    triggeredPhase = 0.0f;
    triggerActive = false;
    oneShotFinished = false;
    triggerFlashDecayState = 0.0f;
    triggerFlash.store (0.0f, std::memory_order_relaxed);
    currentGain = 1.0f;
    sidechainEnvelope = 0.0f;
    triggerFastEnv = 0.0f;
    triggerSlowEnv = 0.0f;
    gateActive = false;
    triggerCooldownSamples = 0;
    lastWaveformBin = -1;
    binDryAccum = binWetAccum = 0.0f;
    binDryLAccum = binDryRAccum = 0.0f;
    binWetLAccum = binWetRAccum = 0.0f;
    binSideAccum = binTraceAccum = 0.0f;
    cachedRate = 0.0;
    cachedTrigRate = 0.0;
    for (auto& split : lowSplits)
        split.reset();
    for (auto& split : highSplits)
        split.reset();
    trigHpFilter.reset();
    trigLpFilter.reset();
    for (int i = 0; i < waveformBinCount; ++i)
    {
        const auto idx = static_cast<std::size_t> (i);
        dryWaveformBins[idx].store (0.0f, std::memory_order_relaxed);
        wetWaveformBins[idx].store (0.0f, std::memory_order_relaxed);
        dryLeftBins[idx].store (0.0f, std::memory_order_relaxed);
        dryRightBins[idx].store (0.0f, std::memory_order_relaxed);
        wetLeftBins[idx].store (0.0f, std::memory_order_relaxed);
        wetRightBins[idx].store (0.0f, std::memory_order_relaxed);
        sidechainWaveformBins[idx].store (0.0f, std::memory_order_relaxed);
        modulationTraceBins[idx].store (0.0f, std::memory_order_relaxed);
    }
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

void ChainMasterProcessor::updateTriggerFilters (
    double sampleRateHz, float lowHz, float highHz) noexcept
{
    if (std::abs (sampleRateHz - cachedTrigRate) < 0.5
        && std::abs (lowHz - cachedTrigLowHz) < 0.5f
        && std::abs (highHz - cachedTrigHighHz) < 0.5f)
        return;

    cachedTrigRate = sampleRateHz;
    cachedTrigLowHz = lowHz;
    cachedTrigHighHz = highHz;
    constexpr double q = 0.7071067811865476;
    trigHpFilter.setHighpass (sampleRateHz, lowHz, q);
    trigLpFilter.setLowpass (sampleRateHz, highHz, q);
}

float ChainMasterProcessor::evaluateShape (
    const ShapeNode* nodes, int count, float normalizedTime) noexcept
{
    if (nodes == nullptr || count < 2)
        return 1.0f;

    const float x = std::clamp (normalizedTime, 0.0f, 1.0f);
    int segment = 0;
    while (segment + 1 < count - 1 && x > nodes[segment + 1].x)
        ++segment;

    const auto& first = nodes[segment];
    const auto& second = nodes[segment + 1];
    const float width = std::max (second.x - first.x, 1.0e-6f);
    const float u = std::clamp ((x - first.x) / width, 0.0f, 1.0f);

    float eased = u;
    if (std::abs (first.tension) >= 1.0e-4f)
    {
        const bool rising = second.y >= first.y;
        const float signedTension = rising ? first.tension : -first.tension;
        if (signedTension > 0.0f)
            eased = 1.0f - std::pow (1.0f - u, 1.0f + signedTension * 3.0f);
        else
            eased = std::pow (u, 1.0f - signedTension * 3.0f);
    }
    else
    {
        switch (first.weight)
        {
            case PointWeight::Soft:
                eased = u * u * (3.0f - 2.0f * u);
                break;
            case PointWeight::Medium:
            {
                const float smooth = u * u * (3.0f - 2.0f * u);
                eased = 0.65f * u + 0.35f * smooth;
                break;
            }
            case PointWeight::Hard:
                eased = u;
                break;
        }
    }

    return std::clamp (first.y + (second.y - first.y) * eased, 0.0f, 1.0f);
}

std::vector<ChainMasterProcessor::ShapeNode> ChainMasterProcessor::getShape() const
{
    const juce::SpinLock::ScopedLockType lock (shapeLock);
    return std::vector<ShapeNode> (
        shapeNodes.begin(), shapeNodes.begin() + std::clamp (shapeNodeCount, 0, maximumShapeNodes));
}

void ChainMasterProcessor::setShape (const std::vector<ShapeNode>& newNodes)
{
    std::vector<ShapeNode> cleaned;
    cleaned.reserve (static_cast<std::size_t> (maximumShapeNodes));
    for (auto node : newNodes)
    {
        if (! std::isfinite (node.x) || ! std::isfinite (node.y) || ! std::isfinite (node.tension))
            continue;
        node.x = std::clamp (node.x, 0.0f, 1.0f);
        node.y = std::clamp (node.y, 0.0f, 1.0f);
        node.tension = std::clamp (node.tension, -1.0f, 1.0f);
        if (cleaned.size() < static_cast<std::size_t> (maximumShapeNodes))
            cleaned.push_back (node);
    }

    std::sort (cleaned.begin(), cleaned.end(),
               [] (const ShapeNode& a, const ShapeNode& b) { return a.x < b.x; });
    cleaned.erase (std::unique (cleaned.begin(), cleaned.end(),
        [] (const ShapeNode& a, const ShapeNode& b) { return std::abs (a.x - b.x) < 0.0001f; }),
        cleaned.end());

    if (cleaned.empty() || cleaned.front().x > 0.0001f)
    {
        if (cleaned.size() >= static_cast<std::size_t> (maximumShapeNodes))
            cleaned.pop_back();
        cleaned.insert (cleaned.begin(), { 0.0f, cleaned.empty() ? 1.0f : cleaned.front().y, 0.0f, PointWeight::Soft });
    }
    else
    {
        cleaned.front().x = 0.0f;
    }

    if (cleaned.back().x < 0.9999f)
    {
        if (cleaned.size() >= static_cast<std::size_t> (maximumShapeNodes))
            cleaned.pop_back();
        cleaned.push_back ({ 1.0f, cleaned.back().y, 0.0f, PointWeight::Soft });
    }
    else
    {
        cleaned.back().x = 1.0f;
    }

    if (cleaned.size() > static_cast<std::size_t> (maximumShapeNodes))
        cleaned.resize (static_cast<std::size_t> (maximumShapeNodes));

    const juce::SpinLock::ScopedLockType lock (shapeLock);
    shapeNodeCount = static_cast<int> (cleaned.size());
    std::copy (cleaned.begin(), cleaned.end(), shapeNodes.begin());
}

void ChainMasterProcessor::resetShapeToDefault()
{
    setShape (makeDefaultShape());
}

float ChainMasterProcessor::envelopeValueAt (float normalizedTime) const noexcept
{
    const juce::SpinLock::ScopedLockType lock (shapeLock);
    return evaluateShape (shapeNodes.data(), shapeNodeCount, normalizedTime);
}

void ChainMasterProcessor::copyWaveformSnapshot (WaveformSnapshot& out) const noexcept
{
    for (std::size_t i = 0; i < static_cast<std::size_t> (waveformBinCount); ++i)
    {
        out.dry[i] = dryWaveformBins[i].load (std::memory_order_relaxed);
        out.wet[i] = wetWaveformBins[i].load (std::memory_order_relaxed);
        out.dryLeft[i] = dryLeftBins[i].load (std::memory_order_relaxed);
        out.dryRight[i] = dryRightBins[i].load (std::memory_order_relaxed);
        out.wetLeft[i] = wetLeftBins[i].load (std::memory_order_relaxed);
        out.wetRight[i] = wetRightBins[i].load (std::memory_order_relaxed);
        out.sidechain[i] = sidechainWaveformBins[i].load (std::memory_order_relaxed);
        out.modulationTrace[i] = modulationTraceBins[i].load (std::memory_order_relaxed);
    }
}

void ChainMasterProcessor::copyWaveformBins (
    std::array<float, waveformBinCount>& dryOut,
    std::array<float, waveformBinCount>& wetOut) const noexcept
{
    for (std::size_t i = 0; i < static_cast<std::size_t> (waveformBinCount); ++i)
    {
        dryOut[i] = dryWaveformBins[i].load (std::memory_order_relaxed);
        wetOut[i] = wetWaveformBins[i].load (std::memory_order_relaxed);
    }
}

void ChainMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    auto input = getBusBuffer (buffer, true, 0);
    auto output = getBusBuffer (buffer, false, 0);
    auto sidechain = getBusBuffer (buffer, true, 1);
    if (input.getNumChannels() == 0 || output.getNumChannels() == 0)
        return;

    if (shapeLock.tryEnter())
    {
        audioShapeNodes = shapeNodes;
        audioShapeNodeCount = shapeNodeCount;
        shapeLock.exit();
    }

    const auto load = [this] (const char* id, float fallback)
    {
        auto* raw = parameters.getRawParameterValue (id);
        return raw != nullptr ? raw->load (std::memory_order_relaxed) : fallback;
    };

    const int lfoMode = std::clamp (juce::roundToInt (load ("lfo_mode", 0.0f)), 0, 1);
    const int divisionIndex = std::clamp (
        juce::roundToInt (load ("division", 8.0f)),
        0, static_cast<int> (divisionBeats.size()) - 1);
    const double cycleBeats = divisionBeats[static_cast<std::size_t> (divisionIndex)];
    const float freeRateHz = std::clamp (load ("free_rate_hz", 2.0f), 0.05f, 50.0f);
    const int triggerMode = std::clamp (juce::roundToInt (load ("trigger_mode", 0.0f)), 0, 2);
    const bool looping = load ("looping", 1.0f) >= 0.5f;
    const float endMarker = std::clamp (load ("end_marker", 1.0f), 0.05f, 1.0f);
    const float smoothPct = std::clamp (load ("smooth", 12.0f), 0.0f, 100.0f);
    const float trimDb = std::clamp (load ("trim_db", 0.0f), -24.0f, 24.0f);
    const float trimGain = std::pow (10.0f, trimDb / 20.0f);
    const float mix = std::clamp (load ("mix", 100.0f) * 0.01f, 0.0f, 1.0f);
    const float audioThreshDb = std::clamp (load ("audio_thresh_db", -24.0f), -60.0f, 0.0f);
    const float audioThreshGain = std::pow (10.0f, audioThreshDb / 20.0f);
    const float audioOffThreshold = audioThreshGain * 0.55f;
    const int audioAlgo = std::clamp (juce::roundToInt (load ("audio_algo", 1.0f)), 0, 2);
    const float audioDetail = std::clamp (load ("audio_detail", 50.0f) * 0.01f, 0.0f, 1.0f);
    const float audioShiftMs = std::clamp (load ("audio_shift_ms", 0.0f), -4.0f, 4.0f);
    const float trigLowHz = std::clamp (load ("audio_low_hz", 20.0f), 20.0f, 19500.0f);
    const float trigHighHz = std::clamp (load ("audio_high_hz", 20000.0f), trigLowHz * 1.05f, 20000.0f);
    const bool bandEnabled = load ("band_enabled", 0.0f) >= 0.5f;
    const float rawLowHz = std::clamp (load ("low_freq", 20.0f), 20.0f, 19500.0f);
    const float rawHighHz = std::clamp (load ("high_freq", 250.0f), rawLowHz * 1.05f, 20000.0f);
    const bool listenSc = load ("sc_listen", 0.0f) >= 0.5f;
    const bool bypass = load ("bypass", 0.0f) >= 0.5f;

    if (bandEnabled)
        updateCrossoverFilters (sampleRate, rawLowHz, rawHighHz);
    const bool useTrigHp = trigLowHz > 24.0f;
    const bool useTrigLp = trigHighHz < 19200.0f;
    if (triggerMode == 2 && (useTrigHp || useTrigLp))
        updateTriggerFilters (sampleRate, trigLowHz, trigHighHz);

    double bpm = 120.0;
    bool transportPlaying = false;
    juce::Optional<double> ppqStart;
    if (auto* currentPlayHead = getPlayHead())
    {
        if (auto pos = currentPlayHead->getPosition())
        {
            if (auto v = pos->getBpm(); v.hasValue() && *v > 0.0)
                bpm = *v;
            ppqStart = pos->getPpqPosition();
            transportPlaying = pos->getIsPlaying();
        }
    }

    const double beatsPerSample = bpm / (60.0 * sampleRate);
    const float phaseIncrement = lfoMode == 0
        ? static_cast<float> (beatsPerSample / cycleBeats)
        : static_cast<float> (freeRateHz / sampleRate);
    const double cycleDurationSeconds = lfoMode == 0
        ? (cycleBeats * 60.0 / bpm)
        : (1.0 / freeRateHz);
    const float shiftPhaseOffset = static_cast<float> (
        (-audioShiftMs * 0.001) / std::max (0.005, cycleDurationSeconds));

    // Map Smooth (0..100%) to time constant scaled sensibly so 100% clearly rounds/averages the curve.
    const float smoothMs = 0.05f + std::pow (smoothPct * 0.01f, 1.5f) * 80.0f;
    const float smoothCoeff = std::exp (
        -1.0f / std::max (1.0f, static_cast<float> (sampleRate) * (smoothMs * 0.001f)));
    const float sideDecayCoeff = std::exp (
        -1.0f / std::max (1.0f, static_cast<float> (sampleRate) * 0.014f));
    const float triggerFlashDecayCoeff = std::exp (
        -1.0f / std::max (1.0f, static_cast<float> (sampleRate) * 0.16f));
    const float fastReleaseMs = audioAlgo == 0 ? 12.0f : (audioAlgo == 1 ? 24.0f : 16.0f);
    const float slowReleaseMs = audioAlgo == 0 ? 90.0f : (audioAlgo == 1 ? 120.0f : 70.0f);
    const float fastDecayCoeff = std::exp (
        -1.0f / std::max (1.0f, static_cast<float> (sampleRate) * (fastReleaseMs * 0.001f)));
    const float slowDecayCoeff = std::exp (
        -1.0f / std::max (1.0f, static_cast<float> (sampleRate) * (slowReleaseMs * 0.001f)));
    const float retriggerRatio = 2.4f - audioDetail * 1.15f; // higher detail => more sensitive retriggers
    const int minCooldown = std::max (16, static_cast<int> (
        sampleRate * (0.045 - audioDetail * 0.033)));

    const int sourceTrack = sidechainSourceTrackId.load (std::memory_order_relaxed);

    const int samples = input.getNumSamples();
    const float* inL = input.getReadPointer (0);
    const float* inR = input.getNumChannels() > 1 ? input.getReadPointer (1) : inL;
    const float* scL = sidechain.getNumChannels() > 0 ? sidechain.getReadPointer (0) : nullptr;
    const float* scR = sidechain.getNumChannels() > 1 ? sidechain.getReadPointer (1) : scL;
    float* outL = output.getWritePointer (0);
    float* outR = output.getNumChannels() > 1 ? output.getWritePointer (1) : outL;

    float blockInputPeak = 0.0f, blockOutputPeak = 0.0f, blockSidechainPeak = 0.0f;
    float blockMaxReduction = 0.0f;
    float blockTriggerFlash = 0.0f;
    float lastPhase = 0.0f;
    auto midiIt = midi.begin();
    const auto midiEnd = midi.end();

    const bool useLowSplit = bandEnabled && rawLowHz > 24.0f;
    const bool useHighSplit = bandEnabled && rawHighHz < 19200.0f;

    const auto commitBin = [this] (int bin, float dryPeak, float wetPeak,
                                   float dryL, float dryR, float wetL, float wetR,
                                   float sidePeak, float traceVal, bool decayExisting)
    {
        if (bin < 0 || bin >= waveformBinCount)
            return;
        const auto idx = static_cast<std::size_t> (bin);
        const float factor = decayExisting ? 0.72f : 1.0f;
        auto updateMax = [factor] (std::atomic<float>& atom, float val)
        {
            const float prev = atom.load (std::memory_order_relaxed);
            atom.store (std::clamp (std::max (prev * factor, val), 0.0f, 1.0f),
                        std::memory_order_relaxed);
        };
        updateMax (dryWaveformBins[idx], dryPeak);
        updateMax (wetWaveformBins[idx], wetPeak);
        updateMax (dryLeftBins[idx], dryL);
        updateMax (dryRightBins[idx], dryR);
        updateMax (wetLeftBins[idx], wetL);
        updateMax (wetRightBins[idx], wetR);
        updateMax (sidechainWaveformBins[idx], sidePeak);
        modulationTraceBins[idx].store (std::clamp (traceVal, 0.0f, 1.0f), std::memory_order_relaxed);
    };

    for (int i = 0; i < samples; ++i)
    {
        const float dryL = inL[i];
        const float dryR = inR[i];
        const float absDryL = std::abs (dryL);
        const float absDryR = std::abs (dryR);
        const float drySamplePeak = std::max (absDryL, absDryR);
        const float sideSample = scL != nullptr
            ? std::max (std::abs (scL[i]), std::abs (scR[i])) : 0.0f;

        if (sideSample > sidechainEnvelope)
            sidechainEnvelope = sideSample;
        else
            sidechainEnvelope *= sideDecayCoeff;

        blockInputPeak = std::max (blockInputPeak, drySamplePeak);
        blockSidechainPeak = std::max (blockSidechainPeak, sidechainEnvelope);

        bool midiTrigger = false;
        while (midiIt != midiEnd && (*midiIt).samplePosition <= i)
        {
            midiTrigger = midiTrigger || (*midiIt).getMessage().isNoteOn();
            ++midiIt;
        }

        // Audio transient detector (uses external sidechain if routed, else main input)
        bool audioTrigger = false;
        float filteredTrigSample = 0.0f;
        if (triggerMode == 2)
        {
            float trigMono = sourceTrack > 0 && scL != nullptr
                ? 0.5f * (scL[i] + scR[i])
                : 0.5f * (dryL + dryR);
            if (useTrigHp)
                trigMono = trigHpFilter.process (trigMono);
            if (useTrigLp)
                trigMono = trigLpFilter.process (trigMono);
            filteredTrigSample = trigMono;
            const float trigAbs = std::abs (trigMono);

            if (trigAbs > triggerFastEnv)
                triggerFastEnv = trigAbs;
            else
                triggerFastEnv *= fastDecayCoeff;

            if (trigAbs > triggerSlowEnv)
                triggerSlowEnv = triggerSlowEnv * 0.96f + trigAbs * 0.04f;
            else
                triggerSlowEnv *= slowDecayCoeff;

            if (triggerCooldownSamples > 0)
                --triggerCooldownSamples;

            const bool aboveThresh = trigAbs >= audioThreshGain;
            const bool transientSpike = aboveThresh && triggerCooldownSamples == 0
                && (! gateActive || trigAbs > triggerSlowEnv * retriggerRatio);
            if (transientSpike)
            {
                audioTrigger = true;
                triggerCooldownSamples = minCooldown;
            }
            if (aboveThresh)
                gateActive = true;
            else if (triggerFastEnv < audioOffThreshold)
                gateActive = false;
        }

        bool firedThisSample = false;
        float phaseValue = 0.0f;
        if (triggerMode == 0)
        {
            // Sync mode (DAW clock in Bars/Beats, or Hz free rate)
            if (lfoMode == 0 && transportPlaying && ppqStart.hasValue())
            {
                const double cyclePosition = (*ppqStart + i * beatsPerSample) / cycleBeats;
                phaseValue = static_cast<float> (cyclePosition - std::floor (cyclePosition));
            }
            else
            {
                phaseValue = localPhase;
                localPhase += phaseIncrement;
                if (localPhase >= 1.0f)
                    localPhase -= std::floor (localPhase);
            }
        }
        else
        {
            // MIDI (1) or Audio (2) trigger mode
            firedThisSample = (triggerMode == 1 && midiTrigger) || (triggerMode == 2 && audioTrigger);
            if (firedThisSample)
            {
                triggerActive = true;
                oneShotFinished = false;
                triggeredPhase = 0.0f;
            }

            if (looping)
            {
                if (triggerActive)
                {
                    phaseValue = triggeredPhase;
                    triggeredPhase += phaseIncrement;
                    if (triggeredPhase >= 1.0f)
                        triggeredPhase -= std::floor (triggeredPhase);
                }
                else
                {
                    phaseValue = localPhase;
                    localPhase += phaseIncrement;
                    if (localPhase >= 1.0f)
                        localPhase -= std::floor (localPhase);
                }
            }
            else
            {
                // 1-Shot mode: runs once from 0 up to endMarker and holds until next trigger
                if (triggerActive && ! oneShotFinished)
                {
                    phaseValue = std::min (triggeredPhase, endMarker);
                    triggeredPhase += phaseIncrement;
                    if (triggeredPhase >= endMarker)
                    {
                        triggeredPhase = endMarker;
                        oneShotFinished = true;
                    }
                }
                else
                {
                    phaseValue = oneShotFinished ? endMarker : 0.0f;
                }
            }
        }

        float evalPhase = phaseValue + (triggerMode == 2 ? shiftPhaseOffset : 0.0f);
        if (looping || triggerMode == 0)
            evalPhase -= std::floor (evalPhase);
        else
            evalPhase = std::clamp (evalPhase, 0.0f, endMarker);

        const float targetGain = (! looping && triggerMode != 0 && ! triggerActive)
            ? 1.0f
            : evaluateShape (audioShapeNodes.data(), audioShapeNodeCount, evalPhase);

        lastPhase = evalPhase;
        currentGain = smoothCoeff * currentGain + (1.0f - smoothCoeff) * targetGain;

        const float activeGain = bypass ? 1.0f : currentGain;
        blockMaxReduction = std::max (blockMaxReduction, (1.0f - activeGain) * mix);

        float wetL = dryL, wetR = dryR;
        if (! bandEnabled || (! useLowSplit && ! useHighSplit))
        {
            wetL = dryL * activeGain * (bypass ? 1.0f : trimGain);
            wetR = dryR * activeGain * (bypass ? 1.0f : trimGain);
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

                const float shapedBand = midBand * activeGain * (bypass ? 1.0f : trimGain);
                wetChannels[static_cast<std::size_t> (ch)] = subLow + shapedBand + topHigh;
            }
            wetL = wetChannels[0];
            wetR = wetChannels[1];
        }

        if (firedThisSample)
            triggerFlashDecayState = 1.0f;
        else
            triggerFlashDecayState *= triggerFlashDecayCoeff;
        blockTriggerFlash = std::max (blockTriggerFlash, triggerFlashDecayState);

        outL[i] = dryL + (wetL - dryL) * mix;
        if (output.getNumChannels() > 1)
            outR[i] = dryR + (wetR - dryR) * mix;

        if (listenSc && ! bypass)
        {
            float listenL = 0.0f, listenR = 0.0f;
            if (triggerMode == 2 && (useTrigHp || useTrigLp))
            {
                listenL = filteredTrigSample;
                listenR = filteredTrigSample;
            }
            else if (sourceTrack > 0 && scL != nullptr)
            {
                listenL = scL[i];
                listenR = scR[i];
            }
            else if (triggerMode == 2)
            {
                listenL = dryL;
                listenR = dryR;
            }
            outL[i] = listenL;
            if (output.getNumChannels() > 1)
                outR[i] = listenR;
        }

        const float absWetL = std::abs (outL[i]);
        const float absWetR = output.getNumChannels() > 1 ? std::abs (outR[i]) : absWetL;
        const float wetSamplePeak = std::max (absWetL, absWetR);
        blockOutputPeak = std::max (blockOutputPeak, wetSamplePeak);

        const float waveformPhase = (! looping && triggerMode != 0 && (! triggerActive || oneShotFinished))
            ? localPhase
            : evalPhase;
        if (! looping && triggerMode != 0 && (! triggerActive || oneShotFinished))
        {
            localPhase += phaseIncrement;
            if (localPhase >= 1.0f)
                localPhase -= std::floor (localPhase);
        }
        const int bin = std::clamp (
            static_cast<int> (waveformPhase * static_cast<float> (waveformBinCount)),
            0, waveformBinCount - 1);
        if (bin != lastWaveformBin)
        {
            commitBin (lastWaveformBin, binDryAccum, binWetAccum,
                       binDryLAccum, binDryRAccum, binWetLAccum, binWetRAccum,
                       binSideAccum, binTraceAccum, true);
            lastWaveformBin = bin;
            binDryAccum = binWetAccum = 0.0f;
            binDryLAccum = binDryRAccum = 0.0f;
            binWetLAccum = binWetRAccum = 0.0f;
            binSideAccum = 0.0f;
            binTraceAccum = activeGain;
        }
        binDryAccum = std::max (binDryAccum, drySamplePeak);
        binWetAccum = std::max (binWetAccum, wetSamplePeak);
        binDryLAccum = std::max (binDryLAccum, absDryL);
        binDryRAccum = std::max (binDryRAccum, absDryR);
        binWetLAccum = std::max (binWetLAccum, absWetL);
        binWetRAccum = std::max (binWetRAccum, absWetR);
        binSideAccum = std::max (binSideAccum, sideSample);
        binTraceAccum = activeGain;
    }

    commitBin (lastWaveformBin, binDryAccum, binWetAccum,
               binDryLAccum, binDryRAccum, binWetLAccum, binWetRAccum,
               binSideAccum, binTraceAccum, false);

    displayPhase.store (lastPhase, std::memory_order_relaxed);
    displayGainReduction.store (blockMaxReduction, std::memory_order_relaxed);
    inputPeak.store (blockInputPeak, std::memory_order_relaxed);
    outputPeak.store (blockOutputPeak, std::memory_order_relaxed);
    sidechainPeak.store (blockSidechainPeak, std::memory_order_relaxed);
    triggerFlash.store (blockTriggerFlash, std::memory_order_relaxed);
}

void ChainMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = parameters.copyState();
    auto xml = state.createXml();
    if (xml != nullptr)
    {
        xml->setAttribute ("sidechainTrackId", getSidechainSourceTrackId());
        auto* shapeElement = xml->createNewChildElement ("Shape");
        for (const auto& node : getShape())
        {
            auto* point = shapeElement->createNewChildElement ("Node");
            point->setAttribute ("x", static_cast<double> (node.x));
            point->setAttribute ("y", static_cast<double> (node.y));
            point->setAttribute ("tension", static_cast<double> (node.tension));
            point->setAttribute ("weight", static_cast<int> (node.weight));
        }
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
        if (const auto* shapeElement = xml->getChildByName ("Shape"))
        {
            std::vector<ShapeNode> restored;
            for (const auto* child : shapeElement->getChildIterator())
            {
                if (child->hasTagName ("Node"))
                {
                    const int weightRaw = std::clamp (child->getIntAttribute ("weight", 0), 0, 2);
                    restored.push_back ({
                        static_cast<float> (child->getDoubleAttribute ("x", 0.0)),
                        static_cast<float> (child->getDoubleAttribute ("y", 1.0)),
                        static_cast<float> (child->getDoubleAttribute ("tension", 0.0)),
                        static_cast<PointWeight> (weightRaw)
                    });
                }
            }
            if (restored.size() >= 2)
                setShape (restored);
        }
    }
}

juce::AudioProcessorEditor* ChainMasterProcessor::createEditor()
{
    return createChainMasterEditor (*this);
}
