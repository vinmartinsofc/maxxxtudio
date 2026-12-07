#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class FilterMasterProcessor;

juce::AudioProcessorEditor* createFilterMasterEditor (FilterMasterProcessor&);
