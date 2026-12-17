#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class ChainMasterProcessor;

juce::AudioProcessorEditor* createChainMasterEditor (ChainMasterProcessor&);
