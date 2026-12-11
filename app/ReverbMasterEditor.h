#pragma once

class ReverbMasterProcessor;
namespace juce { class AudioProcessorEditor; }

juce::AudioProcessorEditor* createReverbMasterEditor (ReverbMasterProcessor&);
