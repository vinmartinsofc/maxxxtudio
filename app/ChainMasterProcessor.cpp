#include "NativeEffectProcessors.h"
#include "ChainMasterEditor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace
{
constexpr std::array<double, 20> divisionBeats {
    0.125, 0.1875, 1.0 / 12.0,
    0.25, 0.375, 1.0 / 6.0,
    0.5, 0.75, 1.0 / 3.0,
    1.0, 1.5, 2.0 / 3.0,
    2.0, 3.0, 4.0 / 3.0,
    4.0, 6.0, 8.0 / 3.0,
    8.0, 16.0
};

const char* factoryPresetJson = R"json([
 {"name":"Kick Gap 1/16","division":3,"points":[[0,0.12,0],[0.06,0.08,-0.2],[0.30,0.96,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/8","division":6,"points":[[0,0.10,0],[0.05,0.08,-0.2],[0.38,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/4","division":9,"points":[[0,0.10,0],[0.04,0.08,-0.2],[0.44,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/2","division":12,"points":[[0,0.10,0],[0.03,0.08,-0.2],[0.48,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1 Bar","division":15,"points":[[0,0.10,0],[0.02,0.08,-0.2],[0.52,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/16 Dotted","division":4,"points":[[0,0.12,0],[0.06,0.08,-0.2],[0.30,0.96,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/16 Triplet","division":5,"points":[[0,0.12,0],[0.06,0.08,-0.2],[0.30,0.96,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/8 Dotted","division":7,"points":[[0,0.10,0],[0.05,0.08,-0.2],[0.38,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/8 Triplet","division":8,"points":[[0,0.10,0],[0.05,0.08,-0.2],[0.38,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/4 Dotted","division":10,"points":[[0,0.10,0],[0.04,0.08,-0.2],[0.44,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/4 Triplet","division":11,"points":[[0,0.10,0],[0.04,0.08,-0.2],[0.44,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/2 Dotted","division":13,"points":[[0,0.10,0],[0.03,0.08,-0.2],[0.48,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/2 Triplet","division":14,"points":[[0,0.10,0],[0.03,0.08,-0.2],[0.48,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1 Bar Dotted","division":16,"points":[[0,0.10,0],[0.02,0.08,-0.2],[0.52,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1 Bar Triplet","division":17,"points":[[0,0.10,0],[0.02,0.08,-0.2],[0.52,0.98,0.55],[1,1,0]]},
 {"name":"Gate / Trance","division":6,"points":[[0,1,0],[0.46,1,0],[0.47,0.08,0],[0.72,0.08,0],[0.73,1,0],[1,1,0]]},
 {"name":"Half Time","division":12,"points":[[0,0.12,0],[0.08,0.12,0],[0.10,1,0.4],[0.5,1,0],[0.52,0.12,0],[1,0.12,0]]},
 {"name":"Stutter","division":6,"points":[[0,1,0],[0.20,1,0],[0.21,0.06,0],[0.32,0.06,0],[0.33,1,0],[0.53,1,0],[0.54,0.06,0],[0.65,0.06,0],[0.66,1,0],[1,1,0]]},
 {"name":"Sidechain Bounce","division":9,"points":[[0,0.06,0],[0.04,0.03,-0.4],[0.22,0.42,0.2],[0.52,0.86,0.55],[1,1,0]]},
 {"name":"Sine","division":15,"points":[[0,0.5,0],[0.125,0.85,0],[0.25,1,0],[0.375,0.85,0],[0.5,0.5,0],[0.625,0.15,0],[0.75,0,0],[0.875,0.15,0],[1,0.5,0]]},
 {"name":"Triangle","division":15,"points":[[0,0,0],[0.5,1,0],[1,0,0]]},
 {"name":"Rising Saw","division":15,"points":[[0,0,0],[1,1,0]]},
 {"name":"Falling Saw","division":15,"points":[[0,1,0],[1,0,0]]},
 {"name":"Square","division":15,"points":[[0,1,0],[0.499,1,0],[0.5,0,0],[1,0,0]]}
])json";

}

juce::AudioProcessorValueTreeState::ParameterLayout
ChainMasterProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "depth", 1 }, "Depth", juce::NormalisableRange<float> (0.0f, 1.0f), 1.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 }, "Mix", juce::NormalisableRange<float> (0.0f, 1.0f), 1.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "smoothing", 1 }, "Smoothing",
        juce::NormalisableRange<float> (0.05f, 50.0f, 0.0f, 0.35f), 2.0f));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bypass", 1 }, "Bypass", false));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "time_mode", 1 }, "Time Mode", chainMasterOptions::timingNames(), 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "division", 1 }, "Division", chainMasterOptions::divisionNames(), 9));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "free_rate", 1 }, "Free Rate",
        juce::NormalisableRange<float> (0.01f, 20.0f, 0.0f, 0.35f), 2.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "free_period_ms", 1 }, "Free Period",
        juce::NormalisableRange<float> (0.1f, 60000.0f, 0.0f, 0.35f), 500.0f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "free_rate_unit", 1 }, "Free Rate Unit", chainMasterOptions::rateUnitNames(), 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "loop_length", 1 }, "Loop Length", chainMasterOptions::loopNames(), 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "swing", 1 }, "Swing",
        juce::NormalisableRange<float> (-0.5f, 0.5f), 0.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "phase", 1 }, "Phase",
        juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "trigger", 1 }, "Trigger", chainMasterOptions::triggerNames(), 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "threshold", 1 }, "Threshold",
        juce::NormalisableRange<float> (-60.0f, 0.0f), -24.0f));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "snap", 1 }, "Grid Snap", true));
    return layout;
}

ChainMasterProcessor::ChainMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "CHAIN_MASTER", createParameterLayout())
{
    shapeNodes[0] = { 0.0f, 1.0f, 0.0f };
    shapeNodes[1] = { 1.0f, 1.0f, 0.0f };
    audioShapeNodes = shapeNodes;
    loadFactoryPreset (0);
}

void ChainMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    localPhase = triggeredPhase = sidechainEnvelope = 0.0f;
    currentGain = 1.0f;
    wasAboveThreshold = false;
    displayPhase.store (0.0f, std::memory_order_relaxed);
}

float ChainMasterProcessor::evaluateShape (const ShapeNode* nodes, int count,
                                           float phaseValue) noexcept
{
    if (count < 2)
        return 1.0f;
    const float x = std::clamp (phaseValue, 0.0f, 1.0f);
    int segment = 0;
    while (segment + 1 < count - 1 && x > nodes[segment + 1].x)
        ++segment;
    const auto& first = nodes[segment];
    const auto& second = nodes[segment + 1];
    const float width = std::max (second.x - first.x, 1.0e-6f);
    float t = std::clamp ((x - first.x) / width, 0.0f, 1.0f);
    t = first.tension < 0.0f
        ? std::pow (t, 1.0f + -first.tension * 3.0f)
        : 1.0f - std::pow (1.0f - t, 1.0f + first.tension * 3.0f);
    return std::clamp (first.y + (second.y - first.y) * t, 0.0f, 1.0f);
}

std::vector<ChainMasterProcessor::ShapeNode> ChainMasterProcessor::getShape() const
{
    juce::SpinLock::ScopedLockType lock (shapeLock);
    return std::vector<ShapeNode> (shapeNodes.begin(), shapeNodes.begin() + shapeNodeCount);
}

void ChainMasterProcessor::setShape (const std::vector<ShapeNode>& newNodes)
{
    std::vector<ShapeNode> cleaned;
    cleaned.reserve (maximumShapeNodes);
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
               [] (const auto& a, const auto& b) { return a.x < b.x; });
    cleaned.erase (std::unique (cleaned.begin(), cleaned.end(),
        [] (const auto& a, const auto& b) { return std::abs (a.x - b.x) < 0.00001f; }), cleaned.end());
    if (cleaned.empty() || cleaned.front().x > 0.0001f)
    {
        if (cleaned.size() >= static_cast<std::size_t> (maximumShapeNodes))
            cleaned.pop_back();
        cleaned.insert (cleaned.begin(), { 0.0f, cleaned.empty() ? 1.0f : cleaned.front().y, 0.0f });
    }
    else
        cleaned.front().x = 0.0f;
    if (cleaned.back().x < 0.9999f)
    {
        if (cleaned.size() >= static_cast<std::size_t> (maximumShapeNodes))
            cleaned.pop_back();
        cleaned.push_back ({ 1.0f, cleaned.back().y, 0.0f });
    }
    else
        cleaned.back().x = 1.0f;
    if (cleaned.size() > static_cast<std::size_t> (maximumShapeNodes))
        cleaned.resize (maximumShapeNodes);
    juce::SpinLock::ScopedLockType lock (shapeLock);
    shapeNodeCount = static_cast<int> (cleaned.size());
    std::copy (cleaned.begin(), cleaned.end(), shapeNodes.begin());
}

float ChainMasterProcessor::shapeValueAt (float phaseValue) const
{
    juce::SpinLock::ScopedLockType lock (shapeLock);
    return evaluateShape (shapeNodes.data(), shapeNodeCount, phaseValue);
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
    const float depth = load ("depth", 1.0f);
    const float mix = load ("mix", 1.0f);
    const float smoothingMs = load ("smoothing", 2.0f);
    const bool bypass = load ("bypass", 0.0f) >= 0.5f;
    const int timeMode = juce::jlimit (0, 1, juce::roundToInt (load ("time_mode", 0.0f)));
    const int division = juce::jlimit (0, static_cast<int> (divisionBeats.size()) - 1,
                                       juce::roundToInt (load ("division", 9.0f)));
    const int loopLength = juce::jlimit (0, 2, juce::roundToInt (load ("loop_length", 0.0f)));
    const float swing = load ("swing", 0.0f);
    const float phaseOffset = load ("phase", 0.0f);
    const int triggerMode = juce::jlimit (0, 3, juce::roundToInt (load ("trigger", 0.0f)));
    const float thresholdGain = juce::Decibels::decibelsToGain (load ("threshold", -24.0f));
    const int freeRateUnit = juce::jlimit (0, 1, juce::roundToInt (load ("free_rate_unit", 0.0f)));
    const float freeRate = freeRateUnit == 0 ? load ("free_rate", 2.0f)
        : 1000.0f / std::max (load ("free_period_ms", 500.0f), 0.1f);
    const float smoothingCoefficient = std::exp (-1.0f / std::max (
        1.0f, static_cast<float> (sampleRate) * std::max (smoothingMs, 0.05f) * 0.001f));
    const float sidechainCoefficient = std::exp (-1.0f / (static_cast<float> (sampleRate) * 0.005f));
    const int loopMultiplier = 1 << loopLength;
    const double cycleBeats = divisionBeats[static_cast<std::size_t> (division)] * loopMultiplier;
    double bpm = 120.0;
    juce::Optional<double> ppqStart;
    if (auto* currentPlayHead = getPlayHead())
    {
        if (auto position = currentPlayHead->getPosition())
        {
            if (auto value = position->getBpm(); value.hasValue() && *value > 0.0)
                bpm = *value;
            ppqStart = position->getPpqPosition();
        }
    }
    const double beatsPerSample = bpm / (60.0 * sampleRate);
    const int samples = input.getNumSamples();
    const float* inputLeft = input.getReadPointer (0);
    const float* inputRight = input.getNumChannels() > 1 ? input.getReadPointer (1) : inputLeft;
    const float* sideLeft = sidechain.getNumChannels() > 0 ? sidechain.getReadPointer (0) : nullptr;
    const float* sideRight = sidechain.getNumChannels() > 1 ? sidechain.getReadPointer (1) : sideLeft;
    float* outputLeft = output.getWritePointer (0);
    float* outputRight = output.getNumChannels() > 1 ? output.getWritePointer (1) : outputLeft;
    float blockInputPeak = 0.0f, blockOutputPeak = 0.0f, blockSidechainPeak = 0.0f;
    auto midiEvent = midi.begin();
    const auto midiEnd = midi.end();
    const double ratePhaseIncrement = freeRate / sampleRate;
    const double syncedPhaseIncrement = beatsPerSample / cycleBeats;

    for (int sample = 0; sample < samples; ++sample)
    {
        const float dryLeft = inputLeft[sample];
        const float dryRight = inputRight[sample];
        const float sideLevel = sideLeft != nullptr
            ? std::max (std::abs (sideLeft[sample]), std::abs (sideRight[sample])) : 0.0f;
        sidechainEnvelope = sidechainCoefficient * sidechainEnvelope
                          + (1.0f - sidechainCoefficient) * sideLevel;
        blockInputPeak = std::max (blockInputPeak, std::max (std::abs (dryLeft), std::abs (dryRight)));
        blockSidechainPeak = std::max (blockSidechainPeak, sidechainEnvelope);

        bool midiTrigger = false;
        while (midiEvent != midiEnd && (*midiEvent).samplePosition <= sample)
        {
            const auto message = (*midiEvent).getMessage();
            midiTrigger = midiTrigger || message.isNoteOn();
            ++midiEvent;
        }
        const bool aboveThreshold = sidechainEnvelope >= thresholdGain;
        const bool audioTrigger = aboveThreshold && ! wasAboveThreshold;
        wasAboveThreshold = aboveThreshold;
        if ((triggerMode == 1 && midiTrigger) || (triggerMode == 2 && audioTrigger))
            triggeredPhase = 0.0f;

        float phaseValue = 0.0f;
        if (triggerMode == 1 || triggerMode == 2)
        {
            phaseValue = triggeredPhase + phaseOffset;
            phaseValue -= std::floor (phaseValue);
            triggeredPhase += static_cast<float> (timeMode == 0 ? syncedPhaseIncrement : ratePhaseIncrement);
            if (triggeredPhase >= 1.0f)
                triggeredPhase -= std::floor (triggeredPhase);
        }
        else if (timeMode == 0 && ppqStart.hasValue())
        {
            double cyclePosition = (*ppqStart + sample * beatsPerSample) / cycleBeats + phaseOffset;
            const double cycleNumber = std::floor (cyclePosition);
            phaseValue = static_cast<float> (cyclePosition - cycleNumber);
            if (static_cast<std::int64_t> (cycleNumber) % 2 != 0)
                phaseValue += swing;
            phaseValue -= std::floor (phaseValue);
        }
        else
        {
            phaseValue = localPhase + phaseOffset;
            phaseValue -= std::floor (phaseValue);
            localPhase += static_cast<float> (ratePhaseIncrement);
            if (localPhase >= 1.0f)
                localPhase -= std::floor (localPhase);
        }
        displayPhase.store (phaseValue, std::memory_order_relaxed);

        float effectiveDepth = depth;
        if (triggerMode == 3)
            effectiveDepth *= juce::jlimit (0.0f, 1.0f, sidechainEnvelope);
        const float shapeValue = evaluateShape (audioShapeNodes.data(), audioShapeNodeCount, phaseValue);
        const float targetGain = 1.0f - effectiveDepth * (1.0f - shapeValue);
        currentGain = smoothingCoefficient * currentGain + (1.0f - smoothingCoefficient) * targetGain;
        const float wetLeft = dryLeft * (bypass ? 1.0f : currentGain);
        const float wetRight = dryRight * (bypass ? 1.0f : currentGain);
        outputLeft[sample] = dryLeft + (wetLeft - dryLeft) * mix;
        outputRight[sample] = dryRight + (wetRight - dryRight) * mix;
        blockOutputPeak = std::max (blockOutputPeak,
            std::max (std::abs (outputLeft[sample]), std::abs (outputRight[sample])));
    }

    inputPeak.store (blockInputPeak, std::memory_order_relaxed);
    outputPeak.store (blockOutputPeak, std::memory_order_relaxed);
    sidechainPeak.store (blockSidechainPeak, std::memory_order_relaxed);
}

juce::StringArray ChainMasterProcessor::factoryPresetNames()
{
    juce::StringArray names;
    const auto parsed = juce::JSON::parse (factoryPresetJson);
    if (auto* presets = parsed.getArray())
        for (const auto& preset : *presets)
            names.add (preset.getProperty ("name", {}).toString());
    return names;
}

bool ChainMasterProcessor::applyPresetData (const juce::var& data)
{
    auto* object = data.getDynamicObject();
    if (object == nullptr)
        return false;
    const auto* points = object->getProperty ("points").getArray();
    if (points == nullptr || points->size() < 2 || points->size() > maximumShapeNodes)
        return false;
    std::vector<ShapeNode> nodes;
    nodes.reserve (points->size());
    for (const auto& pointValue : *points)
    {
        const auto* point = pointValue.getArray();
        if (point == nullptr || point->size() < 2)
            return false;
        nodes.push_back ({ static_cast<float> ((*point)[0]),
                           static_cast<float> ((*point)[1]),
                           point->size() > 2 ? static_cast<float> ((*point)[2]) : 0.0f });
    }
    setShape (nodes);
    const int division = juce::jlimit (0, static_cast<int> (divisionBeats.size()) - 1,
        static_cast<int> (object->getProperty ("division")));
    if (auto* parameter = parameters.getParameter ("division"))
        parameter->setValueNotifyingHost (static_cast<float> (division)
                                          / static_cast<float> (divisionBeats.size() - 1));
    return true;
}

void ChainMasterProcessor::loadFactoryPreset (int index)
{
    const auto parsed = juce::JSON::parse (factoryPresetJson);
    const auto* presets = parsed.getArray();
    if (presets == nullptr || index < 0 || index >= presets->size())
        return;
    applyPresetData ((*presets)[index]);
}

void ChainMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = parameters.copyState();
    auto xml = state.createXml();
    if (xml == nullptr)
        return;
    auto* shape = xml->createNewChildElement ("SHAPE");
    for (const auto& node : getShape())
    {
        auto* element = shape->createNewChildElement ("NODE");
        element->setAttribute ("x", node.x);
        element->setAttribute ("y", node.y);
        element->setAttribute ("tension", node.tension);
    }
    juce::MemoryOutputStream stream (destination, false);
    xml->writeTo (stream);
}

void ChainMasterProcessor::setStateInformation (const void* data, int size)
{
    if (data == nullptr || size <= 0)
        return;
    auto xml = juce::XmlDocument::parse (juce::String::fromUTF8 (
        static_cast<const char*> (data), size));
    if (xml == nullptr)
        return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (state.isValid())
        parameters.replaceState (state);
    if (auto* shape = xml->getChildByName ("SHAPE"))
    {
        std::vector<ShapeNode> nodes;
        for (auto* node = shape->getFirstChildElement(); node != nullptr; node = node->getNextElement())
            if (node->hasTagName ("NODE"))
                nodes.push_back ({ static_cast<float> (node->getDoubleAttribute ("x")),
                                   static_cast<float> (node->getDoubleAttribute ("y")),
                                   static_cast<float> (node->getDoubleAttribute ("tension")) });
        if (! nodes.empty())
            setShape (nodes);
    }
}

juce::AudioProcessorEditor* ChainMasterProcessor::createEditor()
{
    return createChainMasterEditor (*this);
}
