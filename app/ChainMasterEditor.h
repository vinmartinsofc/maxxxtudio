#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class ChainMasterProcessor;

namespace chainMasterOptions
{
const juce::StringArray& divisionNames();
const juce::StringArray& rateUnitNames();
const juce::StringArray& loopNames();
const juce::StringArray& triggerNames();
const juce::StringArray& timingNames();
}

juce::AudioProcessorEditor* createChainMasterEditor (ChainMasterProcessor&);
